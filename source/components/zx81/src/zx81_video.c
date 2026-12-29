// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_video.c
//      Purpose :   The picture : what the ULA reads, and when, and drawing it.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      This is a television. It is sent dots and sync, and works out where on the screen they are.
//
//      A line starts when sync does, if the last one started nearly a line ago. Sync that comes sooner is only black. If none comes, the
//      television starts one itself. If two come too soon, a line apart, then it is the television that is out of step, and it starts
//      its line with the second. Sync that is long, at least two lines, sends it back to the top when it ends, if it has shown most
//      of a screen by then. With no such sync it goes back by itself, a little late, so the picture rolls.
//
//      Sync is black, as are dots. SAVE and LOAD make their stripes by it.
//
//      When the frame has ended the lines that are different from the last one's go in a queue, for a task on core 1. The PC does it at
//      once. (The queue is from sam-coupe's sam_video.c.) There are three frame buffers, so the task keeps the newest of each line, and
//      which each buffer has. At the end of a frame it draws those that the buffer hasn't got, and has it shown.
//
//      The display has 352 of a line's dots, 48 of them beside the picture on each side, and 240 lines, all three times the size.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "zx81_module.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define SCALE           (3)
#define DOT             (SCALE * DSP_BYTES_PER_PIXEL)                               // Bytes across the display
#define LEFT            ((DSP_WIDTH - VID_CELLS * 8 * SCALE) / 2 * DSP_BYTES_PER_PIXEL)
#define LINE_DOTS       (2)                                                         // In a T-state
#define FIRST_DOT       (58 * LINE_DOTS - 48)                                       // The display's left, from where the line's sync starts
#define TOP_50HZ        (32)                                                        // and its first line, from the end of the frame's sync
#define TOP_60HZ        (8)
#define NEW_LINE        (180)                                                       // T-states since the last line started, for sync to start another,
#define NO_SYNC         (ZX_LINE + 25)                                              // and for it to start without
#define NEAR            (8)                                                         // Syncs this near to a line apart are a line apart
#define FRAME_SYNC      (2 * ZX_LINE)                                               // The shortest that sends it back to the top,
#define SCREEN_LINES    (200)                                                       // after this many lines
#define MOST_50HZ       (340)                                                       // It goes back without any
#define MOST_60HZ       (290)

typedef struct {
    uint8_t line;
    uint8_t dots[VID_CELLS];
} ZXLINE;

static bool isDrawn = false;                                                        // This frame is
static volatile bool redraw = true;                                                 // All of it
static bool isInverse = false,wasInverse = false;                                   // White on black
static uint8_t (*picture)[VID_CELLS];                                               // This frame, so far
static ZXLINE *seen;                                                                // What was last queued
static int lineStart = 0,line = 0;                                                  // Where the television is : when its line started, and which it is
static bool isSync = false;                                                         // It is being sent some,
static int syncStart = 0,blackTo = 0;                                               // since this. What has been drawn of it

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
}

// *******************************************************************************************
//
//                                        The television
//
// *******************************************************************************************

int VIDLine(void) { return line; }
void VIDSetInverse(bool on) { isInverse = on;redraw = true; }
bool VIDGetInverse(void) { return isInverse; }

static inline int _Top(void) { return ZXIs60Hz() ? TOP_60HZ : TOP_50HZ; }

/**
 * @brief      Bring it up to a time. It starts any lines that should have been started for it.
 */
static inline void _LinesTo(int time) { while (time - lineStart >= NO_SYNC) { lineStart += ZX_LINE;line++; } }

/**
 * @brief      The line that it is on, or NULL if it isn't on the display.
 */
static inline uint8_t *_Row(void) {
    const int y = line - _Top();
    return (isDrawn && y >= 0 && y < VID_LINES) ? picture[y] : NULL;
}

void KEEPINRAM(VIDDots)(uint8_t dots,int time) {
    _LinesTo(time);
    uint8_t *row = _Row();
    const int x = (time - lineStart) * LINE_DOTS - FIRST_DOT;
    if (row == NULL || dots == 0 || x <= -8 || x >= VID_CELLS * 8) return;
    const int cell = (x + 8) / 8 - 1,over = x & 7;
    if (cell >= 0) row[cell] |= dots >> over;
    if (over != 0 && cell + 1 < VID_CELLS) row[cell + 1] |= dots << (8 - over);
}

/**
 * @brief      Sync has been there up to now : it is black.
 */
static void KEEPINRAM(_Black)(int time) {
    while (blackTo < time) {
        _LinesTo(blackTo);
        const int end = (time < lineStart + NO_SYNC) ? time : lineStart + NO_SYNC;
        uint8_t *row = _Row();
        int from = (blackTo - lineStart) * LINE_DOTS - FIRST_DOT,to = (end - lineStart) * LINE_DOTS - FIRST_DOT;
        if (from < 0) from = 0;
        if (to > VID_CELLS * 8) to = VID_CELLS * 8;
        for (int x = from;row != NULL && x < to;x++) row[x >> 3] |= 0x80 >> (x & 7);
        blackTo = end;
    }
}

/**
 * @brief      Sync starts or stops.
 *
 * @return     true if it is the end of a frame.
 */
bool KEEPINRAM(VIDSync)(bool on,int time) {
    if (on) {
        _LinesTo(time);
        const int since = time - syncStart;
        if (time - lineStart >= NEW_LINE) { lineStart = time;line++; }
        else if (since > ZX_LINE - NEAR && since < ZX_LINE + NEAR) lineStart = time;
        isSync = true;syncStart = blackTo = time;
        return false;
    }
    isSync = false;
    _Black(time);
    if (time - syncStart < FRAME_SYNC || line < SCREEN_LINES) return false;
    lineStart = time - ZX_LINE;                                                     // The first sync after this starts a line.
    return true;
}

bool KEEPINRAM(VIDIsOver)(int time) {
    _LinesTo(time);
    return line >= (ZXIs60Hz() ? MOST_60HZ : MOST_50HZ);
}

// *******************************************************************************************
//
//                                          A line
//
// *******************************************************************************************

static uint8_t shapes[2][16][DOT * 4];                                              // Four dots of each value, on white and on black

static void _MakeShapes(void) {
    for (int inverse = 0;inverse < 2;inverse++) for (int bits = 0;bits < 16;bits++)
        for (int i = 0;i < 4 * SCALE;i++) memset(&shapes[inverse][bits][i * DSP_BYTES_PER_PIXEL],((bits >> (3 - i / SCALE)) & 1) != inverse ? 0 : 0xFF,DSP_BYTES_PER_PIXEL);
}

static void KEEPINRAM(_Draw)(const ZXLINE *l) {
    uint8_t *buffer = DSPRowBuffer(),*to = buffer + LEFT;
    const uint8_t (*shape)[DOT * 4] = shapes[isInverse];
    for (int x = 0;x < VID_CELLS;x++,to += DOT * 8) { memcpy(to,shape[l->dots[x] >> 4],DOT * 4);memcpy(to + DOT * 4,shape[l->dots[x] & 15],DOT * 4); }
    DSPRowOutput(buffer,LEFT,to - buffer - LEFT,l->line * SCALE,SCALE);
}

#define THE_END         (0xFF)                                                      // As a line : the frame has been queued

static ZXLINE *newest;                                                              // Of each line,
static uint32_t changes[VID_LINES];                                                 // how often it has changed,
static uint32_t has[DSP_BUFFERS][VID_LINES];                                        // and what that was when it was drawn in each

static void KEEPINRAM(_Do)(const ZXLINE *l) {
    if (l->line != THE_END) { memcpy(&newest[l->line],l,sizeof(ZXLINE));changes[l->line]++;return; }
    uint32_t *drawn = has[DSPStartFrame()];
    for (int y = 0;y < VID_LINES;y++) if (drawn[y] != changes[y]) { _Draw(&newest[y]);drawn[y] = changes[y]; }
    DSPShowFrame();
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
static ZXLINE *_NextJob(void) { static ZXLINE job;return &job; }
static void _SendJob(const ZXLINE *l) { _Do(l); }
static void _Wake(void) { }
bool VIDReady(void) { return true; }
void VIDFlush(void) { }

#else

#define JOBS            (512)                                                       // More than a frame, and a power of 2
#define MOST_LEFT       (32)                                                        // Of the last frame, for another to be drawn
#define WAKE_AT         (8)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static ZXLINE *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

/**
 * @return     Room for a line, once there is some
 */
static ZXLINE *KEEPINRAM(_NextJob)(void) {
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    return &jobs[added % JOBS];
}

static void KEEPINRAM(_SendJob)(const ZXLINE *l) {
    SET(added,added + 1);
    if (added - GET(taken) >= WAKE_AT) _Wake();
}

bool KEEPINRAM(VIDReady)(void) { return added - GET(taken) < MOST_LEFT && !DSPIsWaiting(); }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (GET(taken) != added) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(ZXLINE));
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

// *******************************************************************************************
//
//                                          A frame
//
// *******************************************************************************************

bool VIDInitialise(void) {
    picture = _Allocate(VID_LINES * VID_CELLS);seen = _Allocate(VID_LINES * sizeof(ZXLINE));newest = _Allocate(VID_LINES * sizeof(ZXLINE));
    _MakeShapes();
    return picture != NULL && seen != NULL && newest != NULL && _QueueInitialise();
}

void VIDRedraw(void) { redraw = true; }

void KEEPINRAM(VIDStartFrame)(bool draw) {
    isDrawn = draw;
    if (draw) memset(picture,0,VID_LINES * VID_CELLS);
}

/**
 * @brief      It is back at the top. Queue the lines that have changed.
 */
void KEEPINRAM(VIDEndFrame)(int length) {
    line = 0;lineStart -= length;syncStart -= length;blackTo -= length;
    if (!isDrawn) return;
    const bool all = redraw;
    redraw = false;
    for (int y = 0;y < VID_LINES;y++) {
        ZXLINE *l = _NextJob();
        l->line = y;
        memcpy(l->dots,picture[y],VID_CELLS);
        if (!all && memcmp(l,&seen[y],sizeof(ZXLINE)) == 0) continue;
        memcpy(&seen[y],l,sizeof(ZXLINE));
        _SendJob(l);
    }
    ZXLINE *end = _NextJob();
    end->line = THE_END;
    _SendJob(end);
    _Wake();
}

// *******************************************************************************************
//
//                                     The picture as text
//
// *******************************************************************************************

/**
 * @brief      One of its characters. Inverse ones are the same, its graphics are '#', and the pound sign is '&'.
 */
char VIDCharacter(uint8_t code) {
    static const char characters[65] = " ##########\"&$:?()><=+-*/;,.0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const char c = characters[code & 0x3F];
    return (code & 0x40) ? '.' : (code == 0x80) ? '#' : c;
}

/**
 * @brief      What a row says, from its display file. (High resolution hasn't one.)
 */
void VIDText(int row,char *text) {
    uint16_t a = ZXPeek(0x400C) | (ZXPeek(0x400D) << 8);
    memset(text,' ',VID_COLUMNS);text[VID_COLUMNS] = '\0';
    if (ZXPeek(a) != 0x76) return;
    for (int i = 0;i < row;i++) { int n = 0;do { a++;n++; } while (ZXPeek(a) != 0x76 && n <= VID_COLUMNS); }
    for (int i = 0;i < VID_COLUMNS && ZXPeek(++a) != 0x76;i++) text[i] = VIDCharacter(ZXPeek(a));
}
