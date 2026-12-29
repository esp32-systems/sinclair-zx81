// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_roms.c
//      Purpose :   The ROMs that it can have.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      They are files on the storage : see documents/roms.md. Any one of them will do. If there are none, it waits for the first.
//

#include <stdlib.h>
#include "zx81_module.h"

#define ROM_SIZE        (0x2000)

ROMFILE zxROMs[ZX_ROMS + 1] = {
    { "zx81b.rom",ROM_SIZE,true },{ "zx81a.rom",ROM_SIZE,true },{ "zx81.rom",ROM_SIZE,true },{ "h4th.rom",ROM_SIZE,true },{ "tree4th.rom",ROM_SIZE,true },{ NULL }
};
static const struct { const char *name,*option;bool isBASIC; } about[ZX_ROMS] = {   // In the same order
    { "BASIC, 3rd edition","3rd",true },{ "BASIC, 2nd edition","2nd",true },{ "BASIC, 1st edition","1st",true },
    { "H4TH","h4th",false },{ "Tree-Forth","tree4th",false }
};

bool MODLoad(void (*idle)(void)) {
    bool isAny = false;
    if (!ROMLoad("sinclair-zx81",zxROMs,idle)) return false;
    for (int i = 0;i < ZX_ROMS;i++) isAny |= MODIsThere(i);
    zxROMs[0].isOptional = isAny;
    return isAny || ROMLoad("sinclair-zx81",zxROMs,idle);
}

const char *MODName(int rom) { return about[rom].name; }
const char *MODOption(int rom) { return about[rom].option; }
bool MODIsThere(int rom) { return zxROMs[rom].data != NULL; }
bool MODIsBASIC(int rom) { return about[rom].isBASIC; }
