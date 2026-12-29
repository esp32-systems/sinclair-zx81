// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, and starting things
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Escape     Turn it off and on
//      Ctrl-F12        Turbo
//
//      Typing waits until the machine has started, and each line waits for a tape to finish.
//

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "zx81.h"
#include "zx81_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"

#define CTRL            (0x11)                                                      // Either
#define TAPE_FRAMES     (50)
#define READY_FRAMES    (5)                                                         // BASIC has been waiting for a key for this many, so it has started
#define MOST_FRAMES     (400)                                                       // It is ready by now, whatever it is. (The Forths' waiting can't be seen.)
#define PAUSE_CODE      ('\x01')                                                    // In what is typed

static volatile bool resetWanted = false,turboWanted = false;
static char *toType = NULL;                                                         // What is left of it
static int frames = 0,shown = 0,typeAt = -1,wait = 0;
static bool isReady = false;                                                        // It has started, so it can be typed to
static int startLines = 0;                                                          // Still to be typed, of those that start a program
static bool isStarting = false;                                                     // One is being started, flat out

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown) { KEYChanged(code,false);return; }
    if (MENKey(code)) return;
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    else if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
    else KEYChanged(code,true);
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

// *******************************************************************************************
//
//                                         Starting it
//
// *******************************************************************************************

void INPTypeAt(int n) { typeAt = n; }

/**
 * @brief      Type this, after anything that is still to be typed, such as LOAD.
 */
void INPTypeWhenReady(const char *text) {
    const int already = (toType != NULL) ? strlen(toType) : 0;
    char *longer = realloc(toType,already + strlen(text) + 1);
    if (longer == NULL) return;
    toType = longer;
    char *to = toType + already;
    for (const char *p = text;*p != '\0';p++) {
        if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; }
        else if (p[0] == '\\' && p[1] != '\0' && strchr("bludrfg",p[1]) != NULL) { *to++ = (p[1] == 'b') ? 27 : (p[1] == 'f') ? 14 : (p[1] == 'g') ? 15 : (p[1] == 'l') ? 8 : (p[1] == 'r') ? 9 : (p[1] == 'u') ? 11 : 12;p++; }
        else if (p[0] == '\\' && p[1] == 'p') { *to++ = PAUSE_CODE;p++; }
        else *to++ = *p;
    }
    *to = '\0';
}

void INPRestart(void) {
    free(toType);toType = NULL;
    frames = shown = wait = 0;isReady = isStarting = false;startLines = 0;
    KEYStopTyping();
    ZXReset();
    KEYIgnoreDown();
}

/**
 * @brief      LOAD "", which is on J. A program that doesn't start by itself is told to GOTO 1, or the line in its name, which
 *             is on G. RUN would lose its variables, and some were saved with what they need in those. It is given more memory if
 *             it needs it, and never less. With fast tapes it all goes by flat out, until the program has it.
 */
void INPStartTape(void) {
    const int end = TAPMemory();
    if (end > 0xBF00 && ZXGetRAM() < RAM_48K) ZXSetRAM(RAM_48K);
    if (end > 0x7F00 && ZXGetRAM() < RAM_32K) ZXSetRAM(RAM_32K);
    if (end > 0x4380 && ZXGetRAM() < RAM_16K) ZXSetRAM(RAM_16K);
    while (!MODIsThere(ZXGetROM()) || !MODIsBASIC(ZXGetROM())) {                    // The Forths can't load it.
        const int next = (ZXGetROM() + 1) % ZX_ROMS;
        ZXSetROM(next);
        if (next == 0) break;
    }
    INPRestart();
    TAPRewind();
    char line[24];
    snprintf(line,sizeof(line),TAPFirstLine() ? "j\"\"\\ng%d\\n" : "j\"\"\\n",TAPFirstLine());
    INPTypeWhenReady(line);
    startLines = TAPFirstLine() ? 2 : 1;isStarting = true;
}

/**
 * @brief      Start something : a tape, or a .zip with one in it.
 */
bool INPStart(const char *name,const uint8_t *data,int size) {
    if (FILIsZip(name)) {
        char inside[FS_MAXFILENAMESIZE+1];
        int length = 0;
        uint8_t *out = FILFromZip(data,size,inside,&length);
        const bool ok = out != NULL && INPStart(inside,out,length);
        free(out);
        return ok;
    }
    if (!TAPInsertData(name,data,size)) return false;
    INPStartTape();
    return true;
}

/**
 * @brief      The same, for a file on the storage. Its whole name is kept, so that it can be saved, or put in again.
 */
bool INPStartFile(const char *name) {
    if (!TAPInsert(name)) return false;
    INPStartTape();
    return true;
}

/**
 * @brief      Type up to the next pause, or the end of a line : it may use a tape, which has to finish first.
 */
static void _Type(void) {
    char *end = toType;
    if (*end == PAUSE_CODE) { memmove(toType,toType + 1,strlen(toType));wait = 50;return; }
    while (*end != '\0' && *end != PAUSE_CODE && *end != '\n') end++;
    if (*end == '\n') { end++;wait = TAPE_FRAMES;if (startLines > 0) startLines--; } // (LOAD doesn't listen at once.)
    const char was = *end;
    *end = '\0';
    KEYType(toType);
    *end = was;
    memmove(toType,end,strlen(end) + 1);
    if (was == '\0') { free(toType);toType = NULL; }
}

bool INPIsTyping(void) { return toType != NULL || KEYIsTyping(); }

void INPFrame(void) {
    frames++;
    shown = KEYIsWanted() ? shown + 1 : 0;
    if (typeAt >= 0 ? frames >= typeAt : shown >= READY_FRAMES || frames >= MOST_FRAMES) isReady = true;
    if (!isReady) return;
    if (KEYIsTyping() || TAPIsMoving()) return;
    if (isStarting && startLines == 0 && (TAPHasBegun() || wait == 0)) isStarting = false;
    if (wait > 0) { wait--;return; }
    if (toType != NULL) _Type();
}

void INPUpdate(void) {
    ZXSetHurry(isStarting);
    if (turboWanted) { turboWanted = false;ZXSetTurbo(!ZXGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
