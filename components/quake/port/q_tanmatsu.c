// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Starts Quake on its own task and gives it a way out.

// The engine first: its common.h makes false and true an enum, which
// stdbool.h (in many of the headers below) must not have made macros yet.
#include "quakedef.h"
#include "quakegeneric.h"

#include "q_tanmatsu.h"

#include <stdarg.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "bsp/device.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "autorun.h"
#include "display.h"
#include "sdlog.h"
#include "tpk_crashlog.h"


static const char TAG[] = "quake";

// Espressif's port gives the engine 200 KB. The stack lives in PSRAM.
#define GAME_STACK_SIZE (256 * 1024)

// How long the game gets to stop after the power button.
#define LEAVE_TIMEOUT_MS 5000

static TaskHandle_t game_handle;
static void (*show_error)(const char* message);
static char game_dir[16];  // "hipnotic", "rogue" or ""

// Set by the power button, seen by the game task between two frames.
static atomic_bool leave_asked;
// True from the moment the game is on its way out.
static atomic_bool exiting;

static void alloc_failed(size_t size, uint32_t caps, const char* function) {
    static int64_t window_start;
    static int     lines;
    const int64_t  now = esp_timer_get_time();
    if (now - window_start > 1000000) {
        window_start = now;
        lines        = 0;
    }
    if (++lines > 5) {
        return;  // at most 5 lines a second
    }
    ESP_LOGW(TAG, "Allocation of %u bytes (caps 0x%x) failed in %s; internal %u free (largest %u), PSRAM %u free",
             (unsigned)size, (unsigned)caps, function ? function : "?",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

#ifndef Q_RELEASE
static void heartbeat_task(void* arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        ESP_LOGI(TAG, "alive: internal %u free (largest %u), PSRAM %u free (largest %u), game stack %u bytes left",
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM),
                 game_handle ? (unsigned)uxTaskGetStackHighWaterMark(game_handle) : 0u);
        sdlog_sync();
        // FAT only records the size of a file when it is closed or synced:
        // without this the engine's messages are lost after a crash.
        fflush(stdout);
        fsync(fileno(stdout));
    }
}
#endif

// The player asked to leave: as the console's "quit" does, without the
// question. Host_Shutdown() in Sys_Quit() writes config.cfg.
static void leave_now(void) {
    ESP_LOGI(TAG, "Leaving: writing config.cfg");
    atomic_store(&exiting, true);
    CL_Disconnect();
    Host_ShutdownServer(false);
    Sys_Quit();
}

static void game_task(void* arg) {
    (void)arg;
    char* argv[8];
    int   argc  = 0;
    argv[argc++] = "quake";
    argv[argc++] = "-basedir";
    argv[argc++] = Q_DATA_DIR;
    // No network: the badge's Wi-Fi is not started for the game.
    argv[argc++] = "-noudp";
    if (strcmp(game_dir, "hipnotic") == 0) {
        argv[argc++] = "-hipnotic";
    } else if (strcmp(game_dir, "rogue") == 0) {
        argv[argc++] = "-rogue";
    } else if (game_dir[0] != '\0') {
        argv[argc++] = "-game";
        argv[argc++] = game_dir;
    }
    argv[argc] = NULL;

    ESP_LOGI(TAG, "Starting Quake, data in %s%s%s", Q_DATA_DIR, game_dir[0] ? ", game " : "", game_dir);
    sdlog_flush();
    const int64_t start = esp_timer_get_time();
    QG_Create(argc, argv);
    ESP_LOGI(TAG, "Host_Init took %lld ms", (esp_timer_get_time() - start) / 1000);
    tpk_crashlog_watch();

    int64_t old_us = esp_timer_get_time();
    for (;;) {
        if (atomic_load(&leave_asked)) {
            leave_now();
        }
        const int64_t now_us = esp_timer_get_time();
        QG_Tick((double)(now_us - old_us) / 1000000.0);
        old_us = now_us;
    }
}

void q_tanmatsu_start(const char* game, void (*show_error_function)(const char* message)) {
    show_error = show_error_function;
    strlcpy(game_dir, game ? game : "", sizeof(game_dir));
#if CONFIG_PM_ENABLE
    // A game wants the CPU at full speed all the time, not scaled down
    // whenever a core idles.
    static esp_pm_lock_handle_t pm_lock;
    if (esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "quake", &pm_lock) == ESP_OK) {
        esp_pm_lock_acquire(pm_lock);
    }
#endif
    heap_caps_register_failed_alloc_callback(alloc_failed);
    BaseType_t res = xTaskCreatePinnedToCoreWithCaps(game_task, "q-game", GAME_STACK_SIZE, NULL, 5, &game_handle, 0,
                                                     MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (res != pdPASS) {
        q_tanmatsu_fatal("Not enough memory to start the game.");
    }
#ifndef Q_RELEASE
    xTaskCreatePinnedToCore(heartbeat_task, "q-heartbeat", 3072, NULL, 2, NULL, 1);
#endif
}

void q_tanmatsu_quit(void) {
    // Two tasks can get here at the same moment: the game that stops, and
    // the power button's timer. Only the first one does the work.
    static atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&quitting)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    ESP_LOGI(TAG, "Quitting to the launcher");
    autorun_done();
    // No sound while the launcher starts, and the last picture on the
    // panel before the restart.
    q_snd_stop();
    display_present_wait();
    fflush(stdout);
    fflush(stderr);
    fsync(fileno(stdout));
    sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

void q_tanmatsu_fatal(const char* message) {
    static atomic_flag once = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&once)) {
        q_tanmatsu_quit();  // an error while showing an error
    }
    atomic_store(&exiting, true);
    ESP_LOGE(TAG, "The game stops: %s", message);
    q_snd_stop();
    fflush(stdout);
    fflush(stderr);
    sdlog_flush();
    // Let the picture that is on its way to the panel get there first.
    display_present_wait();
    vTaskDelay(pdMS_TO_TICKS(100));
    if (show_error != NULL) {
        // show_error reads the BSP's queue and waits for a key itself. The
        // player may read for longer than the stall detector's 30 s.
        tpk_crashlog_pause(true);
        q_input_stop();
        show_error(message);
    }
    q_tanmatsu_quit();
}

static void leave_task(void* arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(LEAVE_TIMEOUT_MS));
    if (!atomic_load(&exiting)) {
        ESP_LOGW(TAG, "The game did not stop in %d ms", LEAVE_TIMEOUT_MS);
        q_tanmatsu_quit();
    }
    vTaskDelete(NULL);
}

void q_tanmatsu_leave(void) {
    static atomic_flag asked = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&asked)) {
        q_tanmatsu_quit();
    }
    ESP_LOGI(TAG, "Power button: asking the game to stop");
    atomic_store(&leave_asked, true);
    // Without the task a second press still works.
    xTaskCreatePinnedToCore(leave_task, "q-leave", 4096, NULL, 7, NULL, 1);
}

// quakegeneric's start and end calls. The video driver (q_vid.c) does not
// call QG_Init(), and Sys_Quit() (q_sys.c) does not call QG_Quit().
void QG_Init(void) {
}

void QG_Quit(void) {
    q_tanmatsu_quit();
}
