// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   ZX81 emulator
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Options, on the PC :
//
//          -load <file>        A tape (from the PC, not the storage), and start it
//          -tape <path>        A tape on the storage
//          -rom <name>         3rd, 2nd or 1st (the editions of BASIC), h4th or tree4th
//          -ram <size>         1K, 2K, 16K, 32K or 48K
//          -chars <name>       none, "8K RAM", or a board for characters : 64, chr$128 or qs
//          -60hz               For a television with 60 pictures a second
//          -inverse            White on black
//          -joystick <keys>    none, cursor, qaop, or five keys : left, right, up, down and fire. _ is SPACE and ^ is NEWLINE
//          -stereo <name>      mono, abc or acb
//          -buzz               Hear the television's speaker
//          -real               Tapes take as long as they did
//          -turbo              Programs as fast as they will go
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save the 64K of memory when it closes
//          -text <file>        Save the characters on the screen when it closes
//          -samples <file>     Save the sound : 16 bits, two channels, 48000Hz
//          -debug              Start stopped, in the debugger (Scroll Lock)
//          -type <text>        Type this once it has started. \n is NEWLINE, and \p waits for a second
//          -typeat <n>         Not until after this many frames
//

#include "zx81.h"
#include "zx81_module.h"
#include "control_module.h"
#include "network_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define REPORT_FRAMES   (500)
#define MOST_LOADED     (32 * 1024 * 1024)

static int speed = -1;
static FILE *samples = NULL;                                                        // -samples
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL,*textFile = NULL;
static const char *typeText = NULL,*loadFile = NULL;

static int _Find(const char *value,int count,const char *(*name)(int n)) {           // Which of these it is
    for (int n = 0;n < count;n++) if (strcasecmp(value,name(n)) == 0) return n;
    LOG("There is no %s",value);
    return -1;
}

static void _Joystick(const char *value) {
    static const char *names[] = { "none","cursor","qaop" };                        // In zx81_module.h's order
    for (int i = 0;i < 3;i++) if (strcasecmp(value,names[i]) == 0) { JOYSetType(0,i);return; }
    JOYSetOwn(value);JOYSetType(0,JOY_OWN);
}

static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (strcmp(option,"-turbo") == 0) ZXSetTurbo(true);
        if (strcmp(option,"-real") == 0) ZXSetFastLoad(false);
        if (strcmp(option,"-60hz") == 0) ZXSet60Hz(true);
        if (strcmp(option,"-inverse") == 0) VIDSetInverse(true);
        if (strcmp(option,"-buzz") == 0) AUDSetTelevision(true);
        if (value == NULL) continue;
        if (strcmp(option,"-rom") == 0) ZXSetROM(_Find(value,ZX_ROMS,MODOption));
        if (strcmp(option,"-ram") == 0) ZXSetRAM(_Find(value,ZX_RAMS,ZXRAMName));
        if (strcmp(option,"-chars") == 0) ZXSetChars(_Find(value,ZX_CHARS,ZXCharsName));
        if (strcmp(option,"-joystick") == 0) _Joystick(value);
        if (strcmp(option,"-stereo") == 0) AUDSetStereo(_Find(value,STEREOS,MENStereoName));
        if (strcmp(option,"-typeat") == 0) INPTypeAt(atoi(value));
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-text") == 0) textFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-load") == 0) loadFile = value;
        if (strcmp(option,"-tape") == 0 && !TAPInsert(value)) LOG("%s can't be used as a tape",value);
        if (strcmp(option,"-samples") == 0) samples = fopen(value,"wb");
    }
}

/**
 * @brief      -load : a tape, from the PC. It may be in a .zip.
 */
static bool _Load(void) {
    FILE *f = fopen(loadFile,"rb");
    uint8_t *data = (f == NULL) ? NULL : malloc(MOST_LOADED);
    const int size = (data == NULL) ? 0 : (int)fread(data,1,MOST_LOADED,f);
    if (f != NULL) fclose(f);
    const char *name = strrchr(loadFile,'/');
    char where[FS_MAXFILENAMESIZE+1];
    snprintf(where,sizeof(where),"/%s",(name == NULL) ? loadFile : name + 1);
    const bool ok = size != 0 && INPStart(where,data,size);
    free(data);
    if (!ok) LOG("%s can't be loaded",loadFile);
    return ok;
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();ZXRunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (int a = 0;a < 0x10000;a++) fputc(ZXPeek(a),f);
    return fclose(f) == 0;
}

/**
 * @brief      -text : a line for each row.
 */
static bool _SaveText(void) {
    FILE *f = fopen(textFile,"wb");
    char text[VID_COLUMNS + 1];
    if (f == NULL) { LOG("Can't write %s",textFile);return false; }
    for (int row = 0;row < VID_ROWS;row++) { VIDText(row,text);fprintf(f,"%s\n",text); }
    return fclose(f) == 0;
}

/**
 * @brief      -samples : a frame's.
 */
static void _SaveSamples(void) {
    static int16_t buffer[2 * 8000];
    static int64_t last = 0,part = 0;
    part += (ZXNow() - last) * SNDGetSampleFrequency();last = ZXNow();
    int samplesIn = (int)(part / ZX_CLOCK);
    part %= ZX_CLOCK;
    if (samplesIn > 8000) samplesIn = 8000;
    AUDFill(buffer,samplesIn);
    fwrite(buffer,4,samplesIn,samples);
}

int MAINPROGRAM(void) {
    STGInitialise();
    SETReadDisplay();                                                               // (It says what the display is.)
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!ZXInitialise()) { LOG("Not enough memory");return 1; }
    if (!MODLoad(CTLUpdate)) return 1;
    const bool hasSound = AUDInitialise(SNDGetSampleFrequency());
    INPInitialise();
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);
    #endif
    SETSetVolume(SETGetVolume());
    SETLoad();
    _Options();
    if (hasSound && samples == NULL) SNDSetSource(AUDFill);
    INPRestart();
    if (loadFile != NULL && !_Load()) return 1;
    if (typeText != NULL) INPTypeWhenReady(typeText);
    if (speed >= 0) ZXSetSpeed(speed);
    LOG("ZX81 started");
    ZXSTATISTICS *s = ZXGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (ZXUpdate()) {
            INPFrame();
            if (samples != NULL) _SaveSamples();
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (s->frames % REPORT_FRAMES == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of %d drawn, %dus out of step",
                    (int)((s->busy - last.busy) * 100 / ((uint64_t)REPORT_FRAMES * ZXFrameTime())),
                    (int)(s->drawn - last.drawn),REPORT_FRAMES,s->outOfStep);
                last = *s;
            }
            if (enough || !ZXIsFlatOut() || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        COMUpdate();
    }
    TAPSave();PRNSave();
    if (samples != NULL) fclose(samples);
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (textFile != NULL && !_SaveText()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
