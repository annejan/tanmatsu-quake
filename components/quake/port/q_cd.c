// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quake's CD player (cdaudio.h) for the Tanmatsu: the tracks are Ogg Vorbis
// files on the SD card, and port/cd_ogg.c plays them.
//
// The music folder is music/ in the game's folder (id1/music, or
// hipnotic/music for a mission pack), as in the 2021 re-release. A mission
// pack without its own music plays the tracks of id1.

// The engine first: its common.h makes false and true an enum, which
// stdbool.h (in many of the headers below) must not have made macros yet.
#include "quakedef.h"

#include <stdbool.h>
#include <stdio.h>
#include <sys/stat.h>

#include "esp_log.h"
#include "esp_timer.h"

#include "cd_ogg.h"
#include "q_tanmatsu.h"


static const char TAG[] = "q_cd";

static bool enabled;
static int  playing_track;  // 0: none
static bool playing_loop;
static bool paused;
static int  last_volume = -1;

static bool folder_exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

int CDAudio_Init(void) {
    if (COM_CheckParm("-nocdaudio")) {
        return -1;
    }
    char path[MAX_OSPATH + 8];
    snprintf(path, sizeof(path), "%s/music", com_gamedir);
    if (!folder_exists(path)) {
        snprintf(path, sizeof(path), "%s/id1/music", Q_DATA_DIR);
    }
    cd_ogg_set_folder(path);
    enabled = true;
    ESP_LOGI(TAG, "Music from %s", path);
    Con_Printf("CD music from %s\n", path);
    return 0;
}

void CDAudio_Play(byte track, qboolean looping) {
    if (!enabled) {
        return;
    }
    if (track == playing_track && !paused && cd_ogg_playing()) {
        return;
    }
    const int64_t         start  = esp_timer_get_time();
    const cd_ogg_result_t result = cd_ogg_play(track, looping);
    switch (result) {
        case CD_OGG_OK:
            playing_track = track;
            playing_loop  = looping;
            paused        = false;
            ESP_LOGI(TAG, "Track %d in %lld ms", track, (esp_timer_get_time() - start) / 1000);
            break;
        case CD_OGG_NO_FILE: playing_track = 0; break;  // track 1 is the data, and a track may be missing
        case CD_OGG_NO_MEMORY:
            playing_track = 0;
            Con_Printf("CD track %d does not fit in memory: see tools/music.sh\n", track);
            break;
        default:
            playing_track = 0;
            Con_Printf("CD track %d does not play\n", track);
            break;
    }
}

void CDAudio_Stop(void) {
    if (enabled) {
        cd_ogg_stop();
        playing_track = 0;
        paused        = false;
    }
}

void CDAudio_Pause(void) {
    if (enabled && playing_track != 0) {
        cd_ogg_pause(true);
        paused = true;
    }
}

void CDAudio_Resume(void) {
    if (enabled && paused) {
        cd_ogg_pause(false);
        paused = false;
    }
}

void CDAudio_Shutdown(void) {
    if (enabled) {
        cd_ogg_shutdown();
        enabled = false;
    }
}

// Once a frame: the music volume from the menu (bgmvolume, 0 to 1).
void CDAudio_Update(void) {
    if (!enabled) {
        return;
    }
    int volume = (int)(bgmvolume.value * 255.0f);
    if (volume < 0) {
        volume = 0;
    } else if (volume > 255) {
        volume = 255;
    }
    if (volume != last_volume) {
        cd_ogg_set_volume(volume);
        last_volume = volume;
    }
}
