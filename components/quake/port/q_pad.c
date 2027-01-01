// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A USB gamepad in Quake. The buttons are Quake's own names for a joystick
// with many buttons (JOY1 to JOY4, AUX1 to AUX11), so Options, Customize
// controls shows them and can change them. The sticks go into the player's
// move after the mouse: the engine's own joystick code looks up and down only
// while a "mouse look" key is down, and is off in every old config.cfg.

// The engine first: its common.h makes false and true an enum, which
// stdbool.h (in many of the headers below) must not have made macros yet.
#include "quakedef.h"

#include <stdbool.h>

#include "autorun.h"
#include "q_tanmatsu.h"
#include "usb_pad.h"

static const int game_keys[PAD_BUTTONS] = {
    [PAD_A] = K_JOY1,    [PAD_B] = K_JOY2,    [PAD_X] = K_JOY3,      [PAD_Y] = K_JOY4,
    [PAD_L1] = K_AUX1,   [PAD_R1] = K_AUX2,   [PAD_L2] = K_AUX3,     [PAD_R2] = K_AUX4,
    [PAD_L3] = K_AUX5,   [PAD_R3] = K_AUX6,   [PAD_UP] = K_AUX7,     [PAD_DOWN] = K_AUX8,
    [PAD_LEFT] = K_AUX9, [PAD_RIGHT] = K_AUX10, [PAD_BACK] = K_AUX11, [PAD_START] = K_ESCAPE,
};

static char* const commands[PAD_BUTTONS] = {
    [PAD_A]    = "+jump",       // and swim up
    [PAD_B]    = "+movedown",   // swim down
    [PAD_X]    = "impulse 1",   // the axe
    [PAD_Y]    = "+showscores",
    [PAD_L1]   = "impulse 12",  // the weapon before
    [PAD_R1]   = "impulse 10",  // the next one
    [PAD_L2]   = "+jump",
    [PAD_R2]   = "+attack",
    [PAD_L3]   = "+speed",      // for the arrow keys: a full stick runs already
    [PAD_R3]   = "centerview",
    [PAD_UP]   = "impulse 7",   // rocket launcher
    [PAD_DOWN] = "impulse 5",   // super nailgun
    [PAD_LEFT] = "impulse 3",   // super shotgun
    [PAD_RIGHT] = "impulse 8",  // thunderbolt
    [PAD_BACK] = "+showscores",
};

// menu.c
extern int      bind_grab;  // the controls menu waits for the key to bind
extern unsigned m_state;    // an enum without a name
#define M_QUIT 12

// At full stick. The server lets nobody go faster (sv_maxspeed).
#define RUN   320.0f
// Degrees a second
#define YAW_SPEED   240.0f
#define PITCH_SPEED 150.0f

// An old config.cfg knows no pad, and "Reset to defaults" forgets it: when
// none of its buttons does anything, they get the commands above. So a player
// who changed or cleared some of them keeps that, and without a pad nothing
// is added to config.cfg.
static void bind_buttons(void) {
    for (int i = 0; i < PAD_BUTTONS; i++) {
        const char* now = keybindings[game_keys[i]];
        if (i != PAD_START && now != NULL && now[0] != '\0') {
            return;
        }
    }
    for (int i = 0; i < PAD_BUTTONS; i++) {
        if (commands[i] != NULL) {
            Key_SetBinding(game_keys[i], commands[i]);
        }
    }
}

void q_pad_frame(void (*key)(int key, bool down)) {
    // key_count is negative while SCR_ModalMessage() waits for a yes or a no.
    const bool question = key_count < 0 || (key_dest == key_menu && m_state == M_QUIT);
    const bool play     = key_dest == key_game && !cls.demoplayback && !con_forcedup && !question;
    const bool grab     = key_dest == key_menu && bind_grab;
    // Without a menu, on the title's demo and on the console, A opens the menu.
    const int menu_keys[PAD_BUTTONS] = {
        [PAD_A]    = question ? 'y' : key_dest == key_menu ? K_ENTER : K_ESCAPE,
        [PAD_B]    = K_ESCAPE,
        [PAD_X]    = K_BACKSPACE,
        [PAD_BACK] = K_ESCAPE,
        [PAD_START] = K_ESCAPE,
        [PAD_UP]   = K_UPARROW,
        [PAD_DOWN] = K_DOWNARROW,
        [PAD_LEFT] = K_LEFTARROW,
        [PAD_RIGHT] = K_RIGHTARROW,
    };
    if (usb_pad_there()) {
        bind_buttons();
    }
    usb_pad_keys(play || grab ? game_keys : menu_keys, !play && !grab, key);
}

// The engine calls this for each move that it sends (-Wl,--wrap=IN_Move).
void __real_IN_Move(usercmd_t* cmd);
void __wrap_IN_Move(usercmd_t* cmd) {
    __real_IN_Move(cmd);
    float s[4];
    usb_pad_sticks(s);
    if (key_dest != key_game || (s[0] == 0 && s[1] == 0 && s[2] == 0 && s[3] == 0)) {
        return;
    }
    cmd->sidemove += s[0] * RUN;
    cmd->forwardmove -= s[1] * RUN;
    cl.viewangles[YAW] -= s[2] * YAW_SPEED * (float)host_frametime;
    if (s[3] != 0) {
        // As "Invert Mouse" has it
        const float pitch = cl.viewangles[PITCH] + (m_pitch.value < 0 ? -s[3] : s[3]) * PITCH_SPEED * (float)host_frametime;
        cl.viewangles[PITCH] = pitch > 80 ? 80 : pitch < -70 ? -70 : pitch;
        V_StopPitchDrift();
    }
    // Walking does not bring the view back to the middle; a press of the right
    // stick does.
    if (cl.nodrift) {
        cl.driftmove = 0;
    }
}

#ifndef Q_RELEASE
// What a test run needs to know (port/autorun.c)

const char* autorun_state(void) {
    static const char* const menus[] = {"none", "main", "single", "load", "save", "multi", "setup", "net", "options", "video", "keys", "help", "quit"};
    static char              state[80];
    if (key_count < 0) {
        return "question";
    }
    if (key_dest == key_menu) {
        snprintf(state, sizeof(state), "menu %s%s", m_state <= M_QUIT ? menus[m_state] : "other", bind_grab ? " grab" : "");
    } else if (cls.demoplayback) {
        return "demo";
    } else if (key_dest == key_console || con_forcedup || cls.signon != SIGNONS) {
        return "console";
    } else {
        const char* kind = cl.intermission ? "intermission" : cl.stats[STAT_HEALTH] <= 0 ? "dead" : "play";
        snprintf(state, sizeof(state), "%s %s", kind, sv.active ? sv.name : "-");
    }
    return state;
}

void autorun_player(char* line, size_t size, float numbers[8]) {
    const float* origin = cl_entities[cl.viewentity].origin;
    numbers[0] = origin[0];
    numbers[1] = origin[1];
    numbers[2] = origin[2];
    numbers[3] = cl.stats[STAT_HEALTH];
    numbers[4] = cl.stats[STAT_ARMOR];
    numbers[5] = cl.stats[STAT_SHELLS];
    numbers[6] = cl.stats[STAT_ACTIVEWEAPON];
    snprintf(line, size, "%s at %.0f %.0f %.0f, pitch %.0f yaw %.0f, health %d, shells %d, weapon %d", sv.name, (double)origin[0], (double)origin[1],
             (double)origin[2], (double)cl.viewangles[PITCH], (double)cl.viewangles[YAW], cl.stats[STAT_HEALTH], cl.stats[STAT_SHELLS],
             cl.stats[STAT_ACTIVEWEAPON]);
}

const uint16_t* autorun_picture(int* width, int* height) {
    *width  = Q_WIDTH;
    *height = Q_HEIGHT;
    return q_vid_picture();
}

void autorun_command(const char* command) {
    Cbuf_AddText((char*)command);
    Cbuf_AddText("\n");
}

void autorun_leave(void) {
    q_tanmatsu_leave();
}
#endif
