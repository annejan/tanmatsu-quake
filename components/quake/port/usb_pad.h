// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A USB gamepad: its buttons as keys, its sticks as numbers. What the keys
// are is the caller's business (port/q_pad.c for the game, main.c for the
// screens before it).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "badge_hid_drivers.h"

#ifdef __cplusplus
extern "C" {
#endif

// By their place on the pad, as on an Xbox pad: A is the lowest of the four.
typedef enum {
    PAD_A,
    PAD_B,
    PAD_X,
    PAD_Y,
    PAD_BACK,
    PAD_START,
    PAD_L3,
    PAD_R3,
    PAD_L1,
    PAD_R1,
    PAD_UP,
    PAD_DOWN,
    PAD_LEFT,
    PAD_RIGHT,
    PAD_L2,
    PAD_R2,
    PAD_BUTTONS,
} pad_button_t;

// Looks at the pad. The input task calls this 100 times a second, so that a
// tap between two pictures is not lost.
void usb_pad_poll(void);

// True while a pad is connected.
bool usb_pad_there(void);

// Sends what changed since the last call to `key`, as the keys of keys[]; 0
// is a button without one. A button goes up as the key it went down as, also
// when keys[] is another one by then. In a menu the left stick works as the
// cross, and a direction repeats.
void usb_pad_keys(const int keys[PAD_BUTTONS], bool menu, void (*key)(int key, bool down));

// What is down now does nothing any more until it was let go.
void usb_pad_forget(void);

// The sticks, -1 to 1: left x, left y, right x, right y. Down and right are
// positive. The dead zone is out of it, and the right stick is finer near
// the middle.
void usb_pad_sticks(float out[4]);

// For a test run (port/usb_pad_test.c): this is the pad from now on. NULL is
// no pad.
void usb_pad_feed(const gamepad_report_t* report);
bool usb_pad_test(const char* what);

#ifdef __cplusplus
}
#endif
