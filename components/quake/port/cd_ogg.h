// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The game's CD music, from Ogg Vorbis files on the SD card (cd_ogg.c).

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CD_OGG_OK = 0,
    CD_OGG_NO_FILE,    // there is no file for this track
    CD_OGG_NO_MEMORY,  // the file does not fit in memory
    CD_OGG_BAD_FILE,   // the file is not Ogg Vorbis, or it does not read
} cd_ogg_result_t;

/// The folder with track02.ogg and the rest, as a full path.
void cd_ogg_set_folder(const char* path);
/// Play track02.ogg, track03.ogg and so on from that folder, in place
/// of the track that plays now. A track that does not loop plays once.
/// Call from the game task.
cd_ogg_result_t cd_ogg_play(int track, bool loop);

/// Stop the track and give its memory back. Call from the game task.
void cd_ogg_stop(void);

void cd_ogg_pause(bool pause);

/// False when no track plays, when it is paused, and when a track that does
/// not loop has played to its end.
bool cd_ogg_playing(void);

/// Volume 0 to 255.
void cd_ogg_set_volume(int volume);

/// Stop, and also give back the memory that is kept from track to track.
void cd_ogg_shutdown(void);

/// Adds the track to `frames` interleaved stereo frames at AUDIO_SAMPLE_RATE.
/// Called from the audio task (q_snd.c).
void cd_ogg_mix(int16_t* out, int frames);

#ifdef __cplusplus
}
#endif
