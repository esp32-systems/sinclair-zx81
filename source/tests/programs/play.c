// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      play.c
//      Purpose :   Gets into a program by itself, plays it with keys at random, and looks for proof that it answers them.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      play <directory> <file in it> <pictures> [-ram <n>] [-chars <n>] [-top <page>] [-seed <n>] [-frames <n>] [-keys <keys>] [-first <text>] [-type <text>] [-plain 1] [-late 1]
//
//      The machine's own parts are linked in, without a window or any time, so it goes as fast as it can, and does the same thing each
//      time for the same seed, which is made from the file's name. play.py runs this for a whole directory of programs.
//
//      It sees the machine as a person does, but for two things : what BASIC is doing is known from its system variables, and the keys
//      that a program looks for are found in its listing, as well as in what it says on the screen.
//
//          BASIC has stopped       CONT, GOTO 1 or a likelier line, RUN, or RAND USR 16514 if there is machine code that nothing calls
//          INPUT                   An answer that suits the question : Y or N, a number, a name, a direction
//          Anything else           Keys at random, held for different times, and sometimes two. The keys that were found come up more
//
//      The proof : now and then the machine is copied, by fork(). In each copy one key is held, or none, for two seconds from the same
//      moment, and the pictures are compared. If two keys make different small changes, and they go on changing, it is taken to be
//      play. That can be wrong both ways, so somebody has to look at the pictures.
//
//      <pictures> gets six pictures, each 44 x 240 bytes with a bit for each dot : soon after the start, half way, the end, and then
//      the same moment with nothing held, one key, and another. What it found goes to stdout, as lines of a name and a value.
//
//      -top raises RAMTOP to that page before LOAD, for programs that need more than 16K. -keys are the only ones to press. -first is
//      pressed before any others, with \n for NEWLINE and ~ to wait a second. -type is typed before that, as the emulator's -type is : it is
//      for changing a program that says it must be. With -plain nothing is compared, so it is quicker. -late keeps the pictures of the
//      last proof, not the first, for a game whose menu looked like play.
//

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "common_module.h"
#include "zx81_module.h"
#include "input.h"
#include "keyboard_module.h"
#include "hid_module.h"
#include "display_module.h"
#include "storage_module.h"
#include "usb_keycodes.h"

#define LINE_BYTES      (VID_CELLS)
#define PICTURE         (VID_LINES * LINE_BYTES)
#define CELLS           (VID_CELLS * VID_LINES / 8)
#define MOST_TRIED      (18)                                                        // Keys held in turn, to compare
#define LOOKS           (4)                                                         // at so many moments,
#define LOOK_FRAMES     (30)                                                        // so far apart
#define SMALL           (260)                                                       // Cells that can be different, for it not to be another screen
#define SCREENS         (4000)                                                      // Remembered

// *******************************************************************************************
//
//                              What the machine needs from elsewhere
//
// *******************************************************************************************

static const char *directory;                                                       // The "SD card"
static uint8_t dots[PICTURE];                                                       // What the display shows
static uint8_t row[DSP_WIDTH * DSP_BYTES_PER_PIXEL + 64];

uint64_t COMClockMicroseconds(void) { static uint64_t now = 0;return now += 20000; }
void COMPrint(char *format,...) { }
bool MENKey(uint8_t code) { return false; }
void KBDSetKeyHandler(KBDKEYHANDLER handler) { }
HIDGAMEPAD *HIDReadGamepad(uint32_t player) { return NULL; }
bool DSPGetSync(uint64_t *at,uint32_t *period) { return false; }
int DSPStartFrame(void) { return 0; }
void DSPShowFrame(void) { }
bool DSPIsWaiting(void) { return false; }
uint8_t *DSPRowBuffer(void) { return row; }
void DSPRowOutput(uint8_t *from,int x,int width,int y,int rows) {
    for (int i = 0;i < LINE_BYTES * 8;i++) {
        uint8_t *to = &dots[y / rows * LINE_BYTES + i / 8];
        const uint8_t bit = 0x80 >> (i & 7);
        if (from[x + i * width / (LINE_BYTES * 8)] == 0) *to |= bit; else *to &= ~bit;
    }
}
bool STGIsAvailable(void) { return true; }
void STGLoading(void) { }

static FILE *files[8];
static void _Path(const char *name,char *path,int size) { snprintf(path,size,"%s/%s",directory,(name[0] == '/') ? name + 1 : name); }
int32_t FSOpenMode(char *name,int mode) {
    char path[1000];
    _Path(name,path,sizeof(path));
    for (int i = 0;i < 8;i++) if (files[i] == NULL) { files[i] = fopen(path,(mode & FSMODE_WRITE) ? "wb" : "rb");return (files[i] == NULL) ? -1 : i; }
    return -1;
}
int32_t FSRead(int32_t h,void *data,uint32_t size) { return fread(data,1,size,files[h]); }
int32_t FSWrite(int32_t h,void *data,uint32_t size) { return fwrite(data,1,size,files[h]); }
int32_t FSClose(int32_t h) { fclose(files[h]);files[h] = NULL;return 0; }
int32_t FSSize(int32_t h) { struct stat s;return fstat(fileno(files[h]),&s) ? -1 : s.st_size; }
int32_t FSStatus(char *name,FSOBJECTINFO *info) {
    char path[1000];
    struct stat s;
    _Path(name,path,sizeof(path));
    if (stat(path,&s) != 0) return -1;
    info->isDirectory = S_ISDIR(s.st_mode);info->size = s.st_size;
    return 0;
}
bool ROMLoad(const char *machine,ROMFILE *roms,void (*idle)(void)) {
    for (;roms->name != NULL;roms++) {
        char path[1000];
        snprintf(path,sizeof(path),"%s/%s",ROM_DIRECTORY,roms->name);
        FILE *f = fopen(path,"rb");
        if (f == NULL) continue;
        roms->data = malloc(roms->size);
        if (fread(roms->data,1,roms->size,f) != roms->size) { free(roms->data);roms->data = NULL; }
        fclose(f);
    }
    return true;
}

// *******************************************************************************************
//
//                                     The machine, as it is now
//
// *******************************************************************************************

static uint32_t seed = 1;
static int frames = 0;                                                              // So far
static bool isCopy = false;                                                         // One that only tries a key
static int wildFrames = 0,restarts = 0,lowI = 0;                                     // What may be a crash. I pointed at 2000-3FFF
static uint8_t lowest = 0xFF,highest = 0;                                           // Those I
static char text[VID_ROWS][VID_COLUMNS + 1];

static int _Random(int n) { seed ^= seed << 13;seed ^= seed >> 17;seed ^= seed << 5;return seed % n; }

static void _Frame(bool draw) {
    static int16_t samples[1000 * 2];
    INPUpdate();ZXRunFrame(draw);INPFrame();
    AUDFill(samples,960);
    frames++;
    if (z80.sp.w < 0x4000) wildFrames++;
    if (z80.i >= 0x20 && z80.i < 0x40) { lowI++;if (z80.i < lowest) lowest = z80.i;if (z80.i > highest) highest = z80.i; }
}
static void _Run(int n) { while (n-- > 0) _Frame(n == 0); }

static uint16_t _Word(uint16_t a) { return ZXPeek(a) | (ZXPeek(a + 1) << 8); }
static bool _IsInput(void) { return KEYIsWanted() && (ZXPeek(0x402D) & 0x20); }
static bool _IsCommand(void) { return KEYIsWanted() && !(ZXPeek(0x402D) & 0x20); }
static bool _IsEmpty(void) { return ZXPeek(0x407D) == 0x76; }                       // There is no program : the display file is where it would be
static bool _IsNumber(void) {                                                       // INPUT's : a string has quotes round it
    for (uint16_t a = _Word(0x4014),n = 0;n < 40 && ZXPeek(a) != 0x76;a++,n++) if (ZXPeek(a) == 0x0B) return false;
    return true;
}
static int _LineLength(void) {
    int n = 0;
    for (uint16_t a = _Word(0x4014);n < 60 && ZXPeek(a) != 0x76;a++) n += ZXPeek(a) != 0x7F && ZXPeek(a) != 0x0B;
    return n;
}

static void _Look(void) { for (int y = 0;y < VID_ROWS;y++) VIDText(y,text[y]); }
static bool _Says(const char *what) {
    for (int y = 0;y < VID_ROWS;y++) if (strstr(text[y],what) != NULL) return true;
    return false;
}

static uint32_t _Hash(const void *data,int size) {
    uint32_t h = 2166136261u;
    for (int i = 0;i < size;i++) h = (h ^ ((const uint8_t *)data)[i]) * 16777619u;
    return h;
}

// *******************************************************************************************
//
//                                              Keys
//
// *******************************************************************************************

//      A key is its character, or one of these.
#define NEWLINE         ('\n')
#define SHIFT           ('^')

static int weights[128];                                                            // How likely each is
static bool isPlain = false;                                                        // -plain : nothing is compared
static bool isLate = false;                                                         // -late : keep the last that was as good, not the first
static const char *only = NULL;                                                     // -keys
static char pressed[128];                                                           // Those that were found, and did something

static uint8_t _Code(int key) {
    if (key == NEWLINE) return KEY_ENTER;
    if (key == SHIFT) return KEY_LEFTSHIFT;
    if (key == ' ') return KEY_SPACE;
    if (key == '.') return KEY_DOT;
    if (key == '0') return KEY_0;
    if (key >= '1' && key <= '9') return KEY_1 + key - '1';
    return KEY_A + tolower(key) - 'a';
}
static bool _IsKey(int c) { return c == NEWLINE || c == ' ' || c == '.' || (c < 128 && isalnum(c)); }
static void _Weigh(int key,int weight) {
    if (key > 0 && key < 128 && _IsKey(key)) { key = tolower(key);if (weights[key] < weight) weights[key] = weight; }
}

/**
 * @brief      The keys that the listing looks for : INKEY$="A", A$="A", CODE INKEY$=38 and the like.
 */
static void _KeysInListing(void) {
    const uint16_t end = _Word(0x400C);
    for (uint16_t a = 0x407D;a + 12 < end;a++) {
        const uint8_t b = ZXPeek(a),next = ZXPeek(a + 1);
        const bool isInkey = b == 0x41;
        if (!isInkey && !(b >= 0x26 && b <= 0x3F && next == 0x0D)) continue;
        a += isInkey ? 0 : 1;
        uint8_t c = ZXPeek(a + 1);
        if (c != 0x14 && c != 0xDD) continue;                                       // = and <>
        if (ZXPeek(a + 2) == 0x0B && ZXPeek(a + 4) == 0x0B) _Weigh(VIDCharacter(ZXPeek(a + 3)),isInkey ? 12 : 5);
        else if (isInkey && ZXPeek(a + 2) >= 0x1C && ZXPeek(a + 2) <= 0x25 && ZXPeek(a + 3) >= 0x1C && ZXPeek(a + 3) <= 0x25) {
            const int code = (ZXPeek(a + 2) - 0x1C) * 10 + ZXPeek(a + 3) - 0x1C;
            if (code >= 28 && code <= 63) _Weigh(VIDCharacter(code),12);
            if (code == 18) _Weigh(NEWLINE,8);
        }
    }
}

/**
 * @brief      A letter that is white on black at the start of a word that isn't, as in a menu.
 */
static void _KeysInverse(void) {
    const uint16_t from = _Word(0x400C),to = _Word(0x4010);
    for (uint16_t a = from;a < to && a - from < 33 * 25;a++) {
        const uint8_t before = ZXPeek(a - 1),b = ZXPeek(a),next = ZXPeek(a + 1);
        if ((b & 0xC0) == 0x80 && (b & 0x3F) >= 0x1C && !(before & 0x80) && !(next & 0x80)) _Weigh(VIDCharacter(b & 0x3F),6);
    }
}

/**
 * @brief      The keys that the screen talks about : a character by itself, in a line that says what it does.
 */
static void _KeysOnScreen(void) {
    static const char *const words[] = { "LEFT","RIGHT","UP","DOWN","FIRE","JUMP","KEY","PRESS","LINKS","RECHTS","OMHOOG","OMLAAG","OBEN","UNTEN","HOCH","RUNTER","AUF",
        "FEUER","VUUR","TOETS","TASTE","START","THRUST","MOVE","ROTATE","TURN","SHOOT","LASER","BOMB","CLIMB","PLAY","GAME","SPEEL","SPIEL","IZQ","DER","ARRIBA","ABAJO","GAUCHE","DROITE","HAUT","BAS",NULL };
    for (int y = 0;y < VID_ROWS;y++) {
        const char *t = text[y];
        bool isAbout = false;
        for (int i = 0;words[i] != NULL && !isAbout;i++) isAbout = strstr(t,words[i]) != NULL;
        for (int x = 0;x < VID_COLUMNS;x++) {
            const bool isAlone = isalnum((unsigned char)t[x]) && (x == 0 || !isalnum((unsigned char)t[x - 1])) && !isalnum((unsigned char)t[x + 1]);
            if (isAlone && (isAbout || (x > 0 && t[x - 1] == '"' && t[x + 1] == '"') || t[x + 1] == '=')) _Weigh(t[x],6);
        }
        if (strstr(t,"SPACE") != NULL) _Weigh(' ',4);
        if (strstr(t,"NEWLINE") != NULL || strstr(t,"N/L") != NULL || strstr(t,"ENTER") != NULL) _Weigh(NEWLINE,6);
    }
}

static int _AnyKey(void) {
    if (only != NULL) { const char k = only[_Random(strlen(only))];return (k == '_') ? ' ' : (k == '/') ? NEWLINE : k; }
    int all = 0;
    for (int i = 0;i < 128;i++) all += weights[i];
    int n = _Random(all);
    for (int i = 0;i < 128;i++) if ((n -= weights[i]) < 0) return i;
    return NEWLINE;
}

static void _Hold(int key,int other,int time) {
    if (other == key) other = 0;
    KEYChanged(_Code(key),true);
    if (other != 0) KEYChanged(_Code(other),true);
    _Run(time);
    KEYChanged(_Code(key),false);
    if (other != 0) KEYChanged(_Code(other),false);
}

static void _TypeOut(const char *line) {                                            // With RUBOUT first, if anything is there
    for (int n = _LineLength();n > 0 && KEYIsWanted();n--) { _Hold(SHIFT,'0',4);_Run(5); }
    INPTypeWhenReady(line);
    for (int i = 0;i < 1500 && INPIsTyping();i++) _Frame(false);
    _Run(20);
}

// *******************************************************************************************
//
//                                     Is it answering ?
//
// *******************************************************************************************

typedef struct {
    uint8_t shots[MOST_TRIED + 1][LOOKS][PICTURE];                                  // The first is with nothing held
    bool isStopped[MOST_TRIED + 1];                                                 // BASIC had it by the end
} TRIES;
static TRIES *tries;                                                                // Shared with the copies

static uint8_t kept[6][PICTURE];                                                    // The pictures that are written
static int best = 0,finds = 0,checks = 0,answering = 0;                             // How sure it is, how often it was, and how often any key did anything
static char bestKeys[3] = "";
static int bestAt = 0;

static void _Try(int n,int key) {
    fflush(stdout);
    const int child = fork();
    if (child == 0) {
        isCopy = true;
        if (key != 0) KEYChanged(_Code(key),true);
        for (int i = 0;i < LOOKS;i++) { _Run(LOOK_FRAMES);memcpy(tries->shots[n][i],dots,PICTURE); }
        tries->isStopped[n] = KEYIsWanted();
        _exit(0);
    }
    int status = 0;
    if (child > 0) waitpid(child,&status,0);
    if (child < 0 || status != 0) { printf("fault\ta copy with %c held ended with %X\n",(key < 32) ? '/' : key,status);exit(3); }
}

/**
 * @brief      Which cells differ between two pictures.
 */
static int _Differ(const uint8_t *a,const uint8_t *b,uint8_t *which) {
    int count = 0;
    for (int c = 0;c < CELLS;c++) {
        const int at = c / VID_CELLS * 8 * LINE_BYTES + c % VID_CELLS;
        bool same = true;
        for (int y = 0;y < 8;y++) same &= a[at + y * LINE_BYTES] == b[at + y * LINE_BYTES];
        which[c] = !same;count += !same;
    }
    return count;
}

/**
 * @brief      Hold each of the likely keys in turn, from now, and see what that does.
 */
static void _Check(void) {
    static uint8_t which[MOST_TRIED + 1][LOOKS][CELLS];
    int keys[MOST_TRIED + 1],count = 0,counts[MOST_TRIED + 1][LOOKS];
    bool isUsed[128] = { false },isMoving[MOST_TRIED + 1] = { false };
    static const char usual[] = "58670\nopqazxm1";
    keys[count++] = 0;
    if (only != NULL) { for (int i = 0;only[i] != '\0' && count <= MOST_TRIED;i++) keys[count++] = (only[i] == '_') ? ' ' : (only[i] == '/') ? NEWLINE : only[i]; }
    else {
        for (int weight = 20;weight > 1;weight--) for (int k = 0;k < 128 && count <= MOST_TRIED - 5;k++) if (weights[k] == weight && !isUsed[k]) { isUsed[k] = true;keys[count++] = k; }
        for (const char *p = usual;*p != '\0' && count <= MOST_TRIED;p++) if (!isUsed[(int)*p]) { isUsed[(int)*p] = true;keys[count++] = *p; }
    }
    for (int i = 0;i < count;i++) _Try(i,keys[i]);
    checks++;
    int did = 0,first = 0,second = 0,score = 0;
    for (int i = 1;i < count;i++) {
        for (int j = 0;j < LOOKS;j++) counts[i][j] = _Differ(tries->shots[0][j],tries->shots[i][j],which[i][j]);
        if (counts[i][LOOKS - 1] > 0 || counts[i][LOOKS - 2] > 0) did++;
        if (tries->isStopped[i] || tries->isStopped[0]) continue;
        const bool isSmall = counts[i][LOOKS - 1] > 0 && counts[i][LOOKS - 1] <= SMALL && counts[i][1] > 0 && counts[i][1] <= SMALL;
        bool goesOn = false;                                                        // What is different has changed since
        for (int j = 2;j < LOOKS;j++) for (int c = 0;c < CELLS && !goesOn;c++) if (which[i][j][c]) {
            const int at = c / VID_CELLS * 8 * LINE_BYTES + c % VID_CELLS;
            for (int y = 0;y < 8;y++) goesOn |= tries->shots[i][j][at + y * LINE_BYTES] != tries->shots[i][j - 1][at + y * LINE_BYTES];
        }
        isMoving[i] = isSmall && goesOn;
        if (isMoving[i]) { _Weigh(keys[i],10);pressed[keys[i]] = 1; }
    }
    if (did > 0) answering++;
    for (int i = 1;i < count;i++) if (isMoving[i]) {
        if (score < 1) { score = 1;first = second = i; }
        for (int j = i + 1;j < count && score < 3;j++) if (isMoving[j]) {
            uint8_t apart[CELLS];
            if (_Differ(tries->shots[i][LOOKS - 1],tries->shots[j][LOOKS - 1],apart) > 0 && _Differ(tries->shots[i][1],tries->shots[j][1],apart) > 0) { score = 3;first = i;second = j; }
        }
    }
    if (score == 0) {                                                               // What there is, to look at
        for (int i = 1;i < count;i++) if (counts[i][LOOKS - 1] > 0) { if (first == 0) first = i;second = i; }
    }
    if (score >= 2) finds++;
    if (score > best || (isLate && score == 3) || (bestAt == 0 && first != 0)) {
        best = score;bestAt = frames;
        memcpy(kept[3],tries->shots[0][LOOKS - 1],PICTURE);
        memcpy(kept[4],tries->shots[first][LOOKS - 1],PICTURE);
        memcpy(kept[5],tries->shots[second][LOOKS - 1],PICTURE);
        for (int i = 0;i < 2;i++) { const int k = keys[i ? second : first];bestKeys[i] = (k == NEWLINE) ? '/' : (k == ' ') ? '_' : (k == 0) ? '-' : k; }
    }
}

// *******************************************************************************************
//
//                                         Getting on with it
//
// *******************************************************************************************

static int stops = 0,quickStops = 0,lastStop = 0,answers = 0,givenUp = 0;
static char reports[200] = "";
static uint32_t seen[SCREENS];                                                      // Screens there have been after an answer, or that were still
static int seenCount = 0;
static bool hasCode = false,callsCode = false;                                      // A REM with machine code, and a USR
static int starts[4],startCount = 0,startsTried = 0;                                // Lines that may be where it starts, if 1 isn't

/**
 * @brief      A program may begin with its subroutines, or the line that saves it. So it may start after a SAVE or a RETURN.
 */
static void _FindStarts(void) {
    for (int token = 0xF8;token <= 0xFE;token += 6) {
        bool wasIt = false;
        int lines = 0;
        for (uint16_t a = 0x407D;a + 5 < _Word(0x400C) && lines < 400;lines++) {
            const int number = (ZXPeek(a) << 8) | ZXPeek(a + 1);
            if (wasIt && startCount < 4 && number < 10000) starts[startCount++] = number;
            wasIt = ZXPeek(a + 4) == token;
            if (token == 0xFE && lines > 30) break;
            a += 4 + _Word(a + 2);
        }
    }
}

static void _Remember(void) {
    const uint32_t h = _Hash(text,sizeof(text));
    for (int i = 0;i < seenCount;i++) if (seen[i] == h) return;
    if (seenCount < SCREENS) seen[seenCount++] = h;
}

/**
 * @brief      The report at the bottom, such as 9/45, or "" if it is only the cursor.
 */
static void _Report(char *report) {
    report[0] = '\0';
    for (int y = VID_ROWS - 1;y >= 0;y--) {
        const char *t = text[y];
        if (isalnum((unsigned char)t[0]) && t[1] == '/' && isdigit((unsigned char)t[2])) { sscanf(t,"%15s",report);return; }
    }
}

/**
 * @brief      BASIC has the machine. Say what will get the program going again.
 */
static void _Stopped(void) {
    char report[20];
    _Report(report);
    stops++;
    if (frames - lastStop < 250) quickStops++; else quickStops = 0;
    if (report[0] != '\0' && strstr(reports,report) == NULL && strlen(reports) + strlen(report) + 2 < sizeof(reports)) { strcat(reports,report);strcat(reports," "); }
    if (quickStops > 14) { givenUp = frames;return; }
    const bool canGoOn = report[0] == 'D' || report[0] == '5' || report[0] == '9';
    if (startsTried < startCount && !canGoOn) {
        char line[20];
        snprintf(line,sizeof(line),"g%d\\n",starts[startsTried++]);
        _TypeOut(line);
    } else if (canGoOn && quickStops < 3) _TypeOut("c\\n");                                // CONT
    else switch (quickStops % 4) {
        case 0 : case 1 :   _TypeOut("g1\\n");break;
        case 2 :            _TypeOut("r\\n");break;
        case 3 :            _TypeOut((hasCode && !callsCode) ? "t\\fl16514\\n" : "c\\n");break;
    }
    lastStop = frames;
}

/**
 * @brief      The largest number that a question allows, if it says, as in (1-5) or 1 TO 9.
 */
static int _Most(void) {
    int most = 0;
    for (int y = 0;y < VID_ROWS;y++) for (const char *p = text[y];*p != '\0';p++) {
        int low,high,used = 0;
        if (!isdigit((unsigned char)*p) || (p > text[y] && isdigit((unsigned char)p[-1]))) continue;
        if (sscanf(p,"%5d - %5d%n",&low,&high,&used) == 2 || sscanf(p,"%5d TO %5d%n",&low,&high,&used) == 2 || sscanf(p,"%5d TOT %5d%n",&low,&high,&used) == 2 || sscanf(p,"%5d BIS %5d%n",&low,&high,&used) == 2) if (high > low) most = high;
    }
    return most;
}

/**
 * @brief      Answer an INPUT.
 */
static void _Answer(void) {
    static const char *const words[] = { "n","s","e","w","look","i","get all","u","d","help","north","south","east","west","open door","a1","b2","e2e4","5","1","a","x","yes","no","3f","ok","p","l","r" };
    char line[40];
    if (_IsNumber()) {
        const int most = _Most();
        static const int usual[] = { 1,1,2,3,1,5,4,10,0,7,20,50,100 };
        snprintf(line,sizeof(line),"%d\\n",most > 0 ? 1 + _Random(most) : usual[_Random(answers < 3 ? 2 : 13)]);
    } else {
        const bool isYes = _Says("Y/N") || _Says("(Y)") || _Says("YES") || _Says("\"Y\"") || _Says("Y OR N") || _Says("(Y,N)");
        const bool isJa = _Says("J/N") || _Says("(J)") || _Says("(JA") || _Says("\"J\"");
        const bool isHelp = _Says("INSTR") || _Says("RULES") || _Says("UITLEG") || _Says("REGELN") || _Says("ANLEITUNG") || _Says("SPELREGELS");
        if ((isYes || isJa) && _Random(4) != 0) snprintf(line,sizeof(line),"%s\\n",(isHelp && answers < 6) ? "n" : isJa ? "j" : "y");
        else if ((_Says("NAME") || _Says("NAAM")) && _Random(3) != 0) snprintf(line,sizeof(line),"tom\\n");
        else if (_Random(5) == 0) snprintf(line,sizeof(line),"\\n");
        else if (_Random(3) == 0) { const int k = _AnyKey();snprintf(line,sizeof(line),"%c\\n",isalnum(k) ? k : '1'); }
        else snprintf(line,sizeof(line),"%s\\n",words[_Random(sizeof(words) / sizeof(words[0]))]);
    }
    answers++;
    _TypeOut(line);
    _Look();_Remember();
}

/**
 * @brief      It waits for something, and may read a line by itself, as an adventure in machine code does.
 */
static void _TypeWord(void) {
    static const char *const lines[] = { "look","n","s","e","w","yes","no","1","help","north","get all","inventory","5","u","d" };
    for (const char *p = lines[_Random(sizeof(lines) / sizeof(lines[0]))];*p != '\0';p++) { _Hold(*p,0,8);_Run(8); }
    _Hold(NEWLINE,0,8);_Run(40);
    _Look();_Remember();
}

/**
 * @brief      How much of the display is black, and how much of what is outside the picture. Stripes go right across.
 */
static void _Measure(int *black,int *outside) {
    *black = *outside = 0;
    for (int y = 0;y < VID_LINES;y++) for (int x = 0;x < LINE_BYTES;x++) {
        const int n = __builtin_popcount(dots[y * LINE_BYTES + x]);
        *black += n;
        if (x < 3 || x >= LINE_BYTES - 3) *outside += n;
    }
}

int main(int argc,char *argv[]) {
    int most = 9000,ram = RAM_16K,chars = CHARS_ROM,top = 0;
    const char *first = NULL,*typed = NULL;
    uint32_t extra = 0;
    if (argc < 4) return 2;
    directory = argv[1];
    for (int i = 4;i + 1 < argc;i += 2) {
        const char *o = argv[i],*v = argv[i + 1];
        if (strcmp(o,"-ram") == 0) ram = atoi(v);
        if (strcmp(o,"-chars") == 0) chars = atoi(v);
        if (strcmp(o,"-top") == 0) top = atoi(v);
        if (strcmp(o,"-seed") == 0) extra = atoi(v);
        if (strcmp(o,"-frames") == 0) most = atoi(v);
        if (strcmp(o,"-keys") == 0) only = v;
        if (strcmp(o,"-first") == 0) first = v;
        if (strcmp(o,"-type") == 0) typed = v;
        if (strcmp(o,"-plain") == 0) isPlain = atoi(v) != 0;
        if (strcmp(o,"-late") == 0) isLate = atoi(v) != 0;
    }
    tries = mmap(NULL,sizeof(TRIES),PROT_READ | PROT_WRITE,MAP_SHARED | MAP_ANONYMOUS,-1,0);
    if (!MODLoad(NULL) || !ZXInitialise() || !AUDInitialise(48000)) return 2;
    char name[300];
    snprintf(name,sizeof(name),"/%s",argv[2]);
    seed = _Hash(argv[2],strlen(argv[2])) ^ (extra * 0x9E3779B9u);
    if (getenv("PLAY_NAME") != NULL) seed = _Hash(getenv("PLAY_NAME"),strlen(getenv("PLAY_NAME"))) ^ (extra * 0x9E3779B9u);
    if (seed == 0) seed = 1;
    ZXSetRAM(ram);ZXSetChars(chars);INPInitialise();INPRestart();
    if (top == 0) { if (!INPStartFile(name)) { printf("refused\t1\n");return 0; } }
    else {
        char line[80];
        const bool ok = TAPInsert(name);
        if (!ok) { printf("refused\t1\n");return 0; }
        snprintf(line,sizeof(line),"o16389,%d\\na\\n\\p\\p\\p\\p\\p\\p\\pj\"\"\\n",top);
        if (TAPFirstLine() != 0) sprintf(line + strlen(line),"g%d\\n",TAPFirstLine());
        INPTypeWhenReady(line);
    }
    for (int i = 0;i < 4000 && !(TAPHasBegun() && !TAPIsMoving() && !INPIsTyping());i++) _Frame(false);
    printf("loaded\t%d\t%d\n",TAPHasBegun(),frames);
    const int began = frames;
    int still = 0,nextCheck = 150,seenBlank = 0,seenStripes = 0,turns = 0,black,outside;
    bool isStarted = false,isHalf = false;
    uint32_t last = 0;
    for (int c = 0;c < 128;c++) if (isdigit(c) || islower(c) || c == NEWLINE || c == SHIFT) weights[c] = 1;
    for (const char *p = "qaopmzx";*p != '\0';p++) weights[(int)*p] = 2;
    weights['5'] = weights['8'] = weights['0'] = weights[NEWLINE] = 3;weights['6'] = weights['7'] = 2;
    for (uint16_t a = 0x407D;a < _Word(0x400C);a++) callsCode |= ZXPeek(a) == 0xD4;
    hasCode = ZXPeek(0x4081) == 0xEA && (ZXPeek(0x4082) >= 0x40 || _Word(0x407F) > 60);
    if (hasCode && callsCode) weights[' '] = 1;                                     // Otherwise it is BREAK
    _KeysInListing();_FindStarts();
    if (typed != NULL) _TypeOut(typed);
    if (first != NULL) {
        for (const char *p = first;*p != '\0';p++) {
            if (*p == '~') { _Run(50);continue; }
            const bool isNewline = p[0] == '\\' && p[1] == 'n';
            if (isNewline) p++;
            _Hold(isNewline ? NEWLINE : (*p == '_') ? ' ' : *p,0,20);_Run(12);
        }
    }
    while (frames - began < most && givenUp == 0) {
        _Run(10);
        if (!isStarted && frames - began > 250) {
            _Measure(&black,&outside);
            if (black > 0 || frames - began > 2500) { isStarted = true;memcpy(kept[0],dots,PICTURE); }
        }
        if (!isHalf && frames - began > most / 2) { isHalf = true;memcpy(kept[1],dots,PICTURE); }
        if (INPIsTyping() || TAPIsMoving()) continue;
        turns++;
        _Measure(&black,&outside);
        seenBlank += black == 0;seenStripes += outside > 1500;
        if (_IsEmpty() && _IsCommand() && _Word(0x4010) <= 0x4080 + 33 * 25 && ++still > 3) {   // It has gone : the ROM has started again, or NEW
            restarts++;still = 0;
            if (restarts > 3) break;
            INPStartTape();
            _Run(20);
            continue;
        }
        _Look();
        const bool isCommand = _IsCommand();
        if (isCommand || _IsInput()) {
            _Run(6);                                                                // To be sure
            if (!(isCommand ? _IsCommand() : _IsInput())) continue;
            _Look();
            if (isCommand && !_IsEmpty()) _Stopped(); else if (!isCommand) _Answer();
            continue;
        }
        if (!isPlain && frames - began > nextCheck && black > 0) {
            _Check();
            nextCheck = frames - began + ((finds >= 2) ? 2500 : 500);
        }
        _KeysOnScreen();_KeysInverse();
        const uint32_t now = _Hash(dots,PICTURE);
        if (now == last) _Remember();
        if (now == last && only == NULL && _Random(8) == 0) { _TypeWord();last = 0;continue; }
        last = now;
        const int key = _AnyKey();
        static const int times[] = { 4,8,12,16,25,40,60 };
        _Hold(key,(_Random(7) == 0) ? _AnyKey() : 0,times[_Random(7)]);
        _Run(_Random(12));
    }
    _Run(1);
    memcpy(kept[2],dots,PICTURE);
    if (!isStarted) memcpy(kept[0],dots,PICTURE);
    if (!isHalf) memcpy(kept[1],dots,PICTURE);
    _Look();
    FILE *f = fopen(argv[3],"wb");
    if (f == NULL) return 2;
    fwrite(kept,1,sizeof(kept),f);fclose(f);
    printf("frames\t%d\nbest\t%d\nfinds\t%d\nchecks\t%d\nanswering\t%d\nkeys\t%s\nat\t%d\n",frames,best,finds,checks,answering,bestKeys,bestAt);
    printf("answers\t%d\nscreens\t%d\nstops\t%d\nreports\t%s\nempty\t%d\ngivenup\t%d\n",answers,seenCount,stops,reports,restarts,givenUp);
    printf("turns\t%d\nblank\t%d\nstripes\t%d\nwild\t%d\nlowi\t%d %02X %02X\npc\t%04X sp %04X\n",turns,seenBlank,seenStripes,wildFrames,lowI,lowest,highest,z80.pc,z80.sp.w);
    printf("moved\t");
    for (int k = 0;k < 128;k++) if (pressed[k]) putchar((k == NEWLINE) ? '/' : (k == ' ') ? '_' : k);
    printf("\n");
    for (int y = 0;y < VID_ROWS;y++) printf("|%s\n",text[y]);
    return 0;
}
