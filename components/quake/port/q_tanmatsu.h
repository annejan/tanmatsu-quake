// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quake on the Tanmatsu: how the application starts the game and how the
// game gets back to the launcher.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Where the SD card is mounted, and the game's folder on it. The folder is
// Quake's base folder: id1/ (pak0.pak, pak1.pak, music/) is in it, and so
// are the mission packs (hipnotic/, rogue/). The player sees the folder as
// /quake on the card.
#define Q_SD_MOUNT "/sd"
#define Q_FOLDER   "/quake"
#define Q_DATA_DIR Q_SD_MOUNT Q_FOLDER

// The picture the engine draws: 400x240 is the panel's 800x480 at half
// size, so the PPA scales by exactly 2.
#define Q_WIDTH  400
#define Q_HEIGHT 240

// Starts the game on a task of its own and returns at once. The display, the
// audio codec and the SD card must be up, and the card mounted at
// Q_SD_MOUNT.
// `game` is the folder of a mission pack ("hipnotic", "rogue"), or NULL for
// Quake itself.
// `show_error` shows a text on the panel and waits until the player has
// read it. Sys_Error() calls it when the game has to stop.
void q_tanmatsu_start(const char* game, void (*show_error)(const char* message));

// Goes back to the launcher at once. Does not return.
void q_tanmatsu_quit(void) __attribute__((noreturn));

// The power button. The first call asks the game to stop, so that it writes
// config.cfg. A second call goes back to the launcher at once, and so does
// a game that has not stopped after five seconds. Any task may call this.
void q_tanmatsu_leave(void);

// The game stops with this message (Sys_Error()): shows it on the panel,
// then goes back to the launcher. Does not return.
void q_tanmatsu_fatal(const char* message) __attribute__((noreturn));

// The frame rate in a corner of the picture, on or off (Fn+F).
void q_vid_toggle_fps(void);

// The picture that went to the panel last, for a test run (autorun.c).
const uint16_t* q_vid_picture(void);

// Once a frame: the gamepad's changes, as Quake's keys (q_pad.c).
void q_pad_frame(void (*key)(int key, bool down));

// Stop taking the badge's input events, so that somebody else can read
// them (the error screen).
void q_input_stop(void);

// Start and stop the sound output (q_snd.c).
void q_snd_stop(void);

#ifdef __cplusplus
}
#endif
