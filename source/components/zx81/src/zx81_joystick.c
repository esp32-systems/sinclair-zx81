// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_joystick.c
//      Purpose :   Joysticks, which press keys.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A ZX81 has no joystick port. What were sold for it pressed keys, as these do : the cursor keys, or any five. The first two USB
//      pads are the two joysticks. Without a pad, the first is also the PC keyboard's numeric pad : 8 4 6 2, with 0 and . to fire. A
//      pad's Menu button is NEWLINE, and View is SPACE.
//

#include <string.h>
#include <ctype.h>
#include "common_module.h"
#include "hid_module.h"
#include "zx81_module.h"

#define STICK_PUSHED    (64)                                                        // Of 127

enum { RIGHT = 1,LEFT = 2,DOWN = 4,UP = 8,FIRE = 16,START = 32,VIEW = 64 };

static const struct { uint16_t button;uint8_t is; } buttons[] = {
    { HIDPAD_A,FIRE },{ HIDPAD_B,FIRE },{ HIDPAD_X,FIRE },{ HIDPAD_Y,FIRE },{ HIDPAD_MENU,START },{ HIDPAD_VIEW,VIEW },
    { HIDPAD_UP,UP },{ HIDPAD_DOWN,DOWN },{ HIDPAD_LEFT,LEFT },{ HIDPAD_RIGHT,RIGHT }
};
static const struct { uint8_t usb,is; } numberPad[] = {
    { 0x5C,LEFT },{ 0x5E,RIGHT },{ 0x60,UP },{ 0x5A,DOWN },{ 0x62,FIRE },{ 0x63,FIRE },
    { 0x5F,LEFT | UP },{ 0x61,RIGHT | UP },{ 0x59,LEFT | DOWN },{ 0x5B,RIGHT | DOWN }
};
static const char rows[] = "\x01ZXCVASDFGQWERT1234509876POIUY\nLKJH .MNB";            // The keyboard, five to a row. The first is SHIFT
static const char *names[JOY_TYPES] = { "None","5 6 7 8 0","Q A O P SPACE","Its own keys" };
static const char *keys[JOY_TYPES] = { "","58760","OPQA ","" };                     // Left, right, up, down, fire
static char own[6] = "ZM   ";

static int types[ZX_PLAYERS] = { JOY_CURSOR,JOY_NONE };
static uint8_t state[ZX_PLAYERS];
static uint8_t asIf = 0;                                                            // control.py's

const char *JOYName(int type) { return names[type]; }
int JOYGetType(int player) { return types[player]; }
const char *JOYGetOwn(void) {
    static char name[6];
    for (int i = 0;i < 5;i++) name[i] = (own[i] == ' ') ? '_' : (own[i] == '\n') ? '^' : own[i];
    return name;
}
void JOYSetOwn(const char *to) {
    if (strlen(to) != 5) return;
    for (int i = 0;i < 5;i++) own[i] = (to[i] == '_') ? ' ' : (to[i] == '^') ? '\n' : toupper(to[i]);
    KEYAgain();
}
void JOYSetType(int player,int type) { types[player] = (type < 0 || type >= JOY_TYPES) ? JOY_NONE : type;KEYAgain(); }

static uint8_t _ReadPad(int n) {
    uint8_t now = 0;
    const HIDGAMEPAD *pad = HIDReadGamepad(n);
    if (pad != NULL && pad->connected) {                                            // (Not the letters standing in for one)
        for (unsigned i = 0;i < sizeof(buttons) / sizeof(buttons[0]);i++) if (pad->buttons & buttons[i].button) now |= buttons[i].is;
        now |= (pad->lx < -STICK_PUSHED) ? LEFT : (pad->lx > STICK_PUSHED) ? RIGHT : 0;
        now |= (pad->ly < -STICK_PUSHED) ? UP : (pad->ly > STICK_PUSHED) ? DOWN : 0;
    } else if (n == 0) {
        for (unsigned i = 0;i < sizeof(numberPad) / sizeof(numberPad[0]);i++) if (KEYIsDown(numberPad[i].usb)) now |= numberPad[i].is;
    }
    return now;
}

void JOYUpdate(void) {
    for (int n = 0;n < ZX_PLAYERS;n++) {
        const uint8_t now = _ReadPad(n) | (n == 0 ? asIf : 0);
        if (now != state[n]) { state[n] = now;KEYAgain(); }
    }
}

void JOYSet(int bits) {
    asIf = ((bits & 1) ? UP : 0) | ((bits & 2) ? DOWN : 0) | ((bits & 4) ? LEFT : 0) | ((bits & 8) ? RIGHT : 0) | ((bits & 16) ? FIRE : 0);
}

void JOYKeys(void (*press)(int row,int bit)) {
    static const uint8_t bits[5] = { LEFT,RIGHT,UP,DOWN,FIRE };
    for (int n = 0;n < ZX_PLAYERS;n++) {
        const char *k = (types[n] == JOY_OWN) ? own : keys[types[n]];
        for (int b = 0;b < 5 && k[0] != '\0';b++) {
            const char *is = strchr(rows,k[b]);
            if ((state[n] & bits[b]) && is != NULL) press((is - rows) / 5,(is - rows) % 5);
        }
        if (state[n] & START) press(6,0);
        if (state[n] & VIEW) press(7,0);
    }
}
