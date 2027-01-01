// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// See usb_pad.h. After tanmatsu-eliteforce components/engine/port/ef_pad.c.

#include "usb_pad.h"

#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "badge_hid_host.h"
#include "esp_timer.h"

#define TRIGGER      60  // of 255: from here a trigger is a pressed button
#define STICK_KEY    70  // of 127: from here the left stick is the cross in a menu
#define DEAD         18  // of 127
#define REPEAT_FROM  450000
#define REPEAT_EVERY 120000
#define DEAD_KEY     -1  // in sent[]: down, but it does nothing

static atomic_bool there, testing;
static atomic_uint now_down, pressed;      // the buttons as they are, and all that were down since usb_pad_keys()
static atomic_uint sticks = 0x80808080u;  // four bytes
static int         sent[PAD_BUTTONS];     // what each button was sent as

static void sample(const gamepad_report_t* g) {
    atomic_store(&there, g != NULL);
    if (g == NULL) {
        atomic_store(&now_down, 0);
        atomic_store(&sticks, 0x80808080u);
        return;
    }
    if (!g->valid) {
        return;
    }
    const bool down[PAD_BUTTONS] = {
        [PAD_A]     = g->buttons.a,      [PAD_B]    = g->buttons.b,
        [PAD_X]     = g->buttons.x,      [PAD_Y]    = g->buttons.y,
        [PAD_BACK]  = g->buttons.select, [PAD_L3]   = g->buttons.l3,
        [PAD_START] = g->buttons.start,  [PAD_R3]   = g->buttons.r3,
        [PAD_L1]    = g->buttons.l1,     [PAD_R1]   = g->buttons.r1,
        [PAD_UP]    = g->dpad_up,        [PAD_DOWN] = g->dpad_down,
        [PAD_LEFT]  = g->dpad_left,      [PAD_RIGHT] = g->dpad_right,
        [PAD_L2]    = g->buttons.l2 || g->lt > TRIGGER,
        [PAD_R2]    = g->buttons.r2 || g->rt > TRIGGER,
    };
    unsigned bits = 0;
    for (int i = 0; i < PAD_BUTTONS; i++) {
        bits |= (unsigned)down[i] << i;
    }
    atomic_store(&now_down, bits);
    atomic_fetch_or(&pressed, bits);
    atomic_store(&sticks, (unsigned)g->lx | (unsigned)g->ly << 8 | (unsigned)g->rx << 16 | (unsigned)g->ry << 24);
}

void usb_pad_poll(void) {
    if (!atomic_load(&testing)) {
        badge_hid_state_t state;
        badge_hid_get_state(&state);
        // Not device_connected: that one is false when any USB device was pulled.
        sample(state.gamepad_seen ? &state.gamepad : NULL);
    }
}

void usb_pad_feed(const gamepad_report_t* report) {
    atomic_store(&testing, true);
    sample(report);
}

bool usb_pad_there(void) {
    return atomic_load(&there);
}

// The left stick as a direction of the cross, one at a time.
static unsigned stick_as_cross(void) {
    const unsigned s = atomic_load(&sticks);
    const int      x = (int)(s & 255) - 128, y = (int)(s >> 8 & 255) - 128;
    if (abs(x) > abs(y)) {
        return x > STICK_KEY ? 1u << PAD_RIGHT : x < -STICK_KEY ? 1u << PAD_LEFT : 0;
    }
    return y > STICK_KEY ? 1u << PAD_DOWN : y < -STICK_KEY ? 1u << PAD_UP : 0;
}

void usb_pad_keys(const int keys[PAD_BUTTONS], bool menu, void (*key)(int key, bool down)) {
    static int64_t next[PAD_BUTTONS];  // when it repeats
    const int64_t  time = esp_timer_get_time();
    unsigned       held = atomic_load(&now_down);
    unsigned       hit  = atomic_exchange(&pressed, 0) | held;
    if (menu) {
        held |= stick_as_cross();
        hit |= held;
    }
    for (int i = 0; i < PAD_BUTTONS; i++) {
        const bool down = held >> i & 1;
        if (sent[i] != 0 && !down) {
            if (sent[i] != DEAD_KEY) {
                key(sent[i], false);
            }
            sent[i] = 0;
        } else if (sent[i] != 0 && menu && i >= PAD_UP && i <= PAD_RIGHT && sent[i] == keys[i] && time >= next[i]) {
            key(sent[i], false);  // Quake takes a second press without a release for nothing
            key(sent[i], true);
            next[i] = time + REPEAT_EVERY;
        } else if (sent[i] == 0 && (hit >> i & 1)) {
            if (keys[i] != 0) {
                key(keys[i], true);
                if (!down) {
                    key(keys[i], false);
                }
            }
            if (down) {
                sent[i] = keys[i] != 0 ? keys[i] : DEAD_KEY;
                next[i] = time + REPEAT_FROM;
            }
        }
    }
}

void usb_pad_forget(void) {
    const unsigned held = atomic_load(&now_down) | stick_as_cross();
    atomic_store(&pressed, 0);
    for (int i = 0; i < PAD_BUTTONS; i++) {
        sent[i] = held >> i & 1 ? DEAD_KEY : 0;
    }
}

// Round, from 0 at the edge of the dead zone to 1 at the end.
static void stick(int x, int y, bool fine, float out[2]) {
    const float a = (float)(x - 128), b = (float)(y - 128);
    const float d = sqrtf(a * a + b * b);
    out[0] = out[1] = 0.0f;
    if (d > DEAD) {
        float v = d >= 127.0f ? 1.0f : (d - DEAD) / (127 - DEAD);
        if (fine) {
            v *= sqrtf(v);
        }
        out[0] = a * v / d;
        out[1] = b * v / d;
    }
}

void usb_pad_sticks(float out[4]) {
    const unsigned s = atomic_load(&sticks);
    stick((int)(s & 255), (int)(s >> 8 & 255), false, out);
    stick((int)(s >> 16 & 255), (int)(s >> 24), true, out + 2);
}
