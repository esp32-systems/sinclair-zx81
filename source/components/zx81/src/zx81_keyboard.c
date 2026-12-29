// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_keyboard.c
//      Purpose :   The keyboard : a PC's, as the ZX81's 40 keys.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Either Shift, or Ctrl, is SHIFT. The keys that a ZX81 hasn't got press SHIFT and another : the arrows, Backspace (RUBOUT), Tab
//      (FUNCTION), ` (GRAPHICS) and Insert (EDIT). So does a PC's punctuation, to be what the PC's key shows with Shift or without.
//      Escape is SPACE, which is BREAK too. Shift and a digit are as they are on a ZX81, so brackets are [ and ].
//

#include <string.h>
#include "common_module.h"
#include "usb_keycodes.h"
#include "zx81_module.h"

#define KEY(row,bit)    ((row) * 5 + (bit) + 1)                                     // 0 is none
#define SHIFT           KEY(0,0)

typedef struct {
    uint8_t usb,key;
    bool with;                                                                      // SHIFT too
    uint8_t shifted;                                                                // With SHIFT, when a PC's Shift is held : another
} KEYMAP;

//
//      Rows are SHIFT-V, A-G, Q-T, 1-5, 0-6, P-Y, NEWLINE-H, SPACE-B, from the outside in.
//
static const KEYMAP keymap[] = {
    { 0x04,KEY(1,0) },{ 0x05,KEY(7,4) },{ 0x06,KEY(0,3) },{ 0x07,KEY(1,2) },{ 0x08,KEY(2,2) },{ 0x09,KEY(1,3) },    // A-F
    { 0x0A,KEY(1,4) },{ 0x0B,KEY(6,4) },{ 0x0C,KEY(5,2) },{ 0x0D,KEY(6,3) },{ 0x0E,KEY(6,2) },{ 0x0F,KEY(6,1) },    // G-L
    { 0x10,KEY(7,2) },{ 0x11,KEY(7,3) },{ 0x12,KEY(5,1) },{ 0x13,KEY(5,0) },{ 0x14,KEY(2,0) },{ 0x15,KEY(2,3) },    // M-R
    { 0x16,KEY(1,1) },{ 0x17,KEY(2,4) },{ 0x18,KEY(5,3) },{ 0x19,KEY(0,4) },{ 0x1A,KEY(2,1) },{ 0x1B,KEY(0,2) },    // S-X
    { 0x1C,KEY(5,4) },{ 0x1D,KEY(0,1) },                                                                            // Y Z
    { 0x1E,KEY(3,0) },{ 0x1F,KEY(3,1) },{ 0x20,KEY(3,2) },{ 0x21,KEY(3,3) },{ 0x22,KEY(3,4) },                      // 1-5
    { 0x23,KEY(4,4) },{ 0x24,KEY(4,3) },{ 0x25,KEY(4,2) },{ 0x26,KEY(4,1) },{ 0x27,KEY(4,0) },                      // 6-0
    { 0x28,KEY(6,0) },{ 0x58,KEY(6,0) },{ 0x2C,KEY(7,0) },{ 0x29,KEY(7,0) },                                        // NEWLINE, SPACE
    { 0xE1,SHIFT },{ 0xE5,SHIFT },{ 0xE0,SHIFT },{ 0xE4,SHIFT },                                                    // Shift, Ctrl
    { 0x4F,KEY(4,2),true },{ 0x50,KEY(3,4),true },{ 0x51,KEY(4,4),true },{ 0x52,KEY(4,3),true },                    // Right, left, down, up
    { 0x2A,KEY(4,0),true },{ 0x4C,KEY(4,0),true },{ 0x49,KEY(3,0),true },                                           // RUBOUT, EDIT
    { 0x2B,KEY(6,0),true },{ 0x35,KEY(4,1),true },                                                                  // FUNCTION, GRAPHICS
    { 0x37,KEY(7,1),false,KEY(7,2) },{ 0x36,KEY(7,1),true,KEY(7,3) },                                               // . , > <
    { 0x34,KEY(5,0),true,KEY(5,0) },{ 0x33,KEY(0,2),true,KEY(0,1) },                                                // ' ; " :
    { 0x2D,KEY(6,3),true,KEY(6,3) },{ 0x2E,KEY(6,1),true,KEY(6,2) },{ 0x38,KEY(0,4),true,KEY(0,3) },                // - = / - + ?
    { 0x2F,KEY(5,2),true,KEY(5,2) },{ 0x30,KEY(5,1),true,KEY(5,1) },{ 0x31,KEY(7,4),true,KEY(7,4) },                // [ ] backslash : ( ) *
    { 0x54,KEY(0,4),true },{ 0x55,KEY(7,4),true },{ 0x56,KEY(6,3),true },{ 0x57,KEY(6,2),true }                     // / * - + on the pad
};
#define KEYS            ((int)(sizeof(keymap) / sizeof(keymap[0])))

static bool down[256];                                                              // By USB code
static bool ignored[256];                                                           // Held since before a restart
static bool typed[256];
static bool changed = true;                                                         // Since these were worked out :
static uint8_t held[8];                                                             // The rows, 1 for down

void KEYAgain(void) { __atomic_store_n(&changed,true,__ATOMIC_RELEASE); }
void KEYChanged(uint8_t usbCode,bool isDown) { down[usbCode] = isDown;if (!isDown) ignored[usbCode] = false;KEYAgain(); }
bool KEYIsDown(uint8_t usbCode) { return (down[usbCode] && !ignored[usbCode]) || typed[usbCode]; }
void KEYIgnoreDown(void) { memcpy(ignored,down,sizeof(ignored));KEYAgain(); }

static void _Press(int key) { if (key != 0) held[(key - 1) / 5] |= 1 << ((key - 1) % 5); }
static void _PressByJoystick(int row,int bit) { _Press(KEY(row,bit)); }

/**
 * @brief      Work out what is held down.
 */
static void _FindHeld(void) {
    const bool shift = KEYIsDown(KEY_LEFTSHIFT) || KEYIsDown(KEY_RIGHTSHIFT);
    __atomic_store_n(&changed,false,__ATOMIC_RELEASE);                              // (First, so one going down now isn't missed)
    memset(held,0,sizeof(held));
    for (int i = 0;i < KEYS;i++) {
        const KEYMAP *k = &keymap[i];
        if (!KEYIsDown(k->usb)) continue;
        _Press((shift && k->shifted != 0) ? k->shifted : k->key);
        if (k->with) _Press(SHIFT);
    }
    JOYKeys(_PressByJoystick);
}

uint8_t KEEPINRAM(KEYRead)(uint8_t rows) {
    uint8_t keys = 0;
    if (__atomic_load_n(&changed,__ATOMIC_ACQUIRE)) _FindHeld();
    for (int i = 0;i < 8;i++) if ((rows & (1 << i)) == 0) keys |= held[i];
    return ~keys & 0x1F;
}

// *******************************************************************************************
//
//                                       Typing by itself
//
// *******************************************************************************************

#define TYPE_SIZE       (1024)                                                      // The most that can be waiting
#define TYPE_DOWN       (4)                                                         // Frames a key is held for,
#define TYPE_FRAMES     (8)                                                         // of these for each,
#define WAIT_LOOP       (0x04CA)                                                    // All three editions of the ROM wait for a key here
#define WAIT_END        (0x04D3)
#define PUSHED          (8)                                                         // What the NMI's routine has pushed
#define TYPE_HELD       (20)                                                        // For a program, which may look at them only a few times a second
#define TYPE_MOST       (25)                                                        // It waits this long for BASIC to want a key. A program's own way of reading them can't be seen

static char typing[TYPE_SIZE];
static int typeStart = 0,typeLength = 0,typeFrame = 0,typeWait = 0,typeDown = 0;

/**
 * @brief      Hold down, or let go of, the keys for a character. The arrows are 8 left, 9 right, 11 up and 12 down. 14 is FUNCTION,
 *             15 GRAPHICS and 27 SPACE. Everything else is what the key shows.
 */
static void _TypeKey(char c,bool isDown) {
    static const char symbols[] = "$():\"-+=;?/*<>,&",keys[] = "uiozpjklxcvbnm. ";
    static const uint8_t others[] = { KEY_LEFT,KEY_RIGHT,0,KEY_UP,KEY_DOWN,0,KEY_TAB,KEY_GRAVE };
    const char *symbol = strchr(symbols,c);
    if (c == '\0') return;
    if (symbol != NULL) { typed[KEY_LEFTCTRL] = isDown;c = keys[symbol - symbols]; }  // (Ctrl, as Shift changes punctuation)
    if (c >= 'A' && c <= 'Z') c += 32;
    if (c >= 'a' && c <= 'z') typed[KEY_A + c - 'a'] = isDown;
    if (c >= '1' && c <= '9') typed[KEY_1 + c - '1'] = isDown;
    if (c >= 8 && c <= 15 && c != '\n' && c != 13) typed[others[c - 8]] = isDown;
    if (c == '0') typed[KEY_0] = isDown;
    if (c == '.') typed[KEY_DOT] = isDown;
    if (c == '\n') typed[KEY_ENTER] = isDown;
    if (c == ' ' || c == 27) typed[KEY_SPACE] = isDown;
    KEYAgain();
}

/**
 * @brief      BASIC wants a key. It doesn't see one that comes while it is still busy with the last, which on a long line can take
 *             many frames. It waits in a loop, that is interrupted for the picture in SLOW, and in FAST calls it. A frame ends in
 *             there, so where it will go back to is on the stack.
 */
static bool _IsWaiting(void) {
    for (int at = 0;at <= PUSHED;at += PUSHED) {
        const uint16_t pc = ZXPeek(z80.sp.w + at) | (ZXPeek(z80.sp.w + at + 1) << 8);
        if (pc >= WAIT_LOOP && pc < WAIT_END) return true;
    }
    return false;
}

/**
 * @brief      Type some text, after any that is waiting. What there is no room for is lost.
 */
void KEYType(const char *text) {
    if (typeStart == typeLength) { typeStart = typeLength = 0; }
    while (*text != '\0' && typeLength < TYPE_SIZE) typing[typeLength++] = *text++;
}

bool KEYIsTyping(void) { return typeStart != typeLength; }
bool KEYIsWanted(void) { return _IsWaiting(); }

/**
 * @brief      Forget what is still to be typed, and let go of the key that is down.
 */
void KEYStopTyping(void) {
    if (typeStart != typeLength && typeFrame > 0) _TypeKey(typing[typeStart],false);
    typeStart = typeLength = typeFrame = typeWait = 0;
}

void KEYUpdate(void) {
    if (typeStart == typeLength) return;
    if (typeFrame == 0) {
        const bool isWanted = _IsWaiting();
        if (!isWanted && typeWait++ < TYPE_MOST) return;
        typeDown = isWanted ? TYPE_DOWN : TYPE_HELD;typeWait = 0;
        _TypeKey(typing[typeStart],true);
    }
    if (typeFrame == typeDown) _TypeKey(typing[typeStart],false);
    if (++typeFrame < typeDown + TYPE_FRAMES - TYPE_DOWN) return;
    typeFrame = 0;typeStart++;
}
