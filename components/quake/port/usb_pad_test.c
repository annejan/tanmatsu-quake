// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A made-up USB gamepad for the test runs (port/autorun.c): the bytes of its
// reports go through badge_hid's own decoder. Not in a release build.
// As in tanmatsu-rtcw, components/engine/port/ef_usb_test.c.

#include <stdlib.h>
#include <string.h>

#include "usb_pad.h"

// Two sticks, a hat, brake and accelerator (the triggers), 16 buttons.
static const uint8_t descriptor[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,                                                              // a gamepad
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35, 0x81, 0x02,  // X Y Z Rz
    0x05, 0x02, 0x95, 0x02, 0x09, 0xC5, 0x09, 0xC4, 0x81, 0x02,                                      // brake, accelerator
    0x05, 0x01, 0x09, 0x39, 0x15, 0x00, 0x25, 0x07, 0x75, 0x04, 0x95, 0x01, 0x81, 0x42,              // hat
    0x75, 0x04, 0x95, 0x01, 0x81, 0x03,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x10, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x10, 0x81, 0x02, 0xC0};

// A Stadia controller: report id 3, the buttons listed backwards, and each
// trigger as an axis and a button: the left one is 20, the right one 19.
static const uint8_t stadia[] = {
    0x05, 0x01, 0x09, 0x05, 0xa1, 0x01, 0x85, 0x03, 0x05, 0x01, 0x75, 0x04, 0x95, 0x01, 0x25, 0x07, 0x46, 0x3b, 0x01, 0x65, 0x14, 0x09, 0x39, 0x81, 0x42,
    0x45, 0x00, 0x65, 0x00, 0x75, 0x01, 0x95, 0x04, 0x81, 0x01, 0x05, 0x09, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x0f, 0x09, 0x12, 0x09, 0x11, 0x09,
    0x14, 0x09, 0x13, 0x09, 0x0d, 0x09, 0x0c, 0x09, 0x0b, 0x09, 0x0f, 0x09, 0x0e, 0x09, 0x08, 0x09, 0x07, 0x09, 0x05, 0x09, 0x04, 0x09, 0x02, 0x09, 0x01,
    0x81, 0x02, 0x75, 0x01, 0x95, 0x01, 0x81, 0x01, 0x05, 0x01, 0x15, 0x01, 0x26, 0xff, 0x00, 0x09, 0x01, 0xa1, 0x00, 0x09, 0x30, 0x09, 0x31, 0x75, 0x08,
    0x95, 0x02, 0x81, 0x02, 0xc0, 0x09, 0x01, 0xa1, 0x00, 0x09, 0x32, 0x09, 0x35, 0x75, 0x08, 0x95, 0x02, 0x81, 0x02, 0xc0, 0x05, 0x02, 0x75, 0x08, 0x95,
    0x02, 0x15, 0x00, 0x26, 0xff, 0x00, 0x09, 0xc5, 0x09, 0xc4, 0x81, 0x02, 0x05, 0x0c, 0x15, 0x00, 0x25, 0x01, 0x09, 0xe9, 0x09, 0xea, 0x75, 0x01, 0x95,
    0x02, 0x81, 0x02, 0x09, 0xcd, 0x95, 0x01, 0x81, 0x02, 0x95, 0x05, 0x81, 0x01, 0x85, 0x05, 0x06, 0x0f, 0x00, 0x09, 0x97, 0x75, 0x10, 0x95, 0x02, 0x27,
    0xff, 0xff, 0x00, 0x00, 0x91, 0x02, 0xc0};
static const uint8_t stadia_order[15] = {18, 17, 20, 19, 13, 12, 11, 15, 14, 8, 7, 5, 4, 2, 1};

// The same report as a Stadia controller sends it: a trigger presses its
// button from about a quarter of its way. The left one pulled through is
// 03 08 04 00 80 80 80 80 ff 00 00, the right one 03 08 08 00 80 80 80 80 00 ff 00.
static gamepad_report_t as_stadia(const uint8_t r[9]) {
    uint8_t s[11] = {3, r[6] > 7 ? 8 : r[6], 0, 0, r[0], r[1], r[2], r[3], r[4], r[5], 0};
    if (r[4] >= 64) s[2] |= 0x04;
    if (r[5] >= 64) s[2] |= 0x08;
    for (int i = 0; i < 15; i++) {
        const int b = stadia_order[i] == 20 ? 9 : stadia_order[i] == 19 ? 10 : stadia_order[i];
        if (b <= 16 && (r[7 + (b - 1) / 8] >> (b - 1) % 8 & 1)) s[2 + i / 8] |= 1u << i % 8;
    }
    return handle_gamepad_event(s, sizeof s);
}

// Names of buttons, "A+UP+LX=255". "" lets go of all, "OUT" pulls the pad out,
// "STADIA" plugs in the other kind. L2 and R2 are the buttons at the end of
// the triggers' way; LT=255 is the way alone.
// False: a name that is not known, or a report that did not decode.
bool usb_pad_test(const char* what) {
    static const struct { const char* name; int button; } buttons[] = {
        {"A", 1}, {"B", 2}, {"X", 4}, {"Y", 5}, {"L1", 7}, {"R1", 8}, {"L2", 9}, {"R2", 10}, {"BACK", 11}, {"START", 12}, {"L3", 14}, {"R3", 15}};
    static const char* const axes[] = {"LX=", "LY=", "RX=", "RY=", "LT=", "RT="};
    static bool open, other;
    uint8_t     r[9] = {128, 128, 128, 128, 0, 0, 15, 0, 0};
    bool        up = false, down = false, left = false, right = false;
    char        text[80], *next = text;
    if (strcmp(what, "OUT") == 0) {
        usb_pad_feed(NULL);
        return true;
    }
    if (strcmp(what, "STADIA") == 0) {
        usb_pad_feed(NULL);
        open = other = decode_descriptor_register_driver(stadia, sizeof stadia, 0, 0, 0) == ESP_OK;
        return open;
    }
    if (!open) open = decode_descriptor_register_driver(descriptor, sizeof descriptor, 0, 0, 0) == ESP_OK;
    strncpy(text, what, sizeof text - 1), text[sizeof text - 1] = '\0';
    for (char* w; (w = strsep(&next, "+")) != NULL;) {
        bool known = *w == '\0';
        for (unsigned i = 0; i < sizeof buttons / sizeof buttons[0]; i++) {
            if (strcmp(w, buttons[i].name) == 0) r[7 + (buttons[i].button - 1) / 8] |= 1u << (buttons[i].button - 1) % 8, known = true;
        }
        for (unsigned i = 0; i < 6; i++) if (strncmp(w, axes[i], 3) == 0) r[i] = (uint8_t)atoi(w + 3), known = true;
        if (strcmp(w, "UP") == 0) up = known = true;
        if (strcmp(w, "DOWN") == 0) down = known = true;
        if (strcmp(w, "LEFT") == 0) left = known = true;
        if (strcmp(w, "RIGHT") == 0) right = known = true;
        if (!known) return false;
    }
    r[6] = up ? (right ? 1 : left ? 7 : 0) : down ? (right ? 3 : left ? 5 : 4) : right ? 2 : left ? 6 : 15;
    const gamepad_report_t g = other ? as_stadia(r) : handle_gamepad_event(r, sizeof r);
    if (!open || !g.valid) return false;
    usb_pad_feed(&g);
    return true;
}
