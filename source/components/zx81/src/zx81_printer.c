// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zx81_printer.c
//      Purpose :   The ZX Printer, whose paper is a picture in a file.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A stylus goes across the paper, and burns a dot where the program has turned it on. Port FB says when it has got to the paper
//      (bit 7) and to each dot (bit 0), and that there is a printer (bit 6 is 0). Writing to it says whether there is to be a dot
//      (bit 7), and stops the motor (bit 2). Here it is always ready for the next dot : nothing waits for it.
//
//      Between lines the program reads the port again and again, until the stylus is back at the paper's edge. So two reads with no
//      write between end a line, whether it was finished or not.
//
//      All that has been printed since the emulator started is in printer.pbm, written once nothing has come for a second.
//

#include <string.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "zx81_module.h"

#define QUIET_FRAMES    (50)
#define DOTS            (256)
#define BYTES           (DOTS / 8)
#define MOST_LINES      (8192)                                                      // Then the start of the paper is thrown away
#ifdef RUNTIME
#define FILE_NAME       "/printer.pbm"
#else
#define FILE_NAME       "/software/sinclair-zx81/printer.pbm"
#endif

enum { P_READY = 0x01,P_STOP = 0x04,P_NONE = 0x40,P_PAPER = 0x80 };

static uint8_t *paper = NULL;                                                       // The lines
static int lines = 0,dot = 0;                                                       // Finished, and in this one
static uint8_t now[BYTES];                                                          // This one
static bool isThere = true,hasDots = false,wasRead = false,isChanged = false;
static int quiet = 0;

void PRNSet(bool on) { isThere = on; }
bool PRNGet(void) { return isThere; }

/**
 * @brief      The stylus has left the paper.
 */
static void _EndLine(void) {
    if (paper == NULL) paper = FILAllocate(MOST_LINES * BYTES);
    if (paper != NULL && hasDots) {
        if (lines == MOST_LINES) { lines -= MOST_LINES / 4;memmove(paper,paper + MOST_LINES / 4 * BYTES,lines * BYTES); }
        memcpy(paper + lines++ * BYTES,now,BYTES);
        isChanged = true;
    }
    memset(now,0,BYTES);dot = 0;hasDots = false;
}

uint8_t PRNRead(void) {
    const bool isNew = wasRead;                                                     // It has been waited for, and is back at the edge.
    if (isNew) _EndLine();
    wasRead = true;quiet = 0;
    return P_READY | (isNew ? P_PAPER : 0) | 0x3E;
}

void PRNWrite(uint8_t data) {
    quiet = 0;
    if (data & P_STOP) { _EndLine();wasRead = false;return; }
    if (!wasRead) return;                                                           // (It only starts the motor.)
    wasRead = false;
    if (dot >= DOTS) return;
    hasDots = true;
    if (data & 0x80) now[dot / 8] |= 0x80 >> (dot % 8);
    dot++;
}

void PRNSave(void) {
    char header[32];
    if (!isChanged) return;
    isChanged = false;
    const int length = snprintf(header,sizeof(header),"P4\n%d %d\n",DOTS,lines);
    const int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0 || FSWrite(h,header,length) != length || FSWrite(h,paper,lines * BYTES) != lines * BYTES) LOG("The printer's file can't be written");
    if (h >= 0) FSClose(h);
}

void PRNUpdate(void) { if (isChanged && ++quiet >= QUIET_FRAMES) { quiet = 0;PRNSave(); } }
