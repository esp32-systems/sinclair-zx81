// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_sound.c
//      Purpose :   The television's speaker, the tape, and the AY-3-8912 of a ZonX.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A ZX81 has no sound. Some programs made it by sending sync, which a television's speaker buzzes with, and some for a ZonX box,
//      which has an AY-3-8912. The buzz is there all the time, so it is only heard if it is asked for.
//
//      What is heard is worked out as the machine runs : a change fills in the samples up to when it happened, and each is the average
//      level over its time. The sound task takes them from a queue. (This is the Spectrum emulator's.)
//
//      The AY counts once every 16 T-states, as its clock is half of the Z80's. Rather than do each count, it is worked out how many go by before anything that can be
//      heard changes.
//

#include <string.h>
#include "common_module.h"
#include "sound_module.h"
#include "zx81_module.h"

#define QUEUE_SIZE      (8192)                                                      // Pairs of samples, a power of 2
#define COUNT           (16)                                                        // T-states
#define HIGHEST         (5)                                                         // A tone of up to this can't be heard (over 21kHz) :
                                                                                    // it is its average.
#define MOST_COUNTS     (1024)                                                      // Looked ahead
#define SCALE           (7)                                                         // From the mixer's levels to 16 bits
#define SPEAKER         (300)
#define TAPE            (80)

typedef struct {
    uint8_t r[16];
    uint8_t address;
    int tone[3],noise,envelope;                                                     // The counters
    bool high[3],noiseHalf;                                                         // (The noise counts every second one.)
    uint32_t shift;                                                                 // The noise, 17 bits
    int volume;                                                                     // The envelope's, 0-31
    bool up,held;
    int left,right;                                                                 // What it sounds like now,
    int same;                                                                       // for this many counts
} PSG;

static PSG psg;
static bool speaker = false;                                                        // A program is making sync
static bool hasTelevision = false,hasAY = true;                                     // They are heard
static bool tape = false;
static int stereo = STEREO_NONE;
static int16_t queue[QUEUE_SIZE][2];
static uint32_t added = 0,taken = 0;                                                // Ever
static int levels[2];                                                               // Of it all now
static bool isKnown = false;
static int heardTo = 0;                                                             // T-states in this frame
static int countedTo = 0;                                                           // The AY's last count that has been done
static int64_t sums[2];                                                             // Of the sample being made : level x time
static int timeIn = 0;                                                              // Its time so far, T-states x the frequency
static int frequency = 48000;

int AUDGetStereo(void) { return stereo; }
void AUDSetStereo(int how) { stereo = (how < 0 || how >= STEREOS) ? 0 : how;isKnown = false; }

// *******************************************************************************************
//
//                                          The AY
//
// *******************************************************************************************

static const uint8_t volumes[16] = {
    0x00,0x03,0x04,0x06,0x0A,0x0F,0x15,0x22,0x28,0x41,0x5B,0x72,0x90,0xB5,0xD7,0xFF
};

//
//      The counts in half a wave, and so on. 0 is the same as 1.
//
static inline int _Period(int n) { return n < 2 ? 1 : n; }
#define TONE(c)         _Period(psg.r[(c) * 2] | ((psg.r[(c) * 2 + 1] & 15) << 8))
#define NOISE           _Period(psg.r[6] & 31)
#define ENVELOPE        _Period(psg.r[11] | (psg.r[12] << 8))
#define ENDED           (psg.held && (psg.r[13] & 11) != 10)                        // The envelope won't change again.

/**
 * @brief      The envelope's next step.
 */
static void KEEPINRAM(_EnvelopeStep)(void) {
    const int shape = psg.r[13],was = psg.volume;
    if (!psg.held) psg.volume = (was + (psg.up ? 1 : 31)) & 31;
    if ((shape & 8) == 0) {                                                         // Once, and stop at 0
        if (was == (psg.up ? 31 : 1)) psg.held = true;
    } else if (shape & 1) {                                                         // Once, and stay there
        if (was == ((shape & 2) ? (psg.up ? 31 : 0) : (psg.up ? 30 : 1))) psg.held = true;
    } else if (shape & 2) {                                                         // Up and down. The ends are two long.
        if (was == (psg.up ? 30 : 1)) psg.held = true;
        if (was == (psg.up ? 31 : 0)) { psg.held = false;psg.up = !psg.up; }
    }
}

/**
 * @brief      Move a counter on.
 *
 * @return     How many times it got to the end
 */
static inline int _Count(int *count,int period,int counts) {
    const int n = (*count >= period ? period - 1 : *count) + counts;                // (It may just have been made shorter.)
    if (n < period) { *count = n;return 0; }
    const int times = n / period;
    *count = n - times * period;
    return times;
}

static void KEEPINRAM(_Advance)(int counts) {
    for (int c = 0;c < 3;c++) if (_Count(&psg.tone[c],TONE(c),counts) & 1) psg.high[c] = !psg.high[c];
    const int halves = counts + (psg.noiseHalf ? 1 : 0);
    psg.noiseHalf = (halves & 1) != 0;
    int n = _Count(&psg.noise,NOISE,halves >> 1);
    if (n > 0 && psg.shift == 0) { psg.shift = 0x10000;n--; }                       // (As it is after a reset.)
    for (;n >= 15;n -= 15) psg.shift = (psg.shift >> 15) | (((psg.shift ^ (psg.shift >> 2)) & 0x7FFF) << 2);
    if (n > 0) psg.shift = (psg.shift >> n) | (((psg.shift ^ (psg.shift >> 2)) & ((1 << n) - 1)) << (17 - n));
    n = _Count(&psg.envelope,ENVELOPE,counts);
    if (ENDED) return;
    if (n > 128) n = 64 + (n & 63);                                                 // (It repeats every 32 or 64.)
    for (;n > 0;n--) _EnvelopeStep();
}

/**
 * @brief      What it sounds like now, and for how many counts it will be the same.
 */
static void KEEPINRAM(_Listen)(void) {
    int same = MOST_COUNTS,out[3];
    bool noise = false,envelope = false;
    for (int c = 0;c < 3;c++) {
        const int v = psg.r[8 + c],off = psg.r[7] >> c;
        const bool on = (psg.high[c] || (off & 1)) && ((psg.shift & 1) || (off & 8));
        const int level = volumes[(v & 16) ? psg.volume >> 1 : v & 15];
        const bool tone = (off & 1) == 0,tooHigh = tone && (off & 8) && TONE(c) <= HIGHEST;
        out[c] = tooHigh ? level >> 1 : on ? level : 0;
        if ((v & 31) == 0) continue;                                                // Silent, whatever it does
        if (v & 16) envelope = true;
        if ((off & 8) == 0) noise = true;
        if (tone && !tooHigh) { const int left = TONE(c) - psg.tone[c];if (left < same) same = left; }
    }
    if (noise) {
        const int left = (NOISE - psg.noise) * 2 - (psg.noiseHalf ? 1 : 0);
        if (left < same) same = left;
    }
    if (envelope && !ENDED) {
        const int left = ENVELOPE - psg.envelope;
        if (left < same) same = left;
    }
    const int all = out[0] + out[1] + out[2],middle = out[(stereo == STEREO_ACB) ? 2 : 1],side = out[(stereo == STEREO_ACB) ? 1 : 2];
    psg.left = (stereo == STEREO_NONE) ? all : out[0] * 3 / 2 + middle;
    psg.right = (stereo == STEREO_NONE) ? all : side * 3 / 2 + middle;
    psg.same = same < 1 ? 1 : same;
}

/**
 * @brief      Add up what everything sounds like now.
 */
static void KEEPINRAM(_ListenToAll)(void) {
    const int common = (speaker ? SPEAKER : 0) + (tape ? TAPE : 0);
    if (hasAY) _Listen(); else { psg.left = psg.right = 0;psg.same = MOST_COUNTS; }
    levels[0] = psg.left + common;levels[1] = psg.right + common;
    isKnown = true;
}

// *******************************************************************************************
//
//                                          Making samples
//
// *******************************************************************************************

/**
 * @brief      A sample is finished.
 */
static void KEEPINRAM(_AddSample)(int whole) {
    static int average[2] = { 0,0 };                                                // (It is centred on this, slowly.)
    int16_t out[2];
    for (int i = 0;i < 2;i++) {
        const int now = (int)(sums[i] * SCALE / whole);
        average[i] += ((now << 8) - average[i]) >> 11;
        const int centred = now - (average[i] >> 8);
        out[i] = (centred > 32767) ? 32767 : (centred < -32768) ? -32768 : centred;
        sums[i] = 0;
    }
    if (added - __atomic_load_n(&taken,__ATOMIC_ACQUIRE) >= QUEUE_SIZE) return;     // (Full, when faster than real : dropped)
    int16_t *s = queue[added % QUEUE_SIZE];
    s[0] = out[0];s[1] = out[1];
    __atomic_store_n(&added,added + 1,__ATOMIC_RELEASE);
}

/**
 * @brief      The same levels, for some T-states.
 */
static void KEEPINRAM(_Hold)(int time) {
    const int whole = ZX_CLOCK;                                               // Scaled, a sample is a second's T-states.
    int64_t left = (int64_t)time * frequency;
    while (left > 0) {
        const int part = (left < whole - timeIn) ? left : whole - timeIn;
        sums[0] += (int64_t)levels[0] * part;sums[1] += (int64_t)levels[1] * part;
        timeIn += part;left -= part;
        if (timeIn < whole) break;
        timeIn = 0;
        _AddSample(whole);
    }
}

/**
 * @brief      Make the samples up to a time.
 */
static void KEEPINRAM(_HearUntil)(int time) {
    while (heardTo < time) {
        if (!isKnown) _ListenToAll();
        const int change = countedTo + psg.same * COUNT,until = (change < time) ? change : time;
        if (until > heardTo) { _Hold(until - heardTo);heardTo = until; }
        if (until != change) break;
        _Advance(psg.same);countedTo = change;isKnown = false;
    }
}

/**
 * @brief      Something is about to change. The AY is brought up to now as well.
 */
static void KEEPINRAM(_Changing)(int time) {
    _HearUntil(time);
    const int counts = (heardTo - countedTo) / COUNT;
    if (counts > 0) { _Advance(counts);countedTo += counts * COUNT; }
    isKnown = false;
}

// *******************************************************************************************
//
//                                          The machine's side
//
// *******************************************************************************************

void KEEPINRAM(AUDTelevision)(bool on,int time) { if (hasTelevision) { _Changing(time);speaker = on; } }
void AUDSetTelevision(bool on) { hasTelevision = on;speaker = false;isKnown = false; }
bool AUDGetTelevision(void) { return hasTelevision; }
void AUDSetAY(bool on) { hasAY = on;isKnown = false; }
bool AUDGetAY(void) { return hasAY; }
void KEEPINRAM(AUDTape)(bool level,int time) { if (level != tape) { _Changing(time);tape = level; } }
void AUDSelect(uint8_t data) { psg.address = data & 15; }
uint8_t AUDRegister(int n) { return psg.r[n & 15]; }

void KEEPINRAM(AUDWrite)(uint8_t data,int time) {
    static const uint8_t masks[16] = { 0xFF,0x0F,0xFF,0x0F,0xFF,0x0F,0x1F,0xFF,0x1F,0x1F,0x1F,0xFF,0xFF,0x0F,0xFF,0xFF };
    const int n = psg.address;
    data &= masks[n];
    if (psg.r[n] == data && n != 13) return;
    _Changing(time);
    psg.r[n] = data;
    if (n != 13) return;
    psg.envelope = 0;psg.held = false;psg.up = (data & 4) != 0;psg.volume = psg.up ? 0 : 31; // The envelope starts again.
    _EnvelopeStep();
}

uint8_t AUDRead(void) { return psg.r[psg.address]; }

void AUDReset(void) {
    memset(psg.r,0,sizeof(psg.r));
    psg.r[7] = 0xFF;psg.address = 0;speaker = false;tape = false;isKnown = false;
}

void KEEPINRAM(AUDEndFrame)(int length) {
    _HearUntil(length);
    heardTo -= length;countedTo -= length;
}

static int ranOut = 0;                                                              // How often there weren't enough samples

int AUDGetRanOut(void) { return ranOut; }

/**
 * @brief      Give the sound task some samples. If there aren't enough the last goes on, and it waits for a few, so that it isn't
 *             always running out.
 */
void AUDFill(int16_t *to,int frames) {
    static int16_t last[2];
    static bool isWaiting = true;
    uint32_t ready = __atomic_load_n(&added,__ATOMIC_ACQUIRE) - taken;
    if (isWaiting && ready >= (uint32_t)frames + 1024) isWaiting = false;
    for (int i = 0;i < frames;i++) {
        if (!isWaiting && ready == 0) { isWaiting = true;ranOut++; }
        if (!isWaiting) {
            last[0] = queue[taken % QUEUE_SIZE][0];last[1] = queue[taken % QUEUE_SIZE][1];
            __atomic_store_n(&taken,taken + 1,__ATOMIC_RELEASE);
            ready--;
        }
        to[i * 2] = last[0];to[i * 2 + 1] = last[1];
    }
}

bool AUDInitialise(int sampleRate) {
    if (sampleRate > 0) frequency = sampleRate;
    return true;
}
