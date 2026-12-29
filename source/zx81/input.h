// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.h
//      Purpose :   Keys for the emulator itself, gamepads, and starting things
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void INPInitialise(void);
void INPUpdate(void);                                                               // All the time,
void INPFrame(void);                                                                // and after each frame
void INPRestart(void);                                                              // Turn it off and on
void INPTypeWhenReady(const char *text);                                            // \n in it is NEWLINE, \u \d \l \r the arrows, \f FUNCTION, \g GRAPHICS, \b BREAK, and \p waits a second
bool INPStart(const char *name,const uint8_t *data,int size);                       // Start this tape
bool INPStartFile(const char *name);                                                // The same, on the storage
void INPStartTape(void);                                                            // Restart, and load the tape that is in
bool INPIsTyping(void);
void INPTypeAt(int frames);                                                         // It isn't ready until this many
