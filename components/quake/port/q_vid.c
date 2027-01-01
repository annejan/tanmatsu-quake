// SPDX-FileCopyrightText: 1996-1997 Id Software, Inc.
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Quake's video driver for the Tanmatsu. It takes the place of the engine's
// vid_null.c and of the QG_DrawFrame() and QG_SetPalette() of quakegeneric:
// the engine draws 8-bit pictures of Q_WIDTH x Q_HEIGHT, and this file
// turns each into RGB565 through the palette and hands it to port/display.c,
// which scales it by 2 with the PPA and puts it on the panel.
//
// The engine draws into one 8-bit buffer. The conversion is done at once in
// VID_Update(), into one of two RGB565 pictures, so the engine can draw the
// next frame while the panel takes the previous picture.

// The engine first: its common.h makes false and true an enum, which
// stdbool.h (in many of the headers below) must not have made macros yet.
#include "quakedef.h"
#include "d_local.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "display.h"
#include "q_tanmatsu.h"
#include "tpk_crashlog.h"


static const char TAG[] = "q_vid";

viddef_t vid;  // global video state

static byte*     frame;        // what the engine draws, 8 bits a pixel
static short*    zbuffer;
static byte*     surfcache;
static uint16_t* pictures[2];  // RGB565, for the panel
static int       back;         // the picture to convert into next
static uint16_t* lut;          // the palette as RGB565, in internal RAM
static bool      display_ready;
static bool      show_fps;
static int       fps_now, fps_count;
static int64_t   fps_second_start;

#ifndef Q_RELEASE
static int64_t stat_start;
static int     stat_frames;
static int64_t stat_convert_us, stat_present_us;
#endif

void q_vid_toggle_fps(void) {
    show_fps = !show_fps;
}

const uint16_t* q_vid_picture(void) {
    return pictures[back ^ 1];
}

static void set_palette(const unsigned char* palette) {
    if (lut == NULL) {
        return;
    }
    for (int i = 0; i < 256; i++) {
        const unsigned r = palette[i * 3], g = palette[i * 3 + 1], b = palette[i * 3 + 2];
        lut[i]           = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
    }
}

void VID_SetPalette(unsigned char* palette) {
    set_palette(palette);
}

// The engine calls this for the flashes of colour: damage, a power-up,
// under water.
void VID_ShiftPalette(unsigned char* palette) {
    set_palette(palette);
}

static void* alloc_psram(size_t size) {
    return heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void VID_Init(unsigned char* palette) {
    lut     = heap_caps_calloc(256, sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    frame   = alloc_psram(Q_WIDTH * Q_HEIGHT);
    zbuffer = alloc_psram(Q_WIDTH * Q_HEIGHT * sizeof(short));
    const int surfcache_size = D_SurfaceCacheForRes(Q_WIDTH, Q_HEIGHT);
    surfcache                = alloc_psram(surfcache_size);
    if (lut == NULL || frame == NULL || zbuffer == NULL || surfcache == NULL) {
        Sys_Error("Not enough memory for the video buffers");
    }

    vid.maxwarpwidth = vid.width = vid.conwidth = Q_WIDTH;
    vid.maxwarpheight = vid.height = vid.conheight = Q_HEIGHT;
    vid.aspect                                     = 1.0;
    vid.numpages                                   = 1;
    vid.colormap                                   = host_colormap;
    vid.fullbright                                 = 256 - LittleLong(*((int*)vid.colormap + 2048));
    vid.buffer = vid.conbuffer = frame;
    vid.rowbytes = vid.conrowbytes = Q_WIDTH;

    d_pzbuffer = zbuffer;
    D_InitCaches(surfcache, surfcache_size);
    set_palette(palette);

    for (int i = 0; i < 2; i++) {
        pictures[i] = display_alloc_buffer(Q_WIDTH, Q_HEIGHT);
        if (pictures[i] == NULL) {
            Sys_Error("Not enough memory for the pictures");
        }
    }
    const esp_err_t res = display_init(Q_WIDTH, Q_HEIGHT);
    if (res != ESP_OK) {
        Sys_Error("The display did not start: %s", esp_err_to_name(res));
    }
    display_ready = true;
    ESP_LOGI(TAG, "%dx%d, surface cache %d KB", Q_WIDTH, Q_HEIGHT, surfcache_size / 1024);
}

void VID_Shutdown(void) {
    if (display_ready) {
        display_present_wait();
    }
}

// In internal RAM, so that the loop does not wait for code from the flash
// chip while the pictures push everything else out of the cache. Not inline:
// as a part of VID_Update() it would be in flash with the rest of it.
static IRAM_ATTR __attribute__((noinline)) void convert(uint16_t* out, const uint8_t* in, const uint16_t* table,
                                                        int count) {
    // Four pixels at a time: one 32-bit read and two 32-bit writes instead
    // of four of each. Both buffers are in PSRAM and start on a multiple of 4.
    for (int x = 0; x + 4 <= count; x += 4) {
        const uint32_t p = *(const uint32_t*)(in + x);
        uint32_t*      q = (uint32_t*)(out + x);
        q[0]             = table[p & 0xFF] | ((uint32_t)table[(p >> 8) & 0xFF] << 16);
        q[1]             = table[(p >> 16) & 0xFF] | ((uint32_t)table[p >> 24] << 16);
    }
}

// A 3x5 digit font for the frame rate, one bit for each pixel, top row first.
static const uint16_t digit_font[10] = {
    075557, 022222, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717,
};

// Drawn into the RGB565 picture, so that it is not in the game's
// screenshots.
static void draw_fps(uint16_t* picture) {
    const int s = 2;
    char      text[8];
    int       len = snprintf(text, sizeof(text), "%d", fps_now);
    if (len > 4) {
        len = 4;
    }
    for (int c = 0; c < len; c++) {
        const uint16_t glyph = digit_font[text[c] - '0'];
        for (int y = 0; y < 5; y++) {
            for (int x = 0; x < 3; x++) {
                const bool     on     = (glyph >> (14 - (y * 3 + x))) & 1;
                const uint16_t colour = on ? 0xFFFF : 0;
                for (int sy = 0; sy < s; sy++) {
                    uint16_t* p = picture + (s + y * s + sy) * Q_WIDTH + s + c * 4 * s + x * s;
                    for (int sx = 0; sx < s; sx++) {
                        p[sx] = colour;
                    }
                }
            }
        }
    }
}

void VID_Update(vrect_t* rects) {
    (void)rects;
    if (!display_ready) {
        return;
    }
#ifndef Q_RELEASE
    const int64_t t0 = esp_timer_get_time();
#endif
    uint16_t* picture = pictures[back];
    convert(picture, frame, lut, Q_WIDTH * Q_HEIGHT);
    if (show_fps) {
        draw_fps(picture);
    }
#ifndef Q_RELEASE
    const int64_t t1 = esp_timer_get_time();
#endif
    // Returns once the previous picture is on the panel, so the other
    // picture is free to convert into next time.
    display_present_async(picture);
    back ^= 1;
    tpk_crashlog_progress();

    const int64_t now = esp_timer_get_time();
    fps_count++;
    if (now - fps_second_start >= 1000000) {
        fps_now          = (int)((fps_count * 1000000LL + 500000) / (now - fps_second_start));
        fps_count        = 0;
        fps_second_start = now;
    }
#ifndef Q_RELEASE
    // The frame rate in the log every 5 s, and where a frame's time goes.
    stat_frames++;
    stat_convert_us += t1 - t0;
    stat_present_us += now - t1;
    if (stat_start == 0) {
        stat_start      = now;
        stat_frames     = 0;
        stat_convert_us = 0;
        stat_present_us = 0;
    } else if (now - stat_start >= 5000000) {
        const double frame_ms = (now - stat_start) / 1000.0 / stat_frames;
        ESP_LOGI(TAG, "%.1f fps: %.1f ms a frame, %.1f game, %.1f colour conversion, %.1f waiting for the panel",
                 1000.0 / frame_ms, frame_ms, frame_ms - (stat_convert_us + stat_present_us) / 1000.0 / stat_frames,
                 stat_convert_us / 1000.0 / stat_frames, stat_present_us / 1000.0 / stat_frames);
        stat_start      = now;
        stat_frames     = 0;
        stat_convert_us = 0;
        stat_present_us = 0;
    }
#endif
}

// The disc icon while the game loads: not drawn.
void D_BeginDirectRect(int x, int y, byte* pbitmap, int width, int height) {
    (void)x;
    (void)y;
    (void)pbitmap;
    (void)width;
    (void)height;
}

void D_EndDirectRect(int x, int y, int width, int height) {
    (void)x;
    (void)y;
    (void)width;
    (void)height;
}

// quakegeneric's video calls: vid_null.c is not in the build, so nothing
// calls these. They are here because quakegeneric.h declares them.
void QG_DrawFrame(void* pixels) {
    (void)pixels;
}

void QG_SetPalette(unsigned char palette[768]) {
    set_palette(palette);
}
