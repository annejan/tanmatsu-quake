// SPDX-FileCopyrightText: 1996-1997 Id Software, Inc.
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Quake's system driver for the Tanmatsu. It takes the place of the
// engine's sys_null.c: files through stdio on the SD card, the time from
// esp_timer, and the two ways out (Sys_Quit(), Sys_Error()) back to the
// launcher, with the reason on the panel for an error.

// The engine first: its common.h makes false and true an enum, which
// stdbool.h (in many of the headers below) must not have made macros yet.
#include "quakedef.h"
#include "quakegeneric.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "q_tanmatsu.h"
#include "tpk_crashlog.h"

static const char TAG[] = "q_sys";

qboolean isDedicated;

// Files

// The engine keeps the PAK files open while it runs, and opens a few more
// for a moment: config.cfg, a saved game, a demo.
#define MAX_HANDLES 16
static FILE* sys_handles[MAX_HANDLES];

static int findhandle(void) {
    for (int i = 1; i < MAX_HANDLES; i++) {
        if (sys_handles[i] == NULL) {
            return i;
        }
    }
    Sys_Error("out of file handles");
    return -1;
}

static int filelength(FILE* f) {
    const long pos = ftell(f);
    fseek(f, 0, SEEK_END);
    const long end = ftell(f);
    fseek(f, pos, SEEK_SET);
    return (int)end;
}

int Sys_FileOpenRead(char* path, int* hndl) {
    const int i = findhandle();
    FILE*     f = fopen(path, "rb");
    if (f == NULL) {
        *hndl = -1;
        return -1;
    }
    // The engine reads the PAK files in pieces of a few KB: a larger
    // buffer means fewer, larger reads from the card.
    setvbuf(f, NULL, _IOFBF, 16 * 1024);
    sys_handles[i] = f;
    *hndl          = i;
    return filelength(f);
}

int Sys_FileOpenWrite(char* path) {
    const int i = findhandle();
    FILE*     f = fopen(path, "wb");
    if (f == NULL) {
        Sys_Error("Error opening %s: %s", path, strerror(errno));
    }
    sys_handles[i] = f;
    return i;
}

void Sys_FileClose(int handle) {
    if (handle > 0 && handle < MAX_HANDLES && sys_handles[handle] != NULL) {
        fclose(sys_handles[handle]);
        sys_handles[handle] = NULL;
    }
}

void Sys_FileSeek(int handle, int position) {
    fseek(sys_handles[handle], position, SEEK_SET);
}

int Sys_FileRead(int handle, void* dest, int count) {
    return (int)fread(dest, 1, count, sys_handles[handle]);
}

int Sys_FileWrite(int handle, void* data, int count) {
    return (int)fwrite(data, 1, count, sys_handles[handle]);
}

int Sys_FileTime(char* path) {
    struct stat st;
    return stat(path, &st) == 0 ? 1 : -1;
}

void Sys_mkdir(char* path) {
    mkdir(path, 0777);
}

// System

void Sys_MakeCodeWriteable(unsigned long startaddr, unsigned long length) {
    (void)startaddr;
    (void)length;
}

void Sys_Error(char* error, ...) {
    static char message[512];
    va_list     args;
    va_start(args, error);
    vsnprintf(message, sizeof(message), error, args);
    va_end(args);
    ESP_LOGE(TAG, "Sys_Error: %s", message);
    q_tanmatsu_fatal(message);
}

void Sys_Printf(char* fmt, ...) {
#ifndef Q_RELEASE
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
#else
    (void)fmt;
#endif
}

void Sys_Quit(void) {
    Host_Shutdown();
    q_tanmatsu_quit();
}

double Sys_FloatTime(void) {
    return esp_timer_get_time() / 1000000.0;
}

char* Sys_ConsoleInput(void) {
    return NULL;
}

void Sys_Sleep(void) {
}

// The engine reads its keys in IN_Commands(), once a frame. But a question
// with yes or no (SCR_ModalMessage()) runs no frames: it sets key_count below
// 0, calls this until it has its answer, and hung here when this did nothing.
void Sys_SendKeyEvents(void) {
    if (key_count >= 0) {
        return;
    }
    int down, key;
    if (QG_GetKey(&down, &key)) {
        Key_Event(key, down);
    } else {
        vTaskDelay(1);
    }
    tpk_crashlog_progress();
}

void Sys_HighFPPrecision(void) {
}

void Sys_LowFPPrecision(void) {
}
