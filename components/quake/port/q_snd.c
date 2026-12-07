// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quake's sound driver for the Tanmatsu: SNDDMA_*, as snd_dos.c is on a PC
// with a Sound Blaster.
//
// The engine mixes into a ring buffer, ahead of where the "DMA" reads
// (SNDDMA_GetDMAPos()). Here the reader is the audio task (port/audio.c):
// for each block it takes the next frames from the ring, adds the CD music
// (port/cd_ogg.c) and sends them to the codec. 44100 Hz 16-bit stereo, the
// codec's own format, so the audio task only copies.

// The engine first: its common.h makes false and true an enum, which
// stdbool.h (in many of the headers below) must not have made macros yet.
#include "quakedef.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_log.h"

#include "audio.h"
#include "cd_ogg.h"
#include "q_tanmatsu.h"


static const char TAG[] = "q_snd";

// 8192 frames is 186 ms at 44100 Hz. The engine mixes 100 ms ahead
// (_snd_mixahead), and the audio task reads 512 frames (11.6 ms) at a time.
#define RING_FRAMES 8192

// In internal RAM: the audio task reads it for every block, and the engine
// writes it every frame.
static DRAM_ATTR int16_t ring[RING_FRAMES * 2];
static volatile int      read_frame;  // where the audio task reads next
static bool              started;

static void fill(int16_t* out, int frames) {
    int pos = read_frame;
    for (int i = 0; i < frames; i++) {
        out[i * 2]     = ring[pos * 2];
        out[i * 2 + 1] = ring[pos * 2 + 1];
        // Played: silence, should the engine stop mixing for a while (a
        // level that loads). Otherwise the last lap of the ring plays on in
        // a loop. The engine only mixes ahead of this position.
        ring[pos * 2]     = 0;
        ring[pos * 2 + 1] = 0;
        pos            = (pos + 1) & (RING_FRAMES - 1);
    }
    read_frame = pos;
    cd_ogg_mix(out, frames);
}

qboolean SNDDMA_Init(void) {
    memset(ring, 0, sizeof(ring));
    read_frame = 0;

    shm                   = &sn;
    shm->splitbuffer      = 0;
    shm->speed            = AUDIO_SAMPLE_RATE;
    shm->samplebits       = 16;
    shm->channels         = 2;
    shm->soundalive       = true;
    shm->samples          = RING_FRAMES * 2;  // in mono samples
    shm->samplepos        = 0;
    shm->submission_chunk = 1;
    shm->buffer           = (unsigned char*)ring;

    if (!started) {
        const esp_err_t res = audio_start(fill);
        if (res != ESP_OK) {
            ESP_LOGE(TAG, "No sound: %s", esp_err_to_name(res));
            return false;
        }
        started = true;
    }
    Con_Printf("%d Hz 16 bit stereo sound\n", AUDIO_SAMPLE_RATE);
    return true;
}

// In mono samples, as the engine counts.
int SNDDMA_GetDMAPos(void) {
    shm->samplepos = read_frame * 2;
    return shm->samplepos;
}

void SNDDMA_Submit(void) {
}

// The engine calls this when it shuts down. The audio task goes on, with
// silence, until the app stops: q_snd_stop() ends it.
void SNDDMA_Shutdown(void) {
    memset(ring, 0, sizeof(ring));
}

void q_snd_stop(void) {
    if (started) {
        audio_stop();
        started = false;
    }
}
