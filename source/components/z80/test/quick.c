// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      quick.c
//      Purpose :   For z80test.c : the Z80, adding an instruction's T-states when it has finished.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "common_module.h"

extern uint8_t memory[];
uint8_t TestIn(uint16_t p);
void TestOut(uint16_t p,uint8_t d);

#define Z80_READ(a)     (memory[(uint16_t)(a)])
#define Z80_WRITE(a,d)  { memory[(uint16_t)(a)] = (d); }
#define Z80_FETCH(a)    Z80_READ(a)
#define Z80_IN(p)       TestIn(p)
#define Z80_OUT(p,d)    TestOut(p,d)
#define Z80_ACKNOWLEDGE()   (0xFF)
#define Z80_NAME        Z80Execute
#include "z80_execute.h"
