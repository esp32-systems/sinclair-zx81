// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_machine.c
//      Purpose :   The machine : its memory, its ports, the ULA's timing, and a frame of it.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The Z80 is built in here, with its memory and ports.
//
//      A ZX81 has no video memory, and nothing that reads a picture. The Z80 runs the display file, above 32K. When it fetches an
//      opcode from there with bit 6 clear, the ULA keeps the byte, and gives the Z80 a NOP instead. The Z80 then puts I and R on the
//      address lines to refresh memory. In that half of the NOP the ULA has the ROM give it eight dots : I's top seven bits say where
//      the characters are, and the byte and the ULA's own count of lines say which. If I is an address in the RAM, then it is the RAM
//      that answers, with the byte at I and R : that is WRX high resolution. A byte with bit 6 set runs as it is, with no dots. HALT
//      is one, and is the end of a line.
//
//      INT is wired to A6. So while interrupts are on, there is one as soon as R counts to where its bit 6 is clear, and the ROM uses
//      that to make every line the same length. The ULA counts 207 T-states over and over. It sends sync from 16 to 32, and starts
//      again from 0 when an interrupt is acknowledged. In SLOW mode its sync is an NMI too, which counts the lines with no picture,
//      while the program runs. NMI is wired to WAIT too, unless the Z80 has halted, so whatever it does next with memory or a port takes
//      until the sync has ended. An NMI that comes in a HALT is then always taken at the same place in a line.
//
//      The sync that starts a frame is made by the program. IN from an even port starts it, if there are no NMIs. OUT to any port ends
//      it. The ULA's count of lines is held at 0 meanwhile, and its 207 is held too, and goes on from 31. Programs that make high
//      resolution by sending this sync in every line need it to be past the ULA's own, or there are two, and the count is one out. The
//      31 is MAME's, and where in a line their pictures come depends on it. SAVE is the same signal, and is why the picture has stripes.
//
//      What sees all this is a television : zx81_video.c. A frame is over when it goes back to the top.
//
//      Memory is 8K blocks. With less than 16K, the RAM is there again and again. In 16K, C000 is 4000 again, where the ROM runs the
//      display file. With 32K or 48K there is RAM at 8000, and programs can run in it : on a real one that needs a small change, which
//      most big memories came with. With 48K, C000 is RAM, but opcodes there are still from 4000.
//
//      What can be at 2000 : CHARS_NONE is 8K of RAM. The ULA only puts a character's address on the ROM's own lines, so this RAM gets I
//      and R, and is for WRX too. CHARS_64 is a board that has its own circuits, so that I can be set to characters in that RAM. CHARS_128
//      is the same, and if bit 0 of I is set, inverse characters have their own 64. (The ULA still inverts them.) CHARS_QS is 1K at 8400,
//      for all 128, used once it is written to.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "zx81_module.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define SYNC_FROM       (16)                                                        // In the ULA's 207,
#define SYNC_TO         (32)
#define AFTER_VSYNC     (31)                                                        // Where in the 207 it goes on from, after a frame's sync
#define ACKNOWLEDGED    (1)                                                         // How far into an interrupt it goes back to 0
#define TURBO_MOST      (64)
#define TURBO_AFTER     (3)                                                         // NMIs
#define BLANK_TIME      (330 * ZX_LINE)                                             // Without a frame's sync, nothing is being shown.
#define QS_BOARD        (0x8400)
#define QS_SIZE         (0x400)

ZXSTATE zx;
static uint8_t *zxRead[8],*zxWrite[8];                                              // The eight blocks
static uint16_t zxMask[8];                                                          // and how much is in each
static uint8_t *nowhere;                                                            // Writes to ROM are lost here
static uint8_t *board;                                                              // The QS board's 1K
static bool isBoardUsed = false;
static int nextROM = 0,nextRAM = RAM_16K,nextChars = CHARS_ROM;
static int chars = CHARS_ROM;                                                       // As it is now
static bool canRunHigh = false;                                                     // Programs can run at 8000
static bool is60Hz = false;
static int at = 0;                                                                  // Where the Z80 started, in this frame
static int nextStart = 0,nextEnd = 0;                                               // When the ULA's own sync next starts, and when this one ends
static int lastSync = 0;                                                            // When a program last made a frame's
static bool isOver = false;                                                         // The television has gone back to the top
static int holdFrom = 0,holdTo = 0;                                                 // The Z80 waits between these, in T-states of this run
static int syncAt = 0,sinceSync = 0;                                                // The ULA's last sync, and the Z80's T-states since
static int nmis = 0;                                                                // Since they were turned on
static bool turbo = false;
static int turboRate = 1,rate = 1,rest = 0;                                         // The Z80's T-states in each, now, and those over

int KEEPINRAM(ZXTime)(void) { return at + ((rate == 1) ? z80.elapsed : z80.elapsed / rate); }
int64_t ZXNow(void) { return zx.before + ZXTime(); }
int ZXFrameTime(void) { return (int)((int64_t)(is60Hz ? 262 : 310) * ZX_LINE * 1000000 / ZX_CLOCK); }

// *******************************************************************************************
//
//                                          Memory
//
// *******************************************************************************************

static void _SetBlock(int block,const uint8_t *from,uint16_t mask,bool isRAM) {
    zxRead[block] = (uint8_t *)from;zxWrite[block] = isRAM ? (uint8_t *)from : nowhere;
    zxMask[block] = mask;
}

static void _Map(void) {
    static const uint16_t masks[ZX_RAMS] = { 0x3FF,0x7FF,0x1FFF,0x1FFF,0x1FFF };
    const uint16_t mask = masks[nextRAM];
    const bool isSmall = nextRAM < RAM_16K;
    for (int i = 0;i < 8;i++) {
        const int b = i & 3;
        if (b >= 2) _SetBlock(i,zx.ram + (isSmall ? 2 : b) * ZX_BLOCK,mask,true); else _SetBlock(i,zx.rom,0x1FFF,false);
    }
    chars = nextChars;isBoardUsed = false;
    if (chars == CHARS_NONE || chars == CHARS_64 || chars == CHARS_128) _SetBlock(1,zx.ram + ZX_BLOCK,0x1FFF,true);
    canRunHigh = nextRAM >= RAM_32K;
    for (int i = 4;i < 8;i++) if (nextRAM >= (i < 6 ? RAM_32K : RAM_48K)) _SetBlock(i,zx.ram + i * ZX_BLOCK,0x1FFF,true);
}

static inline uint8_t _Read(uint16_t a) { return zxRead[a / ZX_BLOCK][a & zxMask[a / ZX_BLOCK]]; }
uint8_t ZXPeek(uint16_t address) { return _Read(address); }

static inline void _Write(uint16_t a,uint8_t d) {
    zxWrite[a / ZX_BLOCK][a & zxMask[a / ZX_BLOCK]] = d;
    if (chars == CHARS_QS && a >= QS_BOARD && a < QS_BOARD + QS_SIZE) { board[a - QS_BOARD] = d;isBoardUsed = true; }
}
void ZXPoke(uint16_t address,uint8_t data) { _Write(address,data); }

/**
 * @brief      The Z80 fetches an opcode from above 32K.
 *
 * @param[in]  a     Where from
 * @param[in]  r     R, as it is put on the address lines in the second half
 * @param[in]  time  When that has ended, and the dots start to go out
 *
 * @return     What the Z80 gets.
 */
static uint8_t KEEPINRAM(_RunDisplay)(uint16_t a,uint8_t r,int time) {
    if (canRunHigh && a < 0xC000) return _Read(a);
    const uint8_t c = _Read(a & 0x7FFF);
    if (c & 0x40) return c;
    uint8_t dots;
    if ((z80.i & 0x40) || (chars == CHARS_NONE && (z80.i & 0x20))) dots = _Read((z80.i << 8) | r);                               // WRX
    else {
        const bool isBoard = chars == CHARS_QS && isBoardUsed;
        int n = c & 0x3F;
        if (isBoard || (chars == CHARS_128 && (z80.i & 1))) n |= (c & 0x80) >> 1;
        dots = isBoard ? board[n * 8 + zx.counter] : _Read(((z80.i & 0xFE) << 8) + n * 8 + zx.counter);
    }
    VIDDots((c & 0x80) ? ~dots : dots,time);
    return 0;                                                                       // NOP
}

// *******************************************************************************************
//
//                                          Sync
//
// *******************************************************************************************

/**
 * @brief      Either kind has started or stopped. What the television has is both.
 */
static void KEEPINRAM(_SetSync)(bool isHSync,bool isVSync,int time) {
    const bool was = zx.isHSync || zx.isVSync,is = isHSync || isVSync;
    zx.isHSync = isHSync;zx.isVSync = isVSync;
    if (is != was && VIDSync(is,time)) isOver = true;
}

/**
 * @brief      The ULA's 207 is 0 at this time.
 */
static inline void _Zero(int time) { zx.zero = time;nextStart = time + SYNC_FROM; }

/**
 * @brief      The next thing that the ULA does : when, or a line's time from now if it is doing nothing.
 */
static int KEEPINRAM(_NextEvent)(void) {
    if (zx.isVSync) return at + ZX_LINE;
    return zx.isHSync ? nextEnd : nextStart;
}

/**
 * @brief      The ULA's sync starts, or stops.
 */
static void KEEPINRAM(_Event)(int time) {
    if (zx.isVSync) return;
    if (zx.isHSync) { _SetSync(false,false,time);return; }
    zx.zero = time - SYNC_FROM;nextEnd = time + SYNC_TO - SYNC_FROM;nextStart = time + ZX_LINE;
    _SetSync(true,false,time);
    zx.counter = (zx.counter + 1) & 7;
    if (!zx.isNMI) return;
    z80.nmi = true;nmis++;
}

/**
 * @brief      An interrupt is being acknowledged, and the ULA's count starts again.
 */
static uint8_t KEEPINRAM(_Acknowledge)(void) {
    const int time = ZXTime();
    if (zx.isVSync) return 0xFF;
    if (zx.isHSync) _SetSync(false,false,time);
    _Zero(time + ACKNOWLEDGED);
    z80.stop = true;                                                                // When the next sync is has changed.
    return 0xFF;
}

/**
 * @brief      A program starts a frame's sync. (It does whenever it reads the keyboard, or the tape.)
 */
static void KEEPINRAM(_StartVSync)(int time) {
    if (zx.isVSync || zx.isNMI) return;
    if (time >= _NextEvent()) _Event(_NextEvent());                                 // (It came during this instruction.)
    _SetSync(false,true,time);
    zx.counter = 0;lastSync = time;
    AUDTelevision(true,time);
    z80.stop = true;
}

static void KEEPINRAM(_StopVSync)(int time) {
    if (!zx.isVSync) return;
    _SetSync(false,false,time);
    zx.zero = time - AFTER_VSYNC;nextStart = zx.zero + ZX_LINE + SYNC_FROM;
    AUDTelevision(false,time);
    z80.stop = true;
}

/**
 * @brief      Return from a routine that something else has done the work of.
 */
void ZXReturn(void) {
    z80.pc = _Read(z80.sp.w) | (_Read(z80.sp.w + 1) << 8);
    z80.sp.w += 2;
    _StopVSync(at);
}

// *******************************************************************************************
//
//                                         The ports
//
// *******************************************************************************************

static uint8_t KEEPINRAM(_In)(uint16_t port) {
    const int time = ZXTime();
    if ((port & 1) == 0) {
        const bool level = TAPRead(time);
        _StartVSync(time);
        return (level ? 0x80 : 0) | (is60Hz ? 0 : 0x40) | 0x20 | KEYRead(port >> 8);
    }
    if ((port & 4) == 0 && PRNGet()) return PRNRead();
    if ((port & 0x8F) == 0x8F && AUDGetAY()) return AUDRead();
    return 0xFF;
}

/**
 * @brief      Any OUT ends the frame's sync, wherever it is to. A0 turns the NMIs on, and A1 off.
 */
static void KEEPINRAM(_Out)(uint16_t port,uint8_t data) {
    const int time = ZXTime();
    const bool wasNMI = zx.isNMI;
    _StopVSync(time);
    if ((port & 2) == 0) zx.isNMI = false;
    if ((port & 1) == 0) zx.isNMI = true;
    if (!wasNMI) nmis = 0;
    if (zx.isNMI != wasNMI) {
        z80.stop = true;
        if (zx.isNMI && zx.isHSync) z80.nmi = true;
    }
    if ((port & 0xFF) == 0xFF) TAPWrite(data,time);
    if ((port & 4) == 0 && PRNGet()) PRNWrite(data);
    if ((port & 0x0F) == 0x0F && (port & 0xFF) != 0xFF && AUDGetAY()) { if (port & 0x80) AUDSelect(data); else AUDWrite(data,time); }
}

// *******************************************************************************************
//
//                                         The Z80
//
// *******************************************************************************************

//
//      Each part of an instruction has its own T-states, so that a port is used at the right one, and each part waits.
//

/**
 * @brief      NMI is low, or may be. The wait, for something that begins at a time in this run, and looks at WAIT so long afterwards.
 */
static inline int _Hold(int time,int looks) {
    const int wait = holdTo - time - looks - 1;
    return (time + looks < holdFrom || wait < 0) ? 0 : wait;
}
#define Z80_READ(a)             _Read(a)
#define Z80_WRITE(a,d)          _Write(a,d)
#define Z80_FETCH(a)            _Read(a)
#define Z80_OPCODE(a)           (((a) & 0x8000) ? _RunDisplay(a,((s->r - 1) & 0x7F) | z80.r7,at + s->count) : _Read(a))
#define Z80_INT_FROM_R
#define Z80_IN(p)               _In(p)
#define Z80_OUT(p,d)            _Out(p,d)
#define Z80_ACKNOWLEDGE()       _Acknowledge()
#define Z80_CONTEND(t,a)        _Hold(t,1)
#define Z80_CONTEND_IDLE(t,a,n) (0)
#define Z80_CONTEND_PORT(t,p)   (Z80_IS_CONTENDED(p) ? _Hold(t,2) : 0)
#define Z80_CONTEND_PORT_2(t,p) (0)
#define Z80_IS_CONTENDED(a)     ((void)(a),zx.isNMI && !z80.halted)
#define Z80_NAME                KEEPINRAM(_Execute)
static int _Execute(int cycles);
#include "z80_execute.h"

/**
 * @brief      Run the Z80. (The debugger calls this.)
 */
int KEEPINRAM(Z80ExecuteInstructions)(int cycles) { return _Execute(cycles); }

int KEEPINRAM(Z80Execute)(int cycles) {
    #ifdef CPU_DEBUGGER
    return DBGExecute(cycles);
    #else
    return Z80ExecuteInstructions(cycles);
    #endif
}

/**
 * @brief      Turbo : a program can go faster, but what makes the picture can't. So it is faster while there are NMIs, when only the
 *             program runs, and when there has been no picture for a while, as in FAST. The ROM times the first NMI, to see if this
 *             is a ZX81, so it isn't at once.
 */
static int KEEPINRAM(_Rate)(void) {
    if (!turbo) return 1;
    const bool isFree = zx.isNMI ? nmis >= TURBO_AFTER : !zx.isVSync && at - lastSync > BLANK_TIME;
    return isFree ? turboRate : 1;
}

// *******************************************************************************************
//
//                                         The machine
//
// *******************************************************************************************

/**
 * @brief      The NMIs have been turned off, in turbo, so the ROM is about to start the picture. That has to be where it would have been
 *             at the usual speed, counting from the last NMI's sync.
 */
static void KEEPINRAM(_LastNMI)(void) {
    const int length = SYNC_TO - SYNC_FROM;
    const int should = syncAt + sinceSync - length * rate + length;                 // (It waited for the sync to end.)
    if (should > at) { at = should;rest = 0; }
}

/**
 * @brief      Run until the television starts another frame.
 */
void KEEPINRAM(ZXRunFrame)(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    VIDStartFrame(draw);
    isOver = false;
    while (!isOver && !VIDIsOver(at)) {
        const int next = _NextEvent();
        if (next > at) {
            const int now = _Rate();
            if (now != rate) { rate = now;rest = 0; }
            const int start = zx.isHSync ? nextEnd - (SYNC_TO - SYNC_FROM) : nextStart;
            holdFrom = (start - at) * rate - rest;holdTo = holdFrom + (SYNC_TO - SYNC_FROM) * rate;
            const int late = (zx.isNMI && !zx.isHSync) ? 1 : 0;                     // It has to have come before an instruction's last T-state.
            const bool wasNMI = zx.isNMI;
            const int ran = Z80Execute((next + late - at) * rate - rest);
            z80.elapsed = 0;
            if (ran == 0) return;                                                   // It was closed, in the debugger.
            rest += ran;at += rest / rate;rest %= rate;
            sinceSync += ran;
            if (now > 1 && wasNMI && !zx.isNMI) _LastNMI();
            if (z80.stop) TAPQuick();
        }
        if (at >= next && next == _NextEvent()) {                                   // (Unless the Z80 has just changed it)
            _Event(next);
            if (zx.isHSync) { syncAt = next;sinceSync = (at - next) * rate + rest; }
        }
    }
    const int length = at;
    VIDEndFrame(length);TAPFrame(length);AUDEndFrame(length);
    zx.before += length;at = 0;
    zx.zero -= length;nextStart -= length;nextEnd -= length;lastSync -= length;syncAt -= length;
    if (lastSync < -BLANK_TIME * 2) lastSync = -BLANK_TIME * 2;
    zx.frames++;
    JOYUpdate();KEYUpdate();PRNUpdate();
}

#ifdef CPU_DEBUGGER
/**
 * @brief      The debugger's four lines about the machine.
 */
static void _Information(int line,char *buffer) {
    static const char *format[4] = { "T\t%d\tLN\t%d","UL\t%d\tCT\t%d","NM\t%d\tVS\t%d","HS\t%d\tTP\t%d%%" };
    const int t = ZXTime();
    const int values[4][2] = { { t,VIDLine() },{ t - zx.zero,zx.counter },{ zx.isNMI,zx.isVSync },{ zx.isHSync,TAPPercent() } };
    sprintf(buffer,format[line],values[line][0],values[line][1]);
}
#endif

bool ZXInitialise(void) {
    zx.ram = FILAllocate(8 * ZX_BLOCK);nowhere = FILAllocate(ZX_BLOCK);board = FILAllocate(QS_SIZE);
    if (zx.ram == NULL || nowhere == NULL || board == NULL || !VIDInitialise()) return false;
    #ifdef CPU_DEBUGGER
    DBGSetMachine(ZXPeek,_Information,ZXPressReset);
    #endif
    return true;
}

static const char *ramNames[ZX_RAMS] = { "1K","2K","16K","32K","48K" };
static const char *charsNames[ZX_CHARS] = { "None","8K RAM","64","CHR$128","QS" };
const char *ZXRAMName(int size) { return ramNames[size]; }
const char *ZXCharsName(int how) { return charsNames[how]; }
void ZXSetROM(int rom) { nextROM = (rom < 0 || rom >= ZX_ROMS) ? 0 : rom; }
int ZXGetROM(void) { return nextROM; }
void ZXSetRAM(int size) { nextRAM = (size < 0 || size >= ZX_RAMS) ? RAM_16K : size; }
int ZXGetRAM(void) { return nextRAM; }
void ZXSetChars(int how) { nextChars = (how < 0 || how >= ZX_CHARS) ? CHARS_ROM : how; }
int ZXGetChars(void) { return nextChars; }
void ZXSet60Hz(bool on) { is60Hz = on; }
bool ZXIs60Hz(void) { return is60Hz; }
void ZXSetTurbo(bool on) { turbo = on; }
bool ZXGetTurbo(void) { return turbo; }

/**
 * @brief      Give a program as much as there is time for.
 */
void ZXAdjustTurbo(int taken,int most) {
    if (!turbo || taken <= 0) return;
    const int could = (int)((int64_t)turboRate * most / taken);
    const int next = (could > turboRate) ? turboRate + 1 : could;
    turboRate = (next < 1) ? 1 : (next > TURBO_MOST) ? TURBO_MOST : next;
}

void ZXPressReset(void) {
    Z80Reset();
    zx.isNMI = zx.isVSync = zx.isHSync = false;
    _Zero(at);zx.counter = 0;rest = 0;
    AUDReset();
}

void ZXReset(void) {
    while (!MODIsThere(nextROM)) nextROM = (nextROM + 1) % ZX_ROMS;
    zx.rom = zxROMs[nextROM].data;zx.frames = 0;
    memset(zx.ram,0,8 * ZX_BLOCK);memset(board,0,QS_SIZE);
    _Map();
    ZXPressReset();
    VIDRedraw();
}
