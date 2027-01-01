// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A test run with nobody at the buttons, from a script on the card. Not in a
// release build. The script, one command a line, each after a pause in ms:
//
//   1000 wait menu main      until the game's state begins so, 90 s at most
//   100  pad A+LX=255        a made-up gamepad (port/usb_pad_test.c)
//   100  pad                 all of it let go
//   100  key 1c              a key of the badge, as its scancode in hex
//   0    expect play         a line with BAD in the log when it is not so
//   0    shot name           the picture, as shots/name.bmp
//   0    note                where the player is, and more
//   0    remember            the same, and compare later
//   0    compare
//   0    do <command>        one of the game's own console commands
//   0    leave               as the power button; so does the end of the script
//
// The first line may be "limit <seconds>": then the app leaves, whatever the
// game does. The file is renamed first, so a crash cannot start it again.
// The last line of a run in the log is "AUTORUN done".
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef Q_RELEASE
static inline void autorun_start(const char* folder) { (void)folder; }
static inline void autorun_step(void) {}
static inline void autorun_screen(const char* name) { (void)name; }
static inline void autorun_done(void) {}
#else
void autorun_start(const char* folder);

// From the place that reads the keys, also where the game waits for one.
void autorun_step(void);

// The state while the game does not run yet: a screen of main.c. NULL: the
// game runs.
void autorun_screen(const char* name);

// The app goes back to the launcher: the result, if a script ran.
void autorun_done(void);

// The game's part (q_pad.c). What is on the screen, in a few words:
const char* autorun_state(void);
// The player, for "note" and "compare": a line for the log, and numbers that
// a saved game has to bring back.
void autorun_player(char* line, size_t size, float numbers[8]);
const uint16_t* autorun_picture(int* width, int* height);  // RGB565
void autorun_command(const char* command);
void autorun_leave(void);
#endif

#ifdef __cplusplus
}
#endif
