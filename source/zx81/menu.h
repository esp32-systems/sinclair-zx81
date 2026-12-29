// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      menu.h
//      Purpose :   The menu, and its settings.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

bool MENKey(uint8_t code);                                                          // One has gone down : true if it is the menu's
bool MENUpdate(void);                                                               // Call it all the time : true if it is open
const char *MENStereoName(int how);
void SETLoad(void);                                                                 // Before the command line's options
bool SETSave(void);
void SETReadDisplay(void);                                                          // The board's display, 50Hz or 60Hz
bool SETTryDisplay(void);                                                           // The other, from the next start
bool SETIsTrying(void);                                                             // It is 50Hz, and nobody has said that they see it
void SETKeepDisplay(void);
int SETGetDisplay(void);
void SETSetDisplay(int hertz);
int SETGetVolume(void);
void SETSetVolume(int percent);
