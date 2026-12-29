// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_module.h
//      Purpose :   The ZX81 : the state of it, and what each part does for the others.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "z80_module.h"
#include "roms_module.h"

//
//      Time is counted in the Z80's T-states, from where this frame began. A frame ends where the television starts another, so
//      they aren't all as long as each other.
//
#define ZX_CLOCK        (3250000)                                                   // Hz, whatever the television
#define ZX_LINE         (207)                                                       // T-states between the ULA's sync pulses
#define ZX_MAX_SPEED    (16)
#define ZX_BLOCK        (0x2000)                                                    // Memory is in 8K blocks

typedef enum { RAM_1K,RAM_2K,RAM_16K,RAM_32K,RAM_48K,ZX_RAMS } ZXRAM;
typedef enum { CHARS_ROM,CHARS_WRX,CHARS_64,CHARS_128,CHARS_QS,ZX_CHARS } ZXCHARS; // What is at 2000, and where characters can be : see zx81_machine.c

typedef struct {
    uint8_t *ram;                                                                   // 64K, as it is addressed. 0-2000 isn't used
    const uint8_t *rom;                                                             // 8K
    int64_t before;                                                                 // T-states before this frame
    uint32_t frames;                                                                // Since it was turned on
    int zero;                                                                       // When the ULA's counter was last 0
    int counter;                                                                    // Which line of a character the ULA is on
    bool isHSync,isVSync;                                                           // The two kinds of sync
    bool isNMI;                                                                     // There is an NMI at each line's sync
} ZXSTATE;

extern ZXSTATE zx;

typedef struct {
    uint64_t busy;                                                                  // Microseconds
    uint32_t frames,drawn;
    int longest,over,elsewhere;                                                     // The longest frame, how many took longer than they should, and the longest between looking for one
    int late,notReady;                                                              // Frames not drawn as it was late, or as the last was still being drawn
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} ZXSTATISTICS;

//      zx81_roms.c
#define ZX_ROMS         (5)
extern ROMFILE zxROMs[];
bool MODLoad(void (*idle)(void));                                                   // At least one is needed
const char *MODName(int rom);
const char *MODOption(int rom);                                                     // For -rom
bool MODIsThere(int rom);
bool MODIsBASIC(int rom);                                                           // It is Sinclair's, and not a Forth
//      zx81_machine.c
bool ZXInitialise(void);                                                            // false if there isn't enough memory
void ZXSetROM(int rom);                                                             // These are from the next reset
int ZXGetROM(void);
void ZXSetRAM(int size);
int ZXGetRAM(void);
const char *ZXRAMName(int size);
void ZXSetChars(int how);
int ZXGetChars(void);
const char *ZXCharsName(int how);
void ZXSet60Hz(bool on);                                                            // The link that says which television it is for
bool ZXIs60Hz(void);
void ZXReset(void);                                                                 // Turn it off, and on
void ZXPressReset(void);                                                            // Memory is kept
void ZXSetTurbo(bool on);                                                           // A program has all the time there is
bool ZXGetTurbo(void);
void ZXAdjustTurbo(int taken,int most);                                             // After a frame, microseconds
void ZXRunFrame(bool draw);
int ZXTime(void);                                                                   // T-states in this frame, so far
int64_t ZXNow(void);                                                                // and since the start
int ZXFrameTime(void);                                                              // Microseconds, as near as they usually are
void ZXReturn(void);                                                                // As if a RET had been run, with sync off
uint8_t ZXPeek(uint16_t address);                                                   // As the Z80 sees it
void ZXPoke(uint16_t address,uint8_t data);
//      zx81_run.c
bool ZXUpdate(void);                                                                // Run a frame, if it is time for one
void ZXSetSpeed(int times);                                                         // 0 is flat out
int ZXGetSpeed(void);
void ZXSetHurry(bool on);                                                           // A program is being started : flat out, if tapes are fast
bool ZXIsFlatOut(void);                                                             // It is, or it is loading fast
void ZXSetFastLoad(bool on);                                                        // Tapes are as fast as they can be
bool ZXGetFastLoad(void);
void ZXPause(bool on);
bool ZXIsPaused(void);
void ZXRunFrames(uint32_t frames);                                                  // Then pause
uint32_t ZXFramesLeft(void);
void ZXDrawNextFrame(void);
ZXSTATISTICS *ZXGetStatistics(void);
//      zx81_video.c
#define VID_COLUMNS     (32)
#define VID_ROWS        (24)
#define VID_CELLS       (44)                                                        // Across the display, 8 pixels each
#define VID_LINES       (240)                                                       // and down it
bool VIDInitialise(void);
bool VIDReady(void);                                                                // The last frame has nearly all been drawn
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of the next
void VIDStartFrame(bool draw);
void VIDDots(uint8_t dots,int time);                                                // The ULA sends eight, from this time
bool VIDSync(bool on,int time);                                                     // It starts or stops sending sync. true if that ends the frame
bool VIDIsOver(int time);                                                           // There has been no sync for so long that the frame ends without
void VIDEndFrame(int length);                                                       // The next starts so many T-states after this one did
int VIDLine(void);                                                                  // Which it is on, from the top
void VIDSetInverse(bool on);                                                        // White on black
bool VIDGetInverse(void);
void VIDText(int row,char *text);                                                   // What a row says : 33 bytes
char VIDCharacter(uint8_t code);                                                    // One of the ZX81's, as well as ASCII can
//      zx81_sound.c
enum { STEREO_NONE,STEREO_ABC,STEREO_ACB,STEREOS };
bool AUDInitialise(int sampleRate);
void AUDTelevision(bool on,int time);                                               // The sync that a program makes, as the television's speaker has it
void AUDSetTelevision(bool on);                                                     // It is heard
bool AUDGetTelevision(void);
void AUDSetAY(bool on);                                                             // There is one
bool AUDGetAY(void);
void AUDTape(bool level,int time);                                                  // It can be heard loading
void AUDSelect(uint8_t data);                                                       // The AY's register,
void AUDWrite(uint8_t data,int time);                                               // which is written
uint8_t AUDRead(void);                                                              // or read
uint8_t AUDRegister(int n);
void AUDReset(void);
void AUDEndFrame(int length);
void AUDFill(int16_t *stereo,int frames);
int AUDGetRanOut(void);                                                             // How often there weren't enough samples
int AUDGetStereo(void);
void AUDSetStereo(int how);
//      zx81_tape.c
bool TAPIsTape(const char *name);                                                   // By its type
bool TAPInsert(const char *name);                                                   // On the storage, or "" for none
bool TAPInsertData(const char *name,const uint8_t *data,int size);
const char *TAPWhere(void);
void TAPRewind(void);
int TAPPercent(void);                                                               // How far through it is
int TAPPrograms(void);                                                              // How many were found on it
int TAPMemory(void);                                                                // The address after what its first program needs
int TAPFirstLine(void);                                                             // Where its first starts, or 0 if it does so by itself
bool TAPHasBegun(void);                                                             // Something has used it since it was put in, or rewound
bool TAPIsMoving(void);                                                             // Something is reading it, or writing
bool TAPRead(int time);                                                             // The level. (An IN from port FE)
void TAPWrite(uint8_t data,int time);                                               // An OUT to port FF, which may be SAVE's
void TAPQuick(void);                                                                // The Z80 has stopped, perhaps as a byte was loaded or saved at once
void TAPFrame(int length);                                                          // One has ended
void TAPSave(void);                                                                 // What was recorded
//      zx81_keyboard.c
void KEYChanged(uint8_t usbCode,bool isDown);                                       // (From the keyboard's task)
uint8_t KEYRead(uint8_t rows);                                                      // Port FE's low five bits. A row that is wanted is a 0
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
void KEYStopTyping(void);                                                           // Forget the rest
bool KEYIsWanted(void);                                                             // BASIC is waiting for a key
void KEYIgnoreDown(void);                                                           // Until they are let go
bool KEYIsDown(uint8_t usbCode);
void KEYAgain(void);                                                                // A joystick has moved
//      zx81_joystick.c
enum { JOY_NONE,JOY_CURSOR,JOY_QAOP,JOY_OWN,JOY_TYPES };
#define ZX_PLAYERS      (2)
void JOYUpdate(void);                                                               // Once a frame
void JOYKeys(void (*press)(int row,int bit));                                       // Those that they are pressing
void JOYSet(int bits);                                                              // As if the first had moved : 1 up, 2 down, 4 left, 8 right, 16 fire
int JOYGetType(int player);
void JOYSetType(int player,int type);
const char *JOYName(int type);
void JOYSetOwn(const char *keys);                                                   // Five characters : left, right, up, down and fire. _ is SPACE, and ^ NEWLINE
const char *JOYGetOwn(void);
//      zx81_file.c
bool FILIsZip(const char *name);
uint8_t *FILFromZip(const uint8_t *data,int size,char *name,int *length);           // The first that can be used in it, malloced. name gets its own
uint8_t *FILRead(const char *name,int most,char *type,int *size);                   // Malloced, or NULL. type gets its name, or that of what was in the .zip
void *FILAllocate(int size);                                                        // PSRAM, on the board
//      zx81_printer.c
uint8_t PRNRead(void);                                                              // Port FB
void PRNWrite(uint8_t data);
void PRNUpdate(void);                                                               // Each frame : saves it, when it is quiet
void PRNSave(void);
void PRNSet(bool on);                                                               // It is plugged in
bool PRNGet(void);
