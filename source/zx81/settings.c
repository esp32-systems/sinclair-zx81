// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      settings.c
//      Purpose :   The settings, and keeping them in a file on the storage.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file is zx81.cfg : a line for each, its name and value. A line that isn't known, or a value that
//      can't be, is ignored. It is written when the menu closes, if something was changed. The command
//      line's options are used after it is read. "keys" has the joystick's
//      own five : left, right, up, down and fire, with _ for SPACE and ^ for NEWLINE. (From the BBC emulator's settings.c.)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "input.h"
#include "zx81_module.h"
#include "sound_module.h"
#include "display_module.h"
#include "storage_module.h"

#ifdef RUNTIME
#define DIRECTORY       "/"
#define FILE_NAME       "/zx81.cfg"
#else
#define DIRECTORY       "/software/sinclair-zx81"
#define FILE_NAME       "/software/sinclair-zx81/zx81.cfg"                          // The rest of the card is for other things.
#endif
#define FILE_SIZE       (2048)                                                      // The most that is read
#define USUAL_VOLUME    (70)

static int volume = USUAL_VOLUME;

int SETGetVolume(void) { return volume; }
void SETSetVolume(int percent) { volume = percent;SNDSetVolume(percent); }

static int _GetTurbo(void) { return ZXGetTurbo(); }
static void _SetTurbo(int n) { ZXSetTurbo(n != 0); }
static int _GetFast(void) { return ZXGetFastLoad(); }
static void _SetFast(int n) { ZXSetFastLoad(n != 0); }
static int _Get60Hz(void) { return ZXIs60Hz(); }
static void _Set60Hz(int n) { ZXSet60Hz(n != 0); }
static int _GetInverse(void) { return VIDGetInverse(); }
static void _SetInverse(int n) { VIDSetInverse(n != 0); }
static int _GetAY(void) { return AUDGetAY(); }
static void _SetAY(int n) { AUDSetAY(n != 0); }
static int _GetBuzz(void) { return AUDGetTelevision(); }
static void _SetBuzz(int n) { AUDSetTelevision(n != 0); }
static int _GetPrinter(void) { return PRNGet(); }
static void _SetPrinter(int n) { PRNSet(n != 0); }
static int _GetStick1(void) { return JOYGetType(0); }
static void _SetStick1(int n) { JOYSetType(0,n); }
static int _GetStick2(void) { return JOYGetType(1); }
static void _SetStick2(int n) { JOYSetType(1,n); }

//
//      The board's display, 50Hz or 60Hz. It is needed before the rest, and a monitor may not show 50Hz. So that is
//      tried : the file says 60 again as soon as it has started, until someone who can see it says to keep it. (From
//      the C64 emulator's settings.c.)
//
static int display = 60;
static bool trying = false,tryNext = false;

int SETGetDisplay(void) { return display; }
void SETSetDisplay(int hertz) { display = hertz; }
bool SETIsTrying(void) { return trying; }
void SETKeepDisplay(void) { trying = false;display = DSPGetRefresh(); }
bool SETTryDisplay(void) {                                                          // From the next start
    display = 110 - DSPGetRefresh();tryNext = display == 50;
    const bool ok = SETSave();
    tryNext = false;
    if (!ok) display = DSPGetRefresh();
    return ok;
}

static const struct {
    const char *name;
    int low,high;                                                                   // What it can be
    int (*get)(void);
    void (*set)(int value);
} settings[] = {
    { "rom",0,ZX_ROMS - 1,ZXGetROM,ZXSetROM },                                      // In zx81_roms.c's order
    { "ram",0,ZX_RAMS - 1,ZXGetRAM,ZXSetRAM },                                      // In zx81_module.h's
    { "chars",0,ZX_CHARS - 1,ZXGetChars,ZXSetChars },
    { "60hz",0,1,_Get60Hz,_Set60Hz },
    { "inverse",0,1,_GetInverse,_SetInverse },
    { "display",50,60,SETGetDisplay,SETSetDisplay },
    { "fast",0,1,_GetFast,_SetFast },
    { "turbo",0,1,_GetTurbo,_SetTurbo },
    { "joystick1",0,JOY_TYPES - 1,_GetStick1,_SetStick1 },                          // The same
    { "joystick2",0,JOY_TYPES - 1,_GetStick2,_SetStick2 },
    { "printer",0,1,_GetPrinter,_SetPrinter },
    { "ay",0,1,_GetAY,_SetAY },
    { "buzz",0,1,_GetBuzz,_SetBuzz },
    { "stereo",0,STEREOS - 1,AUDGetStereo,AUDSetStereo },
    { "volume",0,100,SETGetVolume,SETSetVolume }
};

#define SETTINGS        ((int)(sizeof(settings) / sizeof(settings[0])))

/**
 * @brief      Read only what the display is to be, before it is started.
 */
void SETReadDisplay(void) {
    char data[FILE_SIZE+1];
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    const int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    DSPSetRefresh((strstr(data,"display 50") != NULL) ? 50 : 60);
    trying = strstr(data,"trydisplay 1") != NULL && DSPGetRefresh() == 50;
}

/**
 * @brief      Read the settings, if there are any. The storage must have been started.
 */
void SETLoad(void) {
    char data[FILE_SIZE+1];
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
        char *value = strchr(line,' ');
        if (value == NULL) continue;
        *value++ = '\0';
        const int number = atoi(value);
        if (strcmp(line,"keys") == 0) JOYSetOwn(value);
        if (strcmp(line,"tape") == 0 && !TAPInsert(value)) LOG("There is no %s",value);
        for (int i = 0;i < SETTINGS;i++)
            if (strcmp(line,settings[i].name) == 0 && number >= settings[i].low && number <= settings[i].high) settings[i].set(number);
    }
    if (trying) { display = 60;SETSave(); }
}

/**
 * @brief      Write the settings.
 *
 * @return     false if they can't be.
 */
bool SETSave(void) {
    char data[FILE_SIZE];
    int size = 0;
    for (int i = 0;i < SETTINGS;i++) size += snprintf(data + size,sizeof(data) - size,"%s %d\n",settings[i].name,settings[i].get());
    size += snprintf(data + size,sizeof(data) - size,"keys %s\n",JOYGetOwn());
    if (TAPWhere()[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"tape %s\n",TAPWhere());
    if (tryNext) size += snprintf(data + size,sizeof(data) - size,"trydisplay 1\n");
    if (size >= (int)sizeof(data)) return false;
    if (STGIsAvailable()) FSCreateDirectory("/software"),FSCreateDirectory(DIRECTORY); // A new card hasn't got it.
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0) return false;
    bool ok = FSWrite(h,data,size) == size;
    return FSClose(h) >= 0 && ok;
}
