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

// Names of buttons, "A+UP+LX=255". "" lets go of all, "OUT" pulls the pad out.
// False: a name that is not known, or a report that did not decode.
bool usb_pad_test(const char* what) {
    static const struct { const char* name; int button; } buttons[] = {
        {"A", 1}, {"B", 2}, {"X", 4}, {"Y", 5}, {"L1", 7}, {"R1", 8}, {"BACK", 11}, {"START", 12}, {"L3", 14}, {"R3", 15}};
    static const char* const axes[] = {"LX=", "LY=", "RX=", "RY=", "LT=", "RT="};
    static bool open;
    uint8_t     r[9] = {128, 128, 128, 128, 0, 0, 15, 0, 0};
    bool        up = false, down = false, left = false, right = false;
    char        text[80], *next = text;
    if (strcmp(what, "OUT") == 0) {
        usb_pad_feed(NULL);
        return true;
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
    const gamepad_report_t g = handle_gamepad_event(r, sizeof r);
    if (!open || !g.valid) return false;
    usb_pad_feed(&g);
    return true;
}
