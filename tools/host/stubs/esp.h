// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The little of ESP-IDF and the BSP that the port's files need on a PC. The
// other headers here include this one. The clock is tools/host/main.c's: it
// goes on by a fixed time for each picture, so each run is the same.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int esp_err_t;
#define ESP_OK                0
#define ESP_FAIL              -1
#define ESP_ERR_NOT_SUPPORTED 0x106
static inline const char* esp_err_to_name(esp_err_t e) { return e == ESP_OK ? "ESP_OK" : "error"; }

#define ESP_LOG(l, tag, ...) (fprintf(stderr, l " (%d) %s: ", (int)(esp_timer_get_time() / 1000), tag), fprintf(stderr, __VA_ARGS__), fputc('\n', stderr))
#define ESP_LOGE(tag, ...) ESP_LOG("E", tag, __VA_ARGS__)
#define ESP_LOGW(tag, ...) ESP_LOG("W", tag, __VA_ARGS__)
#define ESP_LOGI(tag, ...) ESP_LOG("I", tag, __VA_ARGS__)
#define ESP_LOGD(tag, ...) ((void)(tag))
#define ESP_LOG_BUFFER_HEX(tag, data, size) ((void)(tag))

int64_t esp_timer_get_time(void);
void    host_wait(int ms);

// FreeRTOS: no tasks, and a queue that only tools/host/main.c fills.
typedef void*    TaskHandle_t;
typedef void*    QueueHandle_t;
typedef int      BaseType_t;
typedef uint32_t TickType_t;
#define pdTRUE  1
#define pdFALSE 0
#define pdPASS  1
#define portMAX_DELAY     0xffffffffu
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
#define vTaskDelay(t)     host_wait((int)(t))
#define vTaskDelete(t)    ((void)(t))
#define xTaskGetCurrentTaskHandle() ((TaskHandle_t)NULL)
#define xTaskCreatePinnedToCore(f, name, stack, arg, priority, handle, core) ((void)(f), (BaseType_t)pdPASS)
#define xQueueCreate(n, size) ((QueueHandle_t)1)
#define xQueueReset(q)        ((void)(q))
#define vQueueDelete(q)       ((void)(q))
#define xQueueSend(q, e, t)   ((void)(q), host_queue_send(e))
BaseType_t host_queue_send(const void* event);
BaseType_t xQueueReceive(QueueHandle_t q, void* event, TickType_t wait);

#define EXT_RAM_BSS_ATTR
#define IRAM_ATTR
#define DRAM_ATTR
#define heap_caps_malloc(size, caps)    malloc(size)
#define heap_caps_calloc(n, size, caps) calloc(n, size)
#define heap_caps_free(p)               free(p)
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_SPIRAM   2
#define MALLOC_CAP_8BIT     4
#define heap_caps_get_free_size(c)         ((size_t)0)
#define heap_caps_get_minimum_free_size(c) ((size_t)0)

#if !defined(__GLIBC__) || __GLIBC__ < 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ < 38)
size_t strlcpy(char* to, const char* from, size_t size);
#endif
