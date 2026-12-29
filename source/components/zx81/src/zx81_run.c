// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_run.c
//      Purpose :   When each frame is run : the speed, pausing, and keeping in step with the display.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdlib.h>
#include "storage_module.h"
#include "common_module.h"
#include "sound_module.h"
#include "display_module.h"
#include "zx81_module.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define TURBO_PERCENT   (95)                                                        // Of a frame, for turbo. The rest is USB and so on
#define SEEN_US         (16000)                                                     // Faster than real : drawn this often,
#define LATE_US         (40000)                                                     // and when late, this often

static int wanted = 1;
static bool isFastLoad = true;
static bool isHurrying = false;                                                     // A program is being started
static bool paused = false,drawNext = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static uint64_t startTime = 0;                                                      // The next is due at the start,
static int64_t startClock = 0;                                                      // and as long after as the machine's clock is after this
static ZXSTATISTICS statistics;

/**
 * @brief      Keep in step with the display, if its frames are as long as the machine's (or nearly) : each is begun a
 *             little before the display gets to it. Drawing is quicker than that is shown, and later than the one
 *             before, so a picture is never seen half drawn.
 */
#define BEFORE_US       (1800)                                                      // Before the display's sync
#define NEARLY_US       (100)                                                       // How different they can be
#define NUDGE_US        (100)                                                       // The most a frame is moved

static void _KeepInStep(uint64_t due,uint32_t frameTime) {
    uint64_t sync;
    uint32_t period;
    statistics.outOfStep = -1;
    if (wanted != 1 || !DSPGetSync(&sync,&period) || abs((int)period - (int)frameTime) > NEARLY_US) return;
    int late = (int)((int64_t)(due - sync) % (int)period) + BEFORE_US;              // How long after the ideal time
    late %= (int)period;
    if (late > (int)period / 2) late -= period;
    if (late < -(int)period / 2) late += period;
    statistics.outOfStep = abs(late);
    int move = -late / 8;
    if (move > NUDGE_US) move = NUDGE_US;
    if (move < -NUDGE_US) move = -NUDGE_US;
    if (move == 0) move = -late;
    startTime += move;
}

static void _StartAgain(void) { startTime = COMClockMicroseconds();startClock = ZXNow(); }

void ZXSetSpeed(int times) {
    wanted = (times < 0) ? 0 : (times > ZX_MAX_SPEED) ? ZX_MAX_SPEED : times;
    _StartAgain();
}
int ZXGetSpeed(void) { return wanted; }
void ZXSetFastLoad(bool on) { isFastLoad = on; }
bool ZXGetFastLoad(void) { return isFastLoad; }
static bool _IsLoading(void) { return TAPIsMoving(); }
void ZXSetHurry(bool on) { isHurrying = on; }
bool ZXIsFlatOut(void) { return wanted == 0 || (isFastLoad && (isHurrying || _IsLoading())); }

void ZXPause(bool on) { paused = on;framesLeft = 0;_StartAgain(); }
bool ZXIsPaused(void) { return paused; }
void ZXRunFrames(uint32_t frames) { ZXPause(true);framesLeft = frames; }
uint32_t ZXFramesLeft(void) { return framesLeft; }
void ZXDrawNextFrame(void) { drawNext = true;VIDRedraw(); }
ZXSTATISTICS *KEEPINRAM(ZXGetStatistics)(void) { return &statistics; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 */
bool ZXUpdate(void) {
    static uint64_t lastDrawn = 0;
    static uint64_t left = 0;                                                       // When this was last left
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    const uint32_t frameTime = ZXFrameTime();
    if (left != 0 && (int)(now - left) > statistics.elsewhere) statistics.elsewhere = now - left;
    left = now;
    bool draw = true;
    const int speed = ZXIsFlatOut() ? 0 : wanted;
    static int was = 1;
    if (speed != was) { was = speed;_StartAgain(); }
    if (speed != 0) {
        uint64_t due = startTime + (ZXNow() - startClock) * 1000000 / ZX_CLOCK / speed;
        if (now < due) return false;
        if (now - due > frameTime * 10) { _StartAgain();due = now; }                // Far too late : start again from here.
        _KeepInStep(due,frameTime);
        draw = now - due < frameTime || now - lastDrawn >= LATE_US;
    }
    if (!draw) statistics.late++;
    if (speed != 1) draw = now - lastDrawn >= SEEN_US;
    if (draw && !VIDReady()) { draw = false;statistics.notReady++; }                // The machine never waits for the picture.
    if (drawNext || framesLeft == 1) { drawNext = false;draw = true; }                // (The last one of a "run" is what a picture shows.)
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;                                                 // Don't draw over its screen.
    const bool isShowing = DBGIsShowing();
    if (isShowing) draw = false; else if (wasShowing) VIDRedraw();
    wasShowing = isShowing;
    #endif
    if (draw) { lastDrawn = now;statistics.drawn++; }
    ZXRunFrame(draw);
    if (_IsLoading()) STGLoading();                                                  // Flash the LED
    statistics.frames++;
    const int taken = COMClockMicroseconds() - now;
    statistics.busy += taken;
    if (taken > statistics.longest) statistics.longest = taken;
    if (speed != 0 && taken > (int)frameTime / speed) statistics.over++;
    left = now + taken;
    if (speed != 0) ZXAdjustTurbo(taken,(int)frameTime / speed * TURBO_PERCENT / 100);
    if (framesLeft != 0) framesLeft--;
    return true;
}
