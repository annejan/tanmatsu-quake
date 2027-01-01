// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// See autorun.h.

#include "autorun.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "bsp/input.h"
#include "usb_pad.h"

static const char TAG[] = "AUTORUN";

#define MAX_LINES 250
#define WAIT_MAX  90000000  // us

static struct {
    int  ms;
    char text[60];
} lines[MAX_LINES];

static int         count, at;
static bool        on, bad;
static int64_t     line_from;  // when the line before was done
static char        folder[120];
static const char* screen;

static void trouble(const char* text) {
    ESP_LOGE(TAG, "BAD: %s; the state is \"%s\"", text, screen != NULL ? screen : autorun_state());
    bad = true;
}

static void limit_task(void* arg) {
    vTaskDelay(pdMS_TO_TICKS(1000 * (int)(intptr_t)arg));
    ESP_LOGE(TAG, "BAD: the time limit, at line %d of %d: %s", at + 1, count, at < count ? lines[at].text : "-");
    autorun_leave();
    vTaskDelete(NULL);
}

void autorun_start(const char* data_folder) {
    char path[160], done[160], line[100];
    strlcpy(folder, data_folder, sizeof(folder));
    snprintf(path, sizeof(path), "%s/autorun.txt", folder);
    snprintf(done, sizeof(done), "%s/autorun-done.txt", folder);
    FILE* f = fopen(path, "r");
    if (f == NULL) {
        return;
    }
    int limit = 0;
    while (count < MAX_LINES && fgets(line, sizeof(line), f) != NULL) {
        int skip = 0;
        line[strcspn(line, "\r\n")] = '\0';
        if (sscanf(line, "limit %d", &limit) == 1) {
            continue;
        }
        if (sscanf(line, "%d %n", &lines[count].ms, &skip) == 1 && skip > 0 && line[skip] != '\0') {
            strlcpy(lines[count++].text, line + skip, sizeof(lines[0].text));
        }
    }
    fclose(f);
    remove(done);
    rename(path, done);
    snprintf(path, sizeof(path), "%s/shots", folder);
    mkdir(path, 0777);
    on        = count > 0;
    line_from = esp_timer_get_time();
    ESP_LOGI(TAG, "start: %d lines, limit %d s", count, limit);
    if (on && limit > 0) {
        xTaskCreatePinnedToCore(limit_task, "autorun", 4096, (void*)(intptr_t)limit, 9, NULL, 1);
    }
}

void autorun_screen(const char* name) {
    screen = name;
}

// A BMP with 16 bits a pixel, the first row on top.
static void shot(const char* name) {
    int             w = 0, h = 0;
    const uint16_t* picture = screen == NULL ? autorun_picture(&w, &h) : NULL;
    if (picture == NULL) {
        ESP_LOGW(TAG, "shot %s: no picture to write here", name);
        return;
    }
    char path[200];
    snprintf(path, sizeof(path), "%s/shots/%s.bmp", folder, name);
    FILE*          f         = fopen(path, "wb");
    const uint32_t size      = (uint32_t)(w * h * 2);
    const uint32_t header[16] = {66 + size, 0, 66, 40, (uint32_t)w, (uint32_t)-h, 1 | 16 << 16, 3, size, 0, 0, 0, 0, 0xF800, 0x07E0, 0x001F};
    const bool     good      = f != NULL && fwrite("BM", 1, 2, f) == 2 && fwrite(header, 1, 64, f) == 64 && fwrite(picture, 1, size, f) == size;
    if (f == NULL || fclose(f) != 0 || !good) {
        trouble("a picture was not written");
    } else {
        ESP_LOGI(TAG, "shot %s: written", name);
    }
}

static void player(bool remember, bool compare) {
    static float was[8];
    float        now[8] = {0};
    char         line[160];
    autorun_player(line, sizeof(line), now);
    ESP_LOGI(TAG, "player: %s", line);
    if (remember) {
        memcpy(was, now, sizeof(was));
    }
    for (int i = 0; i < 8 && compare; i++) {
        if (fabsf(now[i] - was[i]) > (i < 3 ? 24.0f : 0.5f)) {  // the first three are the place
            ESP_LOGE(TAG, "number %d was %.1f and is %.1f", i, (double)was[i], (double)now[i]);
            trouble("not the same player as remembered");
            return;
        }
    }
    if (compare) {
        ESP_LOGI(TAG, "good: the same player as remembered");
    }
}

static bool state_is(const char* want) {
    return strncmp(screen != NULL ? screen : autorun_state(), want, strlen(want)) == 0;
}

void autorun_done(void) {
    if (!on) {
        return;
    }
    on = false;
    ESP_LOGI(TAG, "memory: internal %u free, least %u; PSRAM %u free, least %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM));
    ESP_LOGI(TAG, "done after %d of %d lines%s", at, count, bad ? ", with BAD lines" : ", all good");
}

// False: the line waits.
static bool run(const char* text, int64_t since) {
    if (strncmp(text, "wait ", 5) == 0) {
        if (!state_is(text + 5)) {
            if (since < WAIT_MAX) {
                return false;
            }
            trouble(text);
        } else {
            ESP_LOGI(TAG, "%s: after %d ms", text, (int)(since / 1000));
        }
        return true;
    }
    ESP_LOGI(TAG, "%s", text);
    if (strncmp(text, "pad", 3) == 0) {
        if (!usb_pad_test(text[3] != '\0' ? text + 4 : "")) {
            trouble(text);
        }
    } else if (strncmp(text, "key ", 4) == 0) {
        QueueHandle_t     queue = NULL;
        bsp_input_event_t event = {.type = INPUT_EVENT_TYPE_SCANCODE};
        bsp_input_get_queue(&queue);
        event.args_scancode.scancode = strtoul(text + 4, NULL, 16);
        xQueueSend(queue, &event, 0);
        event.args_scancode.scancode |= BSP_INPUT_SCANCODE_RELEASE_MODIFIER;
        xQueueSend(queue, &event, 0);
    } else if (strncmp(text, "expect ", 7) == 0) {
        if (state_is(text + 7)) {
            ESP_LOGI(TAG, "good: the state is \"%s\"", screen != NULL ? screen : autorun_state());
        } else {
            trouble(text);
        }
    } else if (strncmp(text, "shot ", 5) == 0) {
        shot(text + 5);
    } else if (strcmp(text, "note") == 0 || strcmp(text, "remember") == 0 || strcmp(text, "compare") == 0) {
        player(text[0] == 'r', text[0] == 'c');
    } else if (strncmp(text, "do ", 3) == 0) {
        autorun_command(text + 3);
    } else if (strcmp(text, "leave") == 0) {
        autorun_leave();
    } else {
        trouble(text);
    }
    return true;
}

void autorun_step(void) {
    if (!on || at >= count) {
        return;
    }
    const int64_t since = esp_timer_get_time() - line_from - lines[at].ms * 1000LL;
    if (since < 0 || !run(lines[at].text, since)) {
        return;
    }
    line_from = esp_timer_get_time();
    if (++at == count) {
        autorun_leave();
    }
}
