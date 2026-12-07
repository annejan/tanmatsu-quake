// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quake for Tanmatsu: brings up the badge, finds the game data on the SD
// card, lets the player choose when there is a mission pack too, and hands
// over to the game (components/quake).

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/input.h"
#include "bsp/storage.h"
#include "crashlog.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "pax_fonts.h"
#include "pax_gfx.h"
#include "pax_text.h"
#include "sdlog.h"
#include "q_tanmatsu.h"

static char const TAG[] = "main";

// The games on the card, in the order of the list on the panel. Quake reads
// its PAK files by name, from id1/ and from the folder of a mission pack.
enum {
    GAME_QUAKE,
    GAME_HIPNOTIC,
    GAME_ROGUE,
    GAME_COUNT,
};

typedef struct {
    const char* title;
    const char* dir;  // the folder in Q_DATA_DIR, and the engine's -game
} game_t;

static const game_t games[GAME_COUNT] = {
    [GAME_QUAKE]    = {"Quake", "id1"},
    [GAME_HIPNOTIC] = {"Scourge of Armagon", "hipnotic"},
    [GAME_ROGUE]    = {"Dissolution of Eternity", "rogue"},
};

static bool shareware;  // id1 has pak0.pak and no pak1.pak

// Makes a picture as large as the panel, turned the way the panel is, with
// the title on it. Only used before the engine owns the display.
static bool screen_begin(pax_buf_t* fb, size_t* h_res, size_t* v_res) {
    bsp_display_color_format_t format = 0;
    bsp_display_endianness_t   endian = 0;
    if (bsp_display_get_parameters(h_res, v_res, &format, &endian) != ESP_OK) {
        return false;
    }
    if (!pax_buf_init(fb, NULL, *h_res, *v_res, PAX_BUF_16_565RGB)) {
        return false;
    }
    pax_buf_reversed(fb, endian == BSP_DISPLAY_ENDIAN_BIG);
    switch (bsp_display_get_default_rotation()) {
        case BSP_DISPLAY_ROTATION_90:
            pax_buf_set_orientation(fb, PAX_O_ROT_CCW);
            break;
        case BSP_DISPLAY_ROTATION_180:
            pax_buf_set_orientation(fb, PAX_O_ROT_HALF);
            break;
        case BSP_DISPLAY_ROTATION_270:
            pax_buf_set_orientation(fb, PAX_O_ROT_CW);
            break;
        default:
            break;
    }
    pax_background(fb, 0xFF000000);
    pax_draw_text(fb, 0xFFFFA020, pax_font_sky_mono, 24, 48, 40, "Quake");
    return true;
}

// Puts the picture on the panel. The engine does not clear the panel, so
// the screen stays up until the game draws its first picture.
static void screen_end(pax_buf_t* fb, size_t h_res, size_t v_res, const char* footer) {
    pax_draw_text(fb, 0xFFA0A0A0, pax_font_sky_mono, 16, 48, pax_buf_get_height(fb) - 56, footer);
    bsp_display_blit(0, 0, h_res, v_res, pax_buf_get_pixels(fb));
    // The panel driver copies the picture after the call: wait for that
    // before the picture goes away.
    bsp_display_wait(UINT32_MAX);
    pax_buf_destroy(fb);
}

// Draws a screen with the title, a message and a footer.
static void show_screen(const char* message, const char* footer) {
    pax_buf_t fb    = {0};
    size_t    h_res = 0, v_res = 0;
    if (screen_begin(&fb, &h_res, &v_res)) {
        pax_draw_text(&fb, 0xFFFFFFFF, pax_font_sky_mono, 16, 48, 80, message);
        screen_end(&fb, h_res, v_res, footer);
    }
}

// Draws the list of games, with a mark at the one that Enter starts.
static void show_games(const int* ids, int count, int selected) {
    pax_buf_t fb    = {0};
    size_t    h_res = 0, v_res = 0;
    if (screen_begin(&fb, &h_res, &v_res)) {
        pax_draw_text(&fb, 0xFFFFFFFF, pax_font_sky_mono, 16, 48, 80, "Which game?");
        for (int i = 0; i < count; i++) {
            char line[48];
            snprintf(line, sizeof(line), "%s %s", i == selected ? ">" : " ",
                     ids[i] == GAME_QUAKE && shareware ? "Quake (shareware)" : games[ids[i]].title);
            pax_draw_text(&fb, i == selected ? 0xFFFFFFFF : 0xFF909090, pax_font_sky_mono, 24, 48, 130 + 40 * i, line);
        }
        screen_end(&fb, h_res, v_res, "Up and down to choose, Enter to start, Esc to leave");
    }
}

// Shows a message on the panel until a key is pressed, then returns to the
// launcher.
static void fatal_message(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    show_screen(message, "Press any key to return to the launcher");

    QueueHandle_t queue = NULL;
    if (bsp_input_get_queue(&queue) == ESP_OK) {
        bsp_input_event_t event;
        // A key that was down when the game stopped is released about now:
        // that is not an answer. Nor is a USB mouse, which the player may
        // still move: its buttons, its wheel and a quick move all come as
        // navigation keys. Every key of the badge and of a USB keyboard
        // sends a scancode when it goes down, and a mouse sends none.
        vTaskDelay(pdMS_TO_TICKS(500));
        xQueueReset(queue);
        while (xQueueReceive(queue, &event, portMAX_DELAY) == pdTRUE) {
            if (event.type == INPUT_EVENT_TYPE_KEYBOARD) {
                break;
            }
            if (event.type == INPUT_EVENT_TYPE_SCANCODE &&
                (event.args_scancode.scancode & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0) {
                break;
            }
        }
    }
    bsp_device_restart_to_launcher();
}

// The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        err = bsp_storage_mount(BSP_STORAGE_TYPE_SDCARD, Q_SD_MOUNT);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

static bool file_exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 && !S_ISDIR(st.st_mode);
}

// Looks which games are on the card, and fills ids[] with them, in the
// order of the list. Returns how many. A mission pack needs the registered
// Quake next to it.
static int find_games(int* ids) {
    const bool pak0 = file_exists(Q_DATA_DIR "/id1/pak0.pak");
    const bool pak1 = file_exists(Q_DATA_DIR "/id1/pak1.pak");
    shareware       = pak0 && !pak1;
    int count       = 0;
    if (!pak0) {
        return 0;
    }
    ids[count++] = GAME_QUAKE;
    for (int id = GAME_HIPNOTIC; id < GAME_COUNT && pak1; id++) {
        char path[96];
        snprintf(path, sizeof(path), Q_DATA_DIR "/%s/pak0.pak", games[id].dir);
        if (file_exists(path)) {
            ids[count++] = id;
        }
    }
    ESP_LOGI(TAG, "%d game(s) on the card, %s", count, shareware ? "shareware" : "registered");
    return count;
}

// Lets the player choose one of the games in ids[]. Returns its place in
// ids[], or -1 when the player wants to leave.
static int choose_game(const int* ids, int count) {
    QueueHandle_t queue = NULL;
    if (bsp_input_get_queue(&queue) != ESP_OK) {
        return 0;
    }
    int selected = 0;
    show_games(ids, count, selected);
    // The key that started the app in the launcher is not an answer.
    vTaskDelay(pdMS_TO_TICKS(300));
    xQueueReset(queue);

    for (;;) {
        bsp_input_event_t event;
        if (xQueueReceive(queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        // One key is several events. The navigation events have all the
        // keys of this menu, and the three space bars each have their own.
        if (event.type != INPUT_EVENT_TYPE_NAVIGATION || !event.args_navigation.state) {
            continue;
        }
        switch (event.args_navigation.key) {
            case BSP_INPUT_NAVIGATION_KEY_UP:
                selected = (selected + count - 1) % count;
                show_games(ids, count, selected);
                break;
            case BSP_INPUT_NAVIGATION_KEY_DOWN:
                selected = (selected + 1) % count;
                show_games(ids, count, selected);
                break;
            case BSP_INPUT_NAVIGATION_KEY_RETURN:
            case BSP_INPUT_NAVIGATION_KEY_SPACE_L:
            case BSP_INPUT_NAVIGATION_KEY_SPACE_M:
            case BSP_INPUT_NAVIGATION_KEY_SPACE_R:
                return selected;
            case BSP_INPUT_NAVIGATION_KEY_ESC:
                return -1;
            default:
                break;
        }
    }
}

void app_main(void) {
    const bool crashed = crashlog_pending();
#ifdef Q_RELEASE
    // A release build keeps no crash report: after a crash, go back to the
    // launcher instead of starting the game again.
    const esp_reset_reason_t reason = esp_reset_reason();
    if (reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT) {
        bsp_device_restart_to_launcher();
        return;
    }
#endif
    esp_err_t res = nvs_flash_init();
    if (res == ESP_ERR_NVS_NO_FREE_PAGES || res == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize BSP: %s", esp_err_to_name(res));
        bsp_device_restart_to_launcher();
        return;
    }

    if (mount_sd_card() != ESP_OK) {
        fatal_message("No SD card found.\n\nCopy the folder id1 of Quake to\n" Q_FOLDER " on the SD card.");
        return;
    }

    mkdir(Q_DATA_DIR, 0777);
#ifndef Q_RELEASE
    // The P4 has no serial console on the Tanmatsu: keep the log on the card.
    sdlog_start(Q_DATA_DIR "/log.txt", Q_DATA_DIR "/log.old.txt");
    // The game's own messages, on stdout and stderr. With picolibc, stderr
    // is a plain global pointer that shares one static stream with stdout,
    // and freopen() on that does not take: point them at a new stream
    // instead. sdlog keeps the console it saw at the start.
    // A run that only reports a crash keeps the crashed run's stdout.txt.
    FILE* game_log = crashed ? NULL : fopen(Q_DATA_DIR "/stdout.txt", "w");
    if (game_log != NULL) {
        setvbuf(game_log, NULL, _IOLBF, 512);
        stderr = game_log;
        stdout = game_log;
    }
    ESP_LOGI(TAG, "Quake for Tanmatsu starting");
    // A crash early in start-up must not take its own report with it: write
    // the previous one now, and get it onto the card.
    crashlog_report();
    crashlog_report_stall();
    sdlog_flush();
#endif

    if (crashed) {
        // This run only reports the crash of the previous one (crashlog.c).
#ifndef Q_RELEASE
        sdlog_stop();
#endif
        bsp_device_restart_to_launcher();
        return;
    }

    int ids[GAME_COUNT];
    int count = find_games(ids);
    if (count == 0) {
        fatal_message("Game data not found.\n\n"
                      "Copy the folder id1 of Quake, with\n"
                      "pak0.pak and pak1.pak, to the folder\n" Q_FOLDER " on the SD card.\n\n"
                      "The shareware pak0.pak works too.");
        return;
    }

    int chosen = 0;
    if (count > 1) {
        chosen = choose_game(ids, count);
        if (chosen < 0) {
#ifndef Q_RELEASE
            sdlog_stop();
#endif
            bsp_device_restart_to_launcher();
            return;
        }
    }

    show_screen("Loading...", "Leave the game with the power button");
    ESP_LOGI(TAG, "Starting %s", games[ids[chosen]].title);
#ifndef Q_RELEASE
    sdlog_flush();
#endif
    q_tanmatsu_start(ids[chosen] == GAME_QUAKE ? NULL : games[ids[chosen]].dir, fatal_message);
}
