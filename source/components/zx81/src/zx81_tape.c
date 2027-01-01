// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_tape.c
//      Purpose :   Tapes : .p, .p81, .81, .tzx, .wav and .csw files, and SAVE.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      On a tape a program is its name, whose last character has bit 7 set, and then the memory from 4009 to where E_LINE says. A bit is
//      4 pulses for a 0 or 9 for a 1, and then a gap. A .p is only the memory, and a .p81 or .81 has the name too, and may have several.
//
//      Whatever a file is, it is kept in two ways : as a .tzx, whose blocks say how long each half of each wave is, and as the programs'
//      bytes. A .p is made into a .tzx, and the others are listened to when they are put in, to find any programs. (The waves are the
//      Spectrum emulator's.) A tape with none, for a loader of its own or a Forth, only has waves.
//
//      Fast : the ROM reads a byte by a routine at 034C, that begins by looking at port FE. It is given its byte then, and returns. It
//      still does all the rest itself : comparing the name, knowing when it is at the end, and starting the program. SAVE's routine at
//      031E is the same, the other way round. Programs that call either work too. With Real, and for anything else that listens, the wave
//      is played.
//
//      A real tape goes on when nobody is listening. This one stops.
//
//      If the tape hasn't a program of the name that LOAD asks for, or there is no tape, then the file of that name in the same
//      directory is put in, or in the ZX81's own directory, which is where SAVE puts them. If there is none, a .p that is in will do,
//      as nobody knows what its name was.
//

#include <string.h>
#include <stdlib.h>
#include <strings.h>
#include <stdio.h>
#include <ctype.h>
#include "common_module.h"
#include "storage_module.h"
#include "archive_module.h"
#include "zx81_module.h"

#define MOST_TAPE       (4 * 1024 * 1024)
#define MOST_WAV        (64 * 1024 * 1024)
#ifdef RUNTIME
#define HOME            "/"
#else
#define HOME            "/software/sinclair-zx81/"
#endif
#define HEADER          (10)                                                        // A .tzx's
#define MILLISECOND     (3500)                                                      // A .tzx is in a Spectrum's T-states,
#define TAPE_CLOCK      (3500000)
#define FROM_CLOCK(t)   ((t) * 14 / 13)                                             // which 13 of a ZX81's are 14 of
#define TO_CLOCK(t)     ((t) * 13 / 14)
#define LISTENING       (150)                                                       // Reads of the port in a frame, by something that isn't the ROM. Keys take 9
#define QUIET_FRAMES    (3)                                                         // Then it stops
#define PROGRAMS        (32)
#define MOST_PROGRAM    (0xC000)
#define FIRST_BYTE      (0x4009)                                                    // Of memory, that is on it
#define E_LINE          (0x4014 - FIRST_BYTE)                                       // Where that is in a program
#define MOST_NAME       (128)
#define ENDED_BIT       (2500)                                                      // T-states with no pulse
#define ENDED_PROGRAM   (200 * MILLISECOND)

//
//      Where the ROM is after its INs and OUTs, and what it returns to. All three of Sinclair's editions are the same.
//
#define IN_BYTE         (0x034C)
#define AT_FIRST_READ   (0x0354)
#define AT_LATER_READ   (0x038D)
#define FROM_SEARCH     (0x034A)                                                    // It is waiting for a gap, before a name
#define AT_WRITE        (0x032B)
#define FROM_LEADER     (0x0302)                                                    // SAVE's silence, at its start

typedef enum { AT_BLOCK,AT_LEADER,AT_LENGTHS,AT_DATA,AT_SAMPLES,AT_RUNS,AT_SYMBOLS,AT_PAUSE } STAGE;

static uint8_t *tape = NULL;                                                        // The .tzx
static int size = 0;
static char where[FS_MAXFILENAMESIZE+1] = "";
static bool isHalted = false,level = false;
static int64_t moved = 0,edge = 0;                                                  // Where it is, and when the level next changes
static int seen = 0;                                                                // The time in the frame that moved is for
static bool isMoving = false;
static int reads = 0,quiet = 0;                                                     // In this frame ; and frames without enough
static bool isROM = false;                                                          // The ROM read it in this frame

static struct _WAVE {
    STAGE stage;
    int block,next;                                                                 // Where they are in the file
    int leader,leaderLength,sync[2],syncs;                                          // Pulses still to go
    int zero,one,bits,bitsLeft,at,half;                                             // The data : at is a byte
    int pause;                                                                      // Milliseconds after it
    bool isSilent;                                                                  // The next half wave is low, whatever was before it
    int ended;                                                                      // Nothing comes next : 1 as the last half wave ends, 2 when it has
    int64_t sampleLength,over;                                                      // 65536ths of a T-state, and those left from the last
    int loopTo,loops;
    int calls,call,callFrom;                                                        // Of a list of them, which, and the block it is in
    int tables,symbolsLeft,repeat,symbol,part;                                      // A generalized block
} t;                                                                                // Where the wave is up to

static inline int _Word(int p) { return (p + 2 <= size) ? tape[p] | (tape[p + 1] << 8) : 0; }
static inline int _Three(int p) { return (p + 3 <= size) ? tape[p] | (tape[p + 1] << 8) | (tape[p + 2] << 16) : 0; }
static inline int _Long(int p) { return (p + 4 <= size) ? (_Three(p) | (tape[p + 3] << 24)) & 0x7FFFFFFF : 0; }

static uint8_t *bytes = NULL;                                                        // The programs, one after another
static int bytesUsed = 0;
static struct {
    int start,memory,end;                                                           // In bytes : its name, what follows, and the end
    bool hasName;                                                                   // Or it is a .p, and that is only its file's
    struct _WAVE after;                                                             // The wave, once it has gone past
} programs[PROGRAMS];
static int count = 0,program = 0,position = 0;                                      // How many, which is next, and how far in it

// *******************************************************************************************
//
//                                          Blocks
//
// *******************************************************************************************

static void _SetData(int at,int bytes,int usedOfLast,int zero,int one) {
    t.at = at;t.half = 0;t.zero = zero;t.one = one;
    if (at + bytes > size) bytes = size - at;
    t.bitsLeft = (bytes <= 0) ? 0 : bytes * 8 - ((usedOfLast >= 1 && usedOfLast <= 8) ? 8 - usedOfLast : 0);
    t.bits = 0;
}

static void _SetLeader(int count,int length,int sync1,int sync2) {
    t.leader = count;t.leaderLength = length;t.sync[0] = sync1;t.sync[1] = sync2;t.syncs = 0;t.stage = AT_LEADER;
}

/**
 * @brief      A generalized block has a table of symbols, each being a few lengths, for its leader, and one for its data.
 */
static bool _Generalized(int p) {
    const int leaders = _Long(p + 6),most = (p + 18 <= size) ? tape[p + 10] : 0,kinds = (p + 18 <= size) ? (tape[p + 11] ? tape[p + 11] : 256) : 0;
    t.pause = _Word(p + 4);
    t.tables = p + 18;t.part = 0;t.symbol = -1;t.repeat = 0;
    t.symbolsLeft = leaders;
    t.at = t.tables + ((leaders > 0) ? kinds * (most * 2 + 1) : 0);
    t.stage = AT_SYMBOLS;t.half = 0;
    return true;
}

/**
 * @brief      Where the block after one is.
 */
static int _After(int p) {
    const int d = p + 1,first = (d < size) ? tape[d] : 0;
    switch (tape[p]) {
        case 0x10:                      return d + 4 + _Word(d + 2);
        case 0x11:                      return d + 18 + _Three(d + 15);
        case 0x12:                      return d + 4;
        case 0x13:                      return d + 1 + first * 2;
        case 0x14:                      return d + 10 + _Three(d + 7);
        case 0x15:                      return d + 8 + _Three(d + 5);
        case 0x16: case 0x17:           return d + _Long(d);
        case 0x20: case 0x23: case 0x24: return d + 2;
        case 0x21: case 0x30:           return d + 1 + first;
        case 0x22: case 0x25: case 0x27: return d;
        case 0x26:                      return d + 2 + _Word(d) * 2;
        case 0x28: case 0x32:           return d + 2 + _Word(d);
        case 0x31:                      return d + 2 + ((d + 1 < size) ? tape[d + 1] : 0);
        case 0x33:                      return d + 1 + first * 3;
        case 0x34:                      return d + 8;
        case 0x35:                      return d + 20 + _Long(d + 16);
        case 0x5A:                      return d + 9;                               // Two files that were joined
        default:                        return d + 4 + _Long(d);                    // 18, 19, 2A, 2B, and any new ones
    }
}

/**
 * @brief      Jumps and calls count blocks : which one this is, and where another is.
 */
static int _Number(int p) {
    int n = 0;
    for (int at = HEADER;at < p && at >= HEADER && at < size;at = _After(at)) n++;
    return n;
}
static int _Block(int n) {
    int at = HEADER;
    if (n < 0) return size;
    while (n-- > 0 && at >= HEADER && at < size) at = _After(at);
    return at;
}

static int _NextCall(void) {
    if (t.call < t.calls) return _Block(_Number(t.callFrom) + (int16_t)_Word(t.callFrom + 3 + t.call++ * 2));
    t.calls = 0;
    return _After(t.callFrom);
}

/**
 * @brief      Start the next block that makes a sound.
 *
 * @return     false if there isn't one : it is the end.
 */
static bool _StartBlock(void) {
    if (isHalted) return false;
    int backwards = 0;
    for (int tries = 0;tries < 4096;tries++) {
        const int p = t.block = t.next;
        if (p >= size) return false;
        const int d = p + 1;
        int n;
        switch (tape[p]) {
            case 0x10:                                                              // The Spectrum's own
                n = _Word(d + 2);t.pause = _Word(d);t.next = d + 4 + n;
                _SetLeader((d + 4 < size && tape[d + 4] < 128) ? 8063 : 3223,2168,667,735);_SetData(d + 4,n,8,855,1710);
                return true;
            case 0x11:                                                              // Data, at any speed
                n = _Three(d + 15);t.pause = _Word(d + 13);t.next = d + 18 + n;
                _SetLeader(_Word(d + 10),_Word(d),_Word(d + 2),_Word(d + 4));
                _SetData(d + 18,n,(d + 12 < size) ? tape[d + 12] : 8,_Word(d + 6),_Word(d + 8));
                return true;
            case 0x12:                                                              // A leader
                t.next = d + 4;t.pause = 0;_SetLeader(_Word(d + 2),_Word(d),0,0);_SetData(d,0,8,0,0);
                return true;
            case 0x13:                                                              // Lengths
                if (d >= size) return false;
                t.symbolsLeft = tape[d];t.at = d + 1;t.next = d + 1 + t.symbolsLeft * 2;t.pause = 0;t.stage = AT_LENGTHS;
                return true;
            case 0x14:                                                              // Data without a leader
                n = _Three(d + 7);t.pause = _Word(d + 5);t.next = d + 10 + n;
                _SetLeader(0,0,0,0);_SetData(d + 10,n,(d + 4 < size) ? tape[d + 4] : 8,_Word(d),_Word(d + 2));
                return true;
            case 0x15:                                                              // Samples
                n = _Three(d + 5);t.pause = _Word(d + 2);t.next = d + 8 + n;t.sampleLength = (int64_t)_Word(d) << 16;t.over = 0;
                _SetData(d + 8,n,(d + 4 < size) ? tape[d + 4] : 8,0,0);t.stage = AT_SAMPLES;
                return true;
            case 0x18:                                                              // How long each part is, in samples
                n = _Long(d);t.next = d + 4 + n;t.pause = _Word(d + 4);
                if (d + 14 > size || tape[d + 9] != 1 || _Three(d + 6) == 0) { LOG("A part of the tape is packed, and can't be read");break; }
                t.sampleLength = ((int64_t)TAPE_CLOCK << 16) / _Three(d + 6);t.over = 0;t.at = d + 14;t.stage = AT_RUNS;
                return true;
            case 0x19:
                t.next = d + 4 + _Long(d);
                if (_Generalized(d)) return true;
                break;
            case 0x20:                                                              // Silence. 0 is to stop the tape
                t.next = d + 2;t.pause = _Word(d);
                if (t.pause == 0) { isHalted = true;return false; }
                t.stage = AT_PAUSE;t.half = 0;
                return true;
            case 0x23:                                                              // A jump
                t.next = _Block(_Number(p) + (int16_t)_Word(d));
                if (t.next <= p && ++backwards > 64) return false;                  // (Round and round, with nothing in it)
                break;
            case 0x26:                                                              // Calls of some others
                t.calls = _Word(d);t.call = 0;t.callFrom = p;t.next = _NextCall();break;
            case 0x27:   t.next = (t.calls > 0) ? _NextCall() : d;break;
            case 0x2A:                                                              // (Stop, on a 48K Spectrum)
                t.next = d + 4;
                break;
            case 0x24:   t.next = d + 2;t.loops = _Word(d);t.loopTo = t.next;break;
            case 0x25:   t.next = (--t.loops > 0) ? t.loopTo : d;break;
            case 0x2B:   t.next = d + 5;t.isSilent = false;if (d + 4 < size) level = !(tape[d + 4] & 1);break; // (It changes as the next one starts.)
            default:     t.next = _After(p);break;                                  // The rest say something about it, or are a choice
        }
        if (t.next < HEADER) return false;
    }
    return false;
}

static inline void _Change(void) { if (t.isSilent) t.isSilent = false; else level = !level; }
static inline int _Bit(void) {                                                      // The next, without taking it
    return (tape[t.at] >> (7 - t.bits)) & 1;
}
static inline void _TakeBit(void) { t.bitsLeft--;if (++t.bits == 8) { t.bits = 0;t.at++; } }

/**
 * @brief      The next length of a generalized block, or 0 when there are no more.
 */
static int _Symbols(bool *changes) {
    const int p = t.block + 1,mostLeader = tape[p + 10],most = tape[p + 16],kinds = tape[p + 17] ? tape[p + 17] : 256;
    while (true) {
        const int width = (t.part == 0) ? mostLeader : most;
        if (t.symbol >= 0) {
            const int table = t.tables + t.symbol * (width * 2 + 1);
            const int length = (t.half < width) ? _Word(table + 1 + t.half * 2) : 0;
            if (length > 0) {
                *changes = true;
                if (t.half == 0 && table < size) {                                  // Which way the first one goes
                    const int way = tape[table] & 3;
                    if (way == 1) *changes = false; else if (way == 2) level = true; else if (way == 3) level = false;
                }
                t.half++;
                return length;
            }
            t.symbol = -1;t.half = 0;
        }
        if (t.part == 0) {
            if (t.repeat > 0) { t.repeat--;t.symbol = t.zero;continue; }
            if (t.symbolsLeft > 0) {
                if (t.at + 3 > size) return 0;
                t.symbolsLeft--;t.zero = tape[t.at];t.repeat = _Word(t.at + 1);t.at += 3;
                continue;
            }
            t.part = 1;t.tables = t.at;t.at = t.tables + ((_Long(p + 12) > 0) ? kinds * (most * 2 + 1) : 0);t.bits = 0;t.symbolsLeft = _Long(p + 12);
            continue;
        }
        if (t.symbolsLeft == 0) return 0;
        t.symbolsLeft--;
        int wide = 0;
        while ((1 << wide) < kinds) wide++;
        t.symbol = 0;
        for (int i = 0;i < wide;i++) {
            if (t.at >= size) return 0;
            t.symbol = (t.symbol << 1) | _Bit();
            if (++t.bits == 8) { t.bits = 0;t.at++; }
        }
    }
}

/**
 * @brief      What comes next on the tape. The level is changed.
 *
 * @return     How long it lasts, in ticks. 0 at the end.
 */
static int _Next(void) {
    while (true) {
        int length = 0;
        bool changes = true;
        switch (t.stage) {
            case AT_BLOCK:
                if (!_StartBlock()) {                                               // The end, or a stop : the last half wave has to end, and then it is low.
                    if (t.ended == 2) return 0;
                    if (t.ended++ == 0) _Change(); else { level = false;t.isSilent = true; }
                    return MILLISECOND;
                }
                t.ended = 0;
                continue;
            case AT_LEADER:
                if (t.leader > 0) { t.leader--;length = t.leaderLength;break; }
                if (t.syncs < 2) { length = t.sync[t.syncs++];if (length == 0) continue;break; }
                t.stage = AT_DATA;
                continue;
            case AT_DATA:
                if (t.bitsLeft <= 0) { t.stage = AT_PAUSE;t.half = 0;continue; }
                length = _Bit() ? t.one : t.zero;
                if (t.half ^= 1) break;
                _TakeBit();
                break;
            case AT_LENGTHS:
                if (t.symbolsLeft == 0 || t.at + 2 > size) { t.stage = AT_BLOCK;continue; }
                t.symbolsLeft--;length = _Word(t.at);t.at += 2;
                break;
            case AT_SAMPLES: {
                if (t.bitsLeft <= 0) { t.stage = AT_PAUSE;t.half = 0;continue; }
                const int is = _Bit();
                int64_t most = t.over;
                while (t.bitsLeft > 0 && _Bit() == is && most < (1ll << 40)) { most += t.sampleLength;_TakeBit(); }
                length = (int)(most >> 16);t.over = most & 0xFFFF;
                level = is;changes = false;t.isSilent = false;
                break;
            }
            case AT_RUNS: {
                if (t.at >= t.next || t.at >= size) { t.stage = AT_PAUSE;t.half = 0;continue; }
                int n = tape[t.at++];
                if (n == 0) { n = _Long(t.at);t.at += 4; }
                _Change();
                const int64_t most = n * t.sampleLength + t.over;
                t.over = most & 0xFFFF;
                if (most >> 16 == 0) continue;
                return (most >> 16 > 0x10000000) ? 0x10000000 : (int)(most >> 16);
            }
            case AT_SYMBOLS:
                t.isSilent = false;length = _Symbols(&changes);                     // (They say themselves.)
                if (length == 0) { t.stage = AT_PAUSE;t.half = 0;continue; }
                break;
            case AT_PAUSE:                                                          // The last half wave has to end, and then it is low.
                if (t.pause == 0) { t.stage = AT_BLOCK;continue; }
                if (t.half == 0) { t.half = 1;_Change();return MILLISECOND; }
                t.stage = AT_BLOCK;t.ended = 2;level = false;t.isSilent = true;
                return t.pause * MILLISECOND;
        }
        if (length == 0) continue;
        if (changes) _Change();
        return length;
    }
}

// *******************************************************************************************
//
//                                       Finding programs
//
// *******************************************************************************************

static inline int _WordAt(const uint8_t *p) { return p[0] | (p[1] << 8); }
static inline uint32_t _LongAt(const uint8_t *p) { return _WordAt(p) | ((uint32_t)_WordAt(p + 2) << 16); }

/**
 * @brief      How long a program is, from its own E_LINE, or 0 if it can't be one.
 */
static int _Length(const uint8_t *memory,int most) {
    const int length = (most > E_LINE + 1) ? _WordAt(memory + E_LINE) - FIRST_BYTE : 0;
    return (length > 0x33 && length < MOST_PROGRAM) ? length : 0;
}

/**
 * @brief      Add one.
 *
 * @param[in]  name     In the ZX81's characters, the last with bit 7 set
 * @param[in]  memory   What follows it
 * @param[in]  given    How much there is. What is missing is 0
 */
static bool _AddProgram(const uint8_t *name,int nameLength,const uint8_t *memory,int given,bool hasName) {
    const int length = _Length(memory,given);
    if (length == 0 || count == PROGRAMS) return false;
    uint8_t *longer = FILAllocate(bytesUsed + nameLength + length);
    if (longer == NULL) return false;
    if (bytes != NULL) memcpy(longer,bytes,bytesUsed);
    free(bytes);bytes = longer;
    programs[count].start = bytesUsed;programs[count].hasName = hasName;
    memcpy(bytes + bytesUsed,name,nameLength);bytesUsed += nameLength;
    programs[count].memory = bytesUsed;
    memset(bytes + bytesUsed,0,length);memcpy(bytes + bytesUsed,memory,(given < length) ? given : length);bytesUsed += length;
    programs[count].end = bytesUsed;
    memset(&programs[count].after,0,sizeof(struct _WAVE));
    count++;
    return true;
}

static int _NameLength(const uint8_t *p,int most) {                                 // With its last character, or 0 if it doesn't end
    for (int i = 0;i < most && i < MOST_NAME;i++) if (p[i] & 0x80) return i + 1;
    return 0;
}

/**
 * @brief      Listen to it all, for programs.
 */
static void _FindPrograms(void) {
    uint8_t *found = FILAllocate(MOST_PROGRAM + MOST_NAME);
    int bits = 0,edges = 0,length;
    int64_t since = 0;                                                              // The last change
    if (found == NULL) return;
    TAPRewind();
    while (true) {
        const bool was = level;
        length = _Next();
        if (length > 0 && level != was) { edges++;since = 0; }
        since += length;
        if (since > ENDED_BIT && edges > 0) {                                       // A bit : 8 changes or 18, perhaps with one lost
            if (edges >= 6 && edges <= 20 && bits < (MOST_PROGRAM + MOST_NAME) * 8) {
                found[bits / 8] = (found[bits / 8] << 1) | (edges > 12);bits++;
            }
            edges = 0;
        }
        if ((length == 0 || since > ENDED_PROGRAM) && bits > 0) {
            const int name = _NameLength(found,bits / 8);
            if (name > 0 && _AddProgram(found,name,found + name,bits / 8 - name,true)) programs[count - 1].after = t;
            bits = 0;
        }
        if (length == 0) break;
    }
    free(found);
}

// *******************************************************************************************
//
//                                         Listening
//
// *******************************************************************************************

static int _Return(void) { return ZXPeek(z80.sp.w) | (ZXPeek(z80.sp.w + 1) << 8); } // Where a routine returns to
static bool _IsBASIC(void) {
    static const uint8_t start[8] = { 0x0E,0x01,0x06,0x00,0x3E,0x7F,0xDB,0xFE };    // What is at IN_BYTE
    return memcmp(zx.rom + IN_BYTE,start,sizeof(start)) == 0;
}

static void KEEPINRAM(_Run)(int now) {
    if (now > seen) { moved += FROM_CLOCK(now - seen);seen = now; }
    while (edge <= moved) {
        const int length = _Next();
        if (length == 0) { edge = moved + MILLISECOND;return; }                     // The end, or a stop
        edge += length;
    }
}

/**
 * @brief      The next program has been passed. The wave goes to its end too.
 */
static void _EndProgram(void) {
    if (program < count) { t = programs[program++].after;level = false;edge = moved + MILLISECOND; }
    position = 0;
}

static bool _Fetch(const char *name);

/**
 * @brief      The ROM is looking for a name, that DE is the address of, or for any if D's bit 7 is set. If the tape hasn't one, it may
 *             be a file.
 */
static void _Search(void) {
    char wanted[MOST_NAME + 1];
    int n = 0;
    if (position > 0) _EndProgram();                                                // (It was another name.)
    if (z80.de.b.h & 0x80) return;
    do {
        const uint8_t c = ZXPeek(z80.de.w + n);
        wanted[n++] = VIDCharacter(c & 0x7F);
        if (c & 0x80) break;
    } while (n < MOST_NAME);
    wanted[n] = '\0';
    for (int i = program;i < count;i++) {
        bool same = programs[i].memory - programs[i].start == n;
        for (int j = 0;j < n && same;j++) same = bytes[programs[i].start + j] == ZXPeek(z80.de.w + j);
        if (same) return;
    }
    _Fetch(wanted);                                                                 // (If there is none, a .p that is in will do.)
}

/**
 * @brief      The ROM wants a byte. It is given it : the routine is over.
 */
static void _GiveByte(void) {
    int at = programs[program].start + position;
    uint8_t c;
    if (!programs[program].hasName && at < programs[program].memory && !(z80.de.b.h & 0x80) && _Return() < 0x0374) { // The name that it wants
        c = ZXPeek(z80.hl.w);
        position = (c & 0x80) ? programs[program].memory - programs[program].start : 0;
    } else { c = bytes[at];position++; }
    ZXReturn();
    z80.bc.w = c;
    if (programs[program].start + position >= programs[program].end) _EndProgram();
}

static enum { NOTHING,GIVE_BYTE,TOOK_BYTE } todo = NOTHING;                          // Once this instruction has ended

/**
 * @brief      Port FE has been read.
 *
 * @return     The level.
 */
bool KEEPINRAM(TAPRead)(int time) {
    reads++;
    const int from = z80.portPC;
    if (from < 0x2000 && _IsBASIC()) {
        if (from == AT_FIRST_READ || from == AT_LATER_READ) {
            isROM = true;
            if (ZXGetFastLoad() && from == AT_FIRST_READ && z80.bc.w == 1) {        // It is at the start of a byte.
                if (_Return() == FROM_SEARCH) _Search();
                else if (program < count) { todo = GIVE_BYTE;z80.stop = true; }
            }
            if (ZXGetFastLoad() && count > 0) return false;
        } else if (ZXGetFastLoad() && _Return() == FROM_LEADER) z80.de.w = 1;       // SAVE needn't wait.
    }
    if (!isMoving || tape == NULL) return false;
    _Run(time);
    AUDTape(level,time);
    return level;
}

// *******************************************************************************************
//
//                                           SAVE
//
// *******************************************************************************************

static uint8_t *saved = NULL;                                                       // Its name, and then what follows
static int savedBits = 0,savedQuiet = 0;

/**
 * @brief      Write what was recorded, if it is a program, as <name>.p in the ZX81's directory.
 */
void TAPSave(void) {
    char name[FS_MAXFILENAMESIZE+1] = HOME;
    const int length = savedBits / 8,n = _NameLength(saved,(saved == NULL) ? 0 : length),memory = (n > 0) ? _Length(saved + n,length - n) : 0;
    savedBits = 0;
    if (memory == 0 || length < n + memory) return;
    char *to = name + strlen(name);
    for (int i = 0;i < n && i < 32;i++) {
        const char c = VIDCharacter(saved[i] & 0x7F);
        *to++ = (isalnum((unsigned char)c) || c == ' ' || c == '-' || c == '+' || c == '$' || c == '(' || c == ')') ? c : '_';
    }
    strcpy(to,".p");
    const int32_t h = STGIsAvailable() ? FSOpenMode(name,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0 || FSWrite(h,saved + n,memory) != memory) LOG("%s can't be written",name); else LOG("Saved %s",name);
    if (h >= 0) FSClose(h);
}

/**
 * @brief      Port FF has been written. The first pulse of each of SAVE's bits has how many there are to be in both A and C : 4 or 9.
 *             E has the rest of the byte, and its bit 0 is only set for the first of the eight.
 */
void KEEPINRAM(TAPWrite)(uint8_t data,int time) {
    if (z80.portPC != AT_WRITE || data != z80.bc.b.l || (data != 4 && data != 9) || !_IsBASIC()) return;
    if (saved == NULL) saved = FILAllocate(MOST_PROGRAM + MOST_NAME);
    if (saved == NULL || savedBits >= (MOST_PROGRAM + MOST_NAME) * 8) return;
    savedQuiet = 0;
    const int bit = data == 9;
    if (ZXGetFastLoad() && (z80.de.b.l & 1)) {
        saved[savedBits / 8] = (bit << 7) | (z80.de.b.l >> 1);savedBits += 8;
        todo = TOOK_BYTE;z80.stop = true;
        return;
    }
    saved[savedBits / 8] = (saved[savedBits / 8] << 1) | bit;savedBits++;
}

/**
 * @brief      The Z80 has stopped. If that was for this, its routine is over.
 */
void KEEPINRAM(TAPQuick)(void) {
    if (todo == NOTHING) return;
    if (todo == GIVE_BYTE) { _GiveByte();z80.af.b.l |= 1; }
    else { ZXReturn();z80.de.b.l = 0;z80.af.b.l |= 0x41; }
    todo = NOTHING;
}

/**
 * @brief      A frame has ended.
 */
void TAPFrame(int length) {
    if (savedBits > 0 && ++savedQuiet > 25) TAPSave();
    const bool isListening = tape != NULL && (isROM || reads > LISTENING);
    quiet = isListening ? 0 : quiet + 1;
    if (isMoving) _Run(length);
    seen = 0;
    if (quiet > QUIET_FRAMES) { if (isMoving) AUDTape(false,length);isMoving = false; }
    if (isListening && !isMoving) isMoving = true;
    isROM = false;reads = 0;
}

static bool _IsEnded(void) { return (ZXGetFastLoad() && count > 0) ? program >= count : t.stage == AT_BLOCK && (t.next >= size || isHalted); }
bool TAPHasBegun(void) { return program > 0 || position > 0 || moved > 0; }
bool TAPIsMoving(void) { return savedBits > 0 || (isMoving && !_IsEnded()); }

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

const char *TAPWhere(void) { return where; }
int TAPPrograms(void) { return count; }
int TAPMemory(void) { return (count == 0) ? 0 : FIRST_BYTE + programs[0].end - programs[0].memory; }

/**
 * @brief      Where its first program has to be told to start, if it was saved by typing SAVE : it stops when it is loaded, for
 *             somebody to type RUN. One that saved itself has a next line (NXTLIN), and goes on from there.
 *
 * @return     A line, or 0 if it starts itself. It is 1, unless the file's name has another, as in "Quest [GOTO 20].p".
 */
int TAPFirstLine(void) {
    if (count == 0) return 0;
    const uint8_t *memory = bytes + programs[0].memory;
    const int screen = _WordAt(memory + 0x400C - FIRST_BYTE),next = _WordAt(memory + 0x4029 - FIRST_BYTE);
    if (next < screen || screen <= 0x407D) return 0;
    const char *said = strstr(where,"[GOTO ");
    const int line = (said == NULL) ? 1 : atoi(said + 6);
    return (line < 1 || line > 9999) ? 1 : line;
}

int TAPPercent(void) {
    if (tape == NULL || size <= HEADER) return 0;
    if (ZXGetFastLoad() && count > 0) return (program >= count) ? 100 : (int)((int64_t)(programs[program].start + position) * 100 / bytesUsed);
    return (int)((int64_t)((t.stage == AT_BLOCK) ? t.next : t.block) * 100 / size);
}

void TAPRewind(void) {
    memset(&t,0,sizeof(t));t.block = t.next = HEADER;t.ended = 2;t.isSilent = true;
    moved = 0;edge = MILLISECOND;level = isHalted = isMoving = false;quiet = QUIET_FRAMES;reads = 0;
    program = position = 0;
}

static const uint8_t start[HEADER] = { 'Z','X','T','a','p','e','!',0x1A,1,20 };

/**
 * @brief      Make the programs into a .tzx, with a generalized block for each. Its two symbols are 4 pulses and 9, and then the gap.
 */
#define HALF            (530)                                                       // What the ROM makes, in T-states of a .tzx
#define GAP             (4700)
#define SYMBOLS         (18)                                                        // The most halves in one
#define DATA_START      (1 + 18 + 2 * (SYMBOLS * 2 + 1))                            // Of a block

static uint8_t *_ToTzx(int *length) {
    uint8_t *to = FILAllocate(HEADER + bytesUsed + count * DATA_START);
    int n = HEADER;
    if (to == NULL) return NULL;
    memcpy(to,start,HEADER);
    for (int i = 0;i < count;i++) {
        const int bytesIn = programs[i].end - programs[i].start;
        const uint32_t fields[3] = { DATA_START - 5 + bytesIn,0,bytesIn * 8 };      // How long it is, and how many symbols
        uint8_t *p = to + n;
        memset(p,0,DATA_START);
        p[0] = 0x19;
        for (int b = 0;b < 4;b++) { p[1 + b] = fields[0] >> (b * 8);p[13 + b] = fields[2] >> (b * 8); }
        p[5] = 2000 & 0xFF;p[6] = 2000 >> 8;p[17] = SYMBOLS;p[18] = 2;
        for (int s = 0;s < 2;s++) {
            uint8_t *q = p + 19 + s * (SYMBOLS * 2 + 1);
            const int halves = s ? 18 : 8;
            q[0] = 3;                                                               // It starts low.
            for (int h = 0;h < halves;h++) { const int is = (h == halves - 1) ? GAP : HALF;q[1 + h * 2] = is & 0xFF;q[2 + h * 2] = is >> 8; }
        }
        memcpy(p + DATA_START,bytes + programs[i].start,bytesIn);
        n += DATA_START + bytesIn;
        programs[i].after.block = programs[i].after.next = n;programs[i].after.ended = 2;programs[i].after.isSilent = true;
    }
    *length = n;
    return to;
}

static bool _IsType(const char *name,const char *is) { const char *type = strrchr(name,'.');return type != NULL && strcasecmp(type,is) == 0; }

#define RUNS_START      (HEADER + 15)                                               // Where a block of runs starts, after its own header

/**
 * @brief      Make a tape of one block of runs, with room for so many bytes of them.
 */
static uint8_t *_StartRuns(int rate,int room) {
    uint8_t *to = FILAllocate(RUNS_START + room);
    if (to == NULL) return NULL;
    memset(to,0,RUNS_START);memcpy(to,start,HEADER);
    to[HEADER] = 0x18;
    for (int i = 0;i < 3;i++) to[HEADER + 7 + i] = rate >> (i * 8);
    to[HEADER + 10] = 1;
    return to;
}
static int _EndRuns(uint8_t *to,int bytes) {
    for (int i = 0;i < 4;i++) to[HEADER + 1 + i] = (uint32_t)(bytes + 10) >> (i * 8);
    return RUNS_START + bytes;
}

/**
 * @brief      A .csw has runs already, which may be packed.
 */
static uint8_t *_FromCSW(const uint8_t *data,int bytes,int *length) {
    if (bytes < 0x20 || memcmp(data,"Compressed Square Wave\x1A",23) != 0) return NULL;
    const bool isNew = data[0x17] >= 2;
    if (isNew && bytes < 0x34) return NULL;
    const int rate = isNew ? (int)_LongAt(data + 0x19) : _WordAt(data + 0x19),kind = data[isNew ? 0x21 : 0x1B];
    const int from = isNew ? 0x34 + data[0x23] : 0x20,left = bytes - from;
    if (rate <= 0 || left <= 0 || kind < 1 || kind > 2) return NULL;
    int room = left;
    if (kind == 2) {                                                                // It says how many runs there are, but not how many bytes
        const uint32_t runs = _LongAt(data + 0x1D);
        room = (runs > MOST_TAPE) ? MOST_TAPE : runs + runs / 4 + 1024;
    }
    uint8_t *to = _StartRuns(rate,room);
    if (to == NULL) return NULL;
    if (kind == 1) memcpy(to + RUNS_START,data + from,left);
    const int got = (kind == 1) ? left : ARCInflate(data + from + 2,left - 2,to + RUNS_START,room);
    if (got <= 0) { free(to);return NULL; }
    *length = _EndRuns(to,got);
    return to;
}

/**
 * @brief      A .wav : how long it is above or below the middle. It has to go a little past it, so a hiss isn't heard.
 */
static uint8_t *_FromWAV(const uint8_t *data,int bytes,int *length) {
    int channels = 0,rate = 0,bits = 0,at = 12;
    if (bytes < 44 || memcmp(data,"RIFF",4) != 0 || memcmp(data + 8,"WAVE",4) != 0) return NULL;
    while (at + 8 <= bytes && memcmp(data + at,"data",4) != 0) {
        if (memcmp(data + at,"fmt ",4) == 0 && at + 24 <= bytes) { channels = data[at + 10];rate = _LongAt(data + at + 12);bits = data[at + 22]; }
        const uint32_t n = _LongAt(data + at + 4);
        if (n > (uint32_t)bytes) return NULL;
        at += 8 + n + (n & 1);
    }
    if (at + 8 > bytes || channels < 1 || rate <= 0 || (bits != 8 && bits != 16)) return NULL;
    const int size = channels * bits / 8,count = (bytes - at - 8) / size,room = count / 2 + 1024;
    const uint8_t *p = data + at + 8 + size - channels * bits / 8;
    uint8_t *to = _StartRuns(rate,room);
    if (to == NULL) return NULL;
    int n = 0,run = 0,isHigh = 0;
    for (int i = 0;i < count && n + 5 < room;i++,p += size) {
        const int v = (bits == 8) ? p[0] - 128 : (int8_t)p[1];
        if (isHigh ? v < -6 : v > 6) {
            isHigh = !isHigh;
            if (run > 0 && run < 256) to[RUNS_START + n++] = run;
            if (run >= 256) { to[RUNS_START + n++] = 0;for (int b = 0;b < 4;b++) to[RUNS_START + n++] = run >> (b * 8); }
            run = 0;
        }
        run++;
    }
    *length = _EndRuns(to,n);
    return to;
}

/**
 * @brief      A file's name, without its directory or type, in the ZX81's characters.
 *
 * @return     How long it is.
 */
static int _FromName(const char *name,uint8_t *to) {
    const char *slash = strrchr(name,'/');
    int n = 0;
    if (slash != NULL) name = slash + 1;
    for (;*name != '\0' && *name != '.' && n < 16;name++) {
        for (int c = 0;c < 0x40;c++) if (VIDCharacter(c) == toupper((unsigned char)*name) && *name != '#') { to[n++] = c;break; }
    }
    if (n == 0) to[n++] = 0x26;                                                     // A
    to[n - 1] |= 0x80;
    return n;
}

bool TAPIsTape(const char *name) {
    static const char *const types[] = { ".p",".p81",".81",".tzx",".wav",".csw",NULL };
    for (int i = 0;types[i] != NULL;i++) if (_IsType(name,types[i])) return true;
    return false;
}

static void _Remove(void) {
    free(tape);free(bytes);
    tape = bytes = NULL;size = bytesUsed = count = 0;where[0] = '\0';
}

/**
 * @brief      Put one in. It keeps a copy.
 *
 * @return     false if it isn't one. Then there is none in.
 */
bool TAPInsertData(const char *name,const uint8_t *data,int length) {
    uint8_t characters[MOST_NAME];
    _Remove();TAPRewind();
    if (length > HEADER && memcmp(data,start,8) == 0) {
        size = length;tape = FILAllocate(length);
        if (tape != NULL) memcpy(tape,data,length);
    } else if (_IsType(name,".csw")) tape = _FromCSW(data,length,&size);
    else if (_IsType(name,".wav")) tape = _FromWAV(data,length,&size);
    else if (_IsType(name,".p81") || _IsType(name,".81")) {
        for (int at = 0;at < length;) {
            const int n = _NameLength(data + at,length - at);
            if (n == 0 || !_AddProgram(data + at,n,data + at + n,length - at - n,true)) break;
            at += programs[count - 1].end - programs[count - 1].start;
        }
    } else if (_IsType(name,".p")) _AddProgram(characters,_FromName(name,characters),data,length,false);
    if (tape != NULL) _FindPrograms(); else if (count > 0) tape = _ToTzx(&size);
    if (tape == NULL) { _Remove();TAPRewind();return false; }
    snprintf(where,sizeof(where),"%s",name);
    TAPRewind();
    return true;
}

bool TAPInsert(const char *name) {
    char type[FS_MAXFILENAMESIZE+1];
    int length = 0;
    if (name[0] == '\0') { _Remove();TAPRewind();return true; }
    uint8_t *data = FILRead(name,MOST_WAV,type,&length);
    const bool isIn = data != NULL && TAPIsTape(type) && TAPInsertData(type,data,length);
    free(data);
    if (isIn) snprintf(where,sizeof(where),"%s",name);
    return isIn;
}

/**
 * @brief      Put in the file that has the name LOAD wants, if there is one : beside the tape that is in, or in the ZX81's directory.
 */
static bool _Fetch(const char *name) {
    static const char *const types[] = { ".p",".P",".p81",".81",".tzx",NULL };
    char path[FS_MAXFILENAMESIZE+1];
    FSOBJECTINFO info;
    for (int place = 0;place < 2;place++) {
        snprintf(path,sizeof(path),"%s",place ? HOME : where);
        char *slash = strrchr(path,'/');
        if (slash == NULL) continue;
        const int left = sizeof(path) - (slash + 1 - path);
        for (int i = 0;types[i] != NULL;i++) for (int lower = 0;lower < 2;lower++) {
            snprintf(slash + 1,left,"%s%s",name,types[i]);
            for (char *p = slash + 1;lower && *p != '\0';p++) *p = tolower((unsigned char)*p);
            if (STGIsAvailable() && FSStatus(path,&info) == 0 && !info.isDirectory && TAPInsert(path)) return true;
        }
    }
    return false;
}
