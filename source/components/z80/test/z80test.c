// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      z80test.c
//      Purpose :   Tests the Z80 : its two ways of running agree, and what it does in each T-state.
//      Date :      29th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      z80test                 Runs every instruction both ways, with nothing contended, and compares all of it
//      z80test <file>          Runs the tests in a file of Fuse's (z80/tests/tests.in), and prints what tests.expected should be
//

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "z80_module.h"

uint8_t memory[0x10000];
static bool isLogging = false;
static uint32_t outs = 0;                                                           // A sum of what has been sent to ports, and where
static void _Log(const char *what,int time,uint16_t a,int data);
uint8_t TestIn(uint16_t p);
void TestOut(uint16_t p,uint8_t d);

//
//      A T-state at a time, telling _Log() about each wait there could be. The other way is in quick.c, as z80_execute.h can only be
//      in a file once.
//
static int _Wait(int time,uint16_t a) { if (isLogging) _Log("MC",time,a,-1);return 0; }
static int _WaitIdle(int time,uint16_t a,int n) { for (int i = 0;i < n;i++) _Wait(time + i,a);return 0; }
static int _WaitPort(int time,uint16_t p) { if (isLogging && (p & 0xC000) == 0x4000) _Log("PC",time,p,-1);return 0; }
static int _WaitPort2(int time,uint16_t p) {
    const bool isHigh = (p & 0xC000) == 0x4000;
    if (isLogging && (isHigh || !(p & 1))) for (int i = 0;i < ((p & 1) ? 3 : 1);i++) _Log("PC",time + i,p,-1);
    return 0;
}
static uint8_t _Read(int time,uint16_t a) { if (isLogging) _Log("MR",time,a,memory[a]);return memory[a]; }
static void _Write(uint16_t a,uint8_t d) { if (isLogging) _Log("MW",z80.elapsed,a,d);memory[a] = d; }

#define Z80_READ(a)     _Read(s->count,a)
#define Z80_WRITE(a,d)  _Write(a,d)
#define Z80_FETCH(a)    Z80_READ(a)
#define Z80_IN(p)       TestIn(p)
#define Z80_OUT(p,d)    TestOut(p,d)
#define Z80_ACKNOWLEDGE()       (0xFF)
#define Z80_NAME        Exact
#define Z80_CONTEND(t,a)        _Wait(t,a)
#define Z80_CONTEND_IDLE(t,a,n) _WaitIdle(t,a,n)
#define Z80_CONTEND_PORT(t,p)   _WaitPort(t,p)
#define Z80_CONTEND_PORT_2(t,p) _WaitPort2(t,p)
#define Z80_IS_CONTENDED(a)     (true)
#include "z80_execute.h"

static void _Log(const char *what,int time,uint16_t a,int data) {
    if (data < 0) printf("%5d %s %04x\n",time,what,a); else printf("%5d %s %04x %02x\n",time,what,a,data);
}
uint8_t TestIn(uint16_t p) { if (isLogging) _Log("PR",z80.elapsed + 1,p,p >> 8);return p >> 8; }
void TestOut(uint16_t p,uint8_t d) { if (isLogging) _Log("PW",z80.elapsed,p,d);outs = outs * 31 + p * 257 + d; }

// *******************************************************************************************
//
//                                     Fuse's tests
//
// *******************************************************************************************

static int _Events(const char *name) {
    FILE *f = fopen(name,"r");
    char title[128];
    static uint8_t before[0x10000];
    if (f == NULL) return 1;
    while (fscanf(f," %127[^\n]",title) == 1) {
        unsigned v[13],i,r,iff1,iff2,im,halted,time,a,d;
        for (int n = 0;n < 13;n++) if (fscanf(f,"%x",&v[n]) != 1) return 1;
        if (fscanf(f,"%x %x %u %u %u %u %u",&i,&r,&iff1,&iff2,&im,&halted,&time) != 7) return 1;
        Z80Reset();
        Z80PAIR *pairs[] = { &z80.af,&z80.bc,&z80.de,&z80.hl,&z80.af_,&z80.bc_,&z80.de_,&z80.hl_,&z80.ix,&z80.iy,&z80.sp };
        for (int n = 0;n < 11;n++) pairs[n]->w = v[n];
        z80.pc = v[11];z80.wz.w = v[12];z80.i = i;z80.r = r & 0x7F;z80.r7 = r & 0x80;
        z80.iff1 = iff1;z80.iff2 = iff2;z80.im = im;z80.halted = halted;
        for (int n = 0;n < 0x10000;n += 4) { memory[n] = 0xDE;memory[n + 1] = 0xAD;memory[n + 2] = 0xBE;memory[n + 3] = 0xEF; }
        while (fscanf(f,"%x",&a) == 1 && a <= 0xFFFF) while (fscanf(f,"%x",&d) == 1 && d <= 0xFF) memory[a++ & 0xFFFF] = d;
        memcpy(before,memory,sizeof(before));
        printf("%s\n",title);
        isLogging = true;
        const int taken = Exact(time);
        isLogging = false;
        for (int n = 0;n < 11;n++) printf("%04x ",pairs[n]->w);
        printf("%04x %04x\n",(uint16_t)(z80.pc - z80.halted),z80.wz.w);
        printf("%02x %02x %d %d %d %d %d\n",z80.i,(z80.r & 0x7F) | z80.r7,z80.iff1,z80.iff2,z80.im,z80.halted,taken);
        for (int n = 0;n < 0x10000;n++) {
            if (memory[n] == before[n]) continue;
            printf("%04x",n);
            for (;n < 0x10000 && memory[n] != before[n];n++) printf(" %02x",memory[n]);
            printf(" -1\n");
        }
        printf("\n");
    }
    fclose(f);
    return 0;
}

// *******************************************************************************************
//
//                              Every instruction, both ways
//
// *******************************************************************************************

static uint8_t _Random(void) { static uint32_t n = 1;n = n * 1103515245 + 12345;return n >> 16; }

static bool _Same(const uint8_t *code,int length) {
    static uint8_t start[0x10000],after[0x10000];
    for (int i = 0;i < 0x10000;i++) start[i] = _Random();
    memcpy(start + 0x4000,code,length);
    Z80Reset();
    Z80PAIR *pairs[] = { &z80.af,&z80.bc,&z80.de,&z80.hl,&z80.ix,&z80.iy,&z80.sp,&z80.wz };
    for (int i = 0;i < 8;i++) pairs[i]->w = _Random() | (_Random() << 8);
    z80.pc = 0x4000;z80.totalCycles = 0;outs = 0;z80.q = (_Random() & 1) ? z80.af.b.l : 0;
    const Z80STATE from = z80;
    memcpy(memory,start,sizeof(memory));
    const int t1 = Z80Execute(1);
    Z80STATE one = z80;
    const uint32_t outs1 = outs;
    memcpy(after,memory,sizeof(memory));
    z80 = from;outs = 0;memcpy(memory,start,sizeof(memory));
    const int t2 = Exact(1);
    one.elapsed = z80.elapsed;                                                      // (When it was, so not the same)
    if (t1 == t2 && outs == outs1 && memcmp(&one,&z80,sizeof(one)) == 0 && memcmp(after,memory,sizeof(memory)) == 0) return true;
    printf("%02X %02X %02X %02X : %d and %d T-states, or something else is different\n",code[0],code[1],code[2],code[3],t1,t2);
    return false;
}

int main(int argc,char *argv[]) {
    if (argc > 1) return _Events(argv[1]);
    static const uint8_t prefixes[][3] = { { 0 },{ 0xCB },{ 0xED },{ 0xDD },{ 0xFD },{ 0xDD,0xCB,5 },{ 0xFD,0xCB,0x85 } };
    static const int lengths[] = { 0,1,1,1,1,3,3 };
    int wrong = 0,done = 0;
    for (int p = 0;p < 7;p++) for (int op = 0;op < 256;op++) for (int times = 0;times < 20;times++) {
        uint8_t code[8];
        for (int i = 0;i < 8;i++) code[i] = _Random();
        memcpy(code,prefixes[p],lengths[p]);code[lengths[p]] = op;
        done++;
        if (!_Same(code,sizeof(code))) { wrong++;break; }
    }
    printf("%d instructions run both ways, %d different\n",done,wrong);
    return wrong != 0;
}
