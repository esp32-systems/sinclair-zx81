// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      z80_execute.h
//      Purpose :   The Z80's run loop, included by the machine.
//      Date :      12th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Before including this the machine defines :
//
//          Z80_READ(a)         Read memory (a is a uint16_t)
//          Z80_WRITE(a,d)      Write memory
//          Z80_FETCH(a)        Read an opcode or operand (may be Z80_READ)
//          Z80_IN(p)           Read an I/O port (p is the 16 bit port, BC or A:n)
//          Z80_OUT(p,d)        Write an I/O port
//          Z80_ACKNOWLEDGE()   An interrupt is being taken : the vector, for IM 2
//
//      Z80_NAME can be the function's name, if there is more than one.
//
//      Each instruction adds its T-states when it has finished. Or, if the machine holds up the Z80 when it uses some memory or
//      ports, each part of an instruction adds its own. Then the machine also defines these, time being the T-states run so far :
//
//          Z80_CONTEND(time,a)         The wait before memory is used
//          Z80_CONTEND_IDLE(time,a,t)  and all those in t T-states that the Z80 is busy for, with that address on its bus
//          Z80_CONTEND_PORT(time,p)    The wait before a port is used,
//          Z80_CONTEND_PORT_2(time,p)  and in the last three T-states of using it
//          Z80_IS_CONTENDED(a)         false if there never is one there now
//
//      It can also define this. Then a DJNZ or a DEC A : JR NZ that only goes round itself is done at once, as far as there is time for,
//      and everything is as if it had gone round :
//
//          Z80_SPINS()                 true if they are to be
//
//      And these, for a machine such as the ZX81, whose Z80 makes the picture :
//
//          Z80_OPCODE(a)               Read an opcode, if that isn't the same as Z80_FETCH(a). s->r - 1 is what R was for its refresh
//          Z80_INT_FROM_R              INT is wired to A6, so there is an interrupt whenever a refresh has bit 6 of R clear. It is only
//                                      looked at while interrupts are enabled
//
//      z80.portPC is the address after an IN or OUT, while the machine's function for it runs.
//
//      z80.elapsed, for the machine's functions, is then when the port is read or written, or the memory written. Without them it is when
//      the instruction started.
//
//      Written from the Z80's documentation (Zilog's Z80 CPU User Manual, and "The
//      Undocumented Z80 Documented" by Sean Young for the flags' bits 3 and 5 and MEMPTR).
//      The instructions themselves are in z80_main.h etc, made by scripts/z80gen.py.
//

#include "z80_module.h"

#ifndef Z80_OPCODE
#define Z80_OPCODE(a)   Z80_FETCH(a)
#endif
#ifndef Z80_NAME
#define Z80_NAME        Z80ExecuteInstructions
#endif

#define FC  0x01
#define FN  0x02
#define FP  0x04
#define FX  0x08
#define FH  0x10
#define FY  0x20
#define FZ  0x40
#define FS  0x80

extern const uint8_t z80SZ[256];                                                    // S, Z, X and Y for a result
extern const uint8_t z80SZP[256];                                                   // and parity
extern const uint8_t z80Inc[256],z80Dec[256];                                       // All but C, for INC and DEC

#define A   (s->a)
#define F   (s->f)
#define B   z80.bc.b.h
#define C   z80.bc.b.l
#define D   z80.de.b.h
#define E   z80.de.b.l
#define H   z80.hl.b.h
#define L   z80.hl.b.l
#define BC  z80.bc.w
#define DE  z80.de.w
#define HL  z80.hl.w
#define SP  z80.sp.w
#define PC  (s->pc)
#define IR  ((z80.i << 8) | (s->r & 0x7F) | z80.r7)
#define AF  ((A << 8) | F)                                                          // (To read)
#define WZ  z80.wz.w

//
//      While it runs, PC, R, A and F are kept in processor registers : they are in a structure that is
//      never anywhere but in Z80ExecuteInstructions(), and everything is inlined into that. So each
//      function here has it as a first argument, s, which these macros add.
//
typedef struct {
    uint16_t pc;
    uint8_t a,f;
    uint8_t q;                                                                      // F, if the last instruction changed it, or 0
    unsigned r;
    int count;                                                                      // T-states run
    int limit;                                                                      // Stop when there are this many
} Z80LOCAL;

#define cycles          (s->count)
#ifdef Z80_CONTEND
#define WAIT(a,t)       { const uint16_t _a = (a);if (Z80_IS_CONTENDED(_a)) cycles += Z80_CONTEND(cycles,_a);cycles += (t); }
#define IDLE(a,t)       Z_IDLE(s,a,t)
#define DONE(t)         { }
#define EXTRA(t)        { }
#define TIMED(t)        (0)
#else
#define WAIT(a,t)       { }
#define IDLE(a,t)       { }
#define DONE(t)         { cycles += (t); }
#define EXTRA(t)        { cycles += (t); }
#define TIMED(t)        (t)                                                         // What an interrupt takes
#endif
#define FLAGS           s->q = F
#define KEEP            s->q = 0

#define INLINE static inline __attribute__((always_inline))
#ifdef Z80_CONTEND
#define ACCESS(type,name) static type __attribute__((noinline)) KEEPINRAM(name)    // With its waits, each is too big to be in every
#else                                                                               // instruction, and quick enough as it is.
#define ACCESS(type,name) INLINE type name
#endif

#define FETCH(...)       Z_FETCH(s,##__VA_ARGS__)
#define OPCODE(...)      Z_OPCODE(s,##__VA_ARGS__)
#define READ(...)        Z_READ(s,##__VA_ARGS__)
#define WRITE(...)       Z_WRITE(s,##__VA_ARGS__)
#define READ16(...)      Z_READ16(s,##__VA_ARGS__)
#define WRITE16(...)     Z_WRITE16(s,##__VA_ARGS__)
#define INPORT(...)      Z_INPORT(s,##__VA_ARGS__)
#define OUTPORT(...)     Z_OUTPORT(s,##__VA_ARGS__)
#define _Attention(...)  Z__Attention(s,##__VA_ARGS__)
#define PUSH(...)        Z_PUSH(s,##__VA_ARGS__)
#define POP(...)         Z_POP(s,##__VA_ARGS__)
#define ADD8(...)        Z_ADD8(s,##__VA_ARGS__)
#define ADC8(...)        Z_ADC8(s,##__VA_ARGS__)
#define SUB8(...)        Z_SUB8(s,##__VA_ARGS__)
#define SBC8(...)        Z_SBC8(s,##__VA_ARGS__)
#define CP8(...)         Z_CP8(s,##__VA_ARGS__)
#define AND8(...)        Z_AND8(s,##__VA_ARGS__)
#define XOR8(...)        Z_XOR8(s,##__VA_ARGS__)
#define OR8(...)         Z_OR8(s,##__VA_ARGS__)
#define INC8(...)        Z_INC8(s,##__VA_ARGS__)
#define DEC8(...)        Z_DEC8(s,##__VA_ARGS__)
#define ADD16(...)       Z_ADD16(s,##__VA_ARGS__)
#define ADC16(...)       Z_ADC16(s,##__VA_ARGS__)
#define SBC16(...)       Z_SBC16(s,##__VA_ARGS__)
#define NEG(...)         Z_NEG(s,##__VA_ARGS__)
#define DAA(...)         Z_DAA(s,##__VA_ARGS__)
#define CPL(...)         Z_CPL(s,##__VA_ARGS__)
#define SCF(...)         Z_SCF(s,##__VA_ARGS__)
#define CCF(...)         Z_CCF(s,##__VA_ARGS__)
#define RLCA(...)        Z_RLCA(s,##__VA_ARGS__)
#define RRCA(...)        Z_RRCA(s,##__VA_ARGS__)
#define RLA(...)         Z_RLA(s,##__VA_ARGS__)
#define RRA(...)         Z_RRA(s,##__VA_ARGS__)
#define RLC8(...)        Z_RLC8(s,##__VA_ARGS__)
#define RRC8(...)        Z_RRC8(s,##__VA_ARGS__)
#define RL8(...)         Z_RL8(s,##__VA_ARGS__)
#define RR8(...)         Z_RR8(s,##__VA_ARGS__)
#define SLA8(...)        Z_SLA8(s,##__VA_ARGS__)
#define SRA8(...)        Z_SRA8(s,##__VA_ARGS__)
#define SLL8(...)        Z_SLL8(s,##__VA_ARGS__)
#define SRL8(...)        Z_SRL8(s,##__VA_ARGS__)
#define _BITFlags(...)   Z__BITFlags(s,##__VA_ARGS__)
#define LDAIR(...)       Z_LDAIR(s,##__VA_ARGS__)
#define INC_FLAGS(...)   Z_INC_FLAGS(s,##__VA_ARGS__)
#define RRD(...)         Z_RRD(s,##__VA_ARGS__)
#define RLD(...)         Z_RLD(s,##__VA_ARGS__)
#define EXAFAF(...)      Z_EXAFAF(s,##__VA_ARGS__)
#define POPAF(...)       Z_POPAF(s,##__VA_ARGS__)
#define EXX(...)         Z_EXX(s,##__VA_ARGS__)
#define HALT(...)        Z_HALT(s,##__VA_ARGS__)
#define IM(...)          Z_IM(s,##__VA_ARGS__)
#define EI(...)          Z_EI(s,##__VA_ARGS__)
#define RETN(...)        Z_RETN(s,##__VA_ARGS__)
#define _LDBlock(...)    Z__LDBlock(s,##__VA_ARGS__)
#define _CPBlock(...)    Z__CPBlock(s,##__VA_ARGS__)
#define _IOFlags(...)    Z__IOFlags(s,##__VA_ARGS__)
#define _IOAgain(...)    Z__IOAgain(s,##__VA_ARGS__)
#define _INBlock(...)    Z__INBlock(s,##__VA_ARGS__)
#define _OUTBlock(...)   Z__OUTBlock(s,##__VA_ARGS__)

#ifdef Z80_CONTEND
ACCESS(void,Z_IDLE)(Z80LOCAL *s,uint16_t a,int t) { if (Z80_IS_CONTENDED(a)) cycles += Z80_CONTEND_IDLE(cycles,a,t);cycles += t; }
#endif

INLINE uint8_t Z_FETCH(Z80LOCAL *s,uint16_t a) { WAIT(a,3);return Z80_FETCH(a); }
ACCESS(uint8_t,Z_OPCODE)(Z80LOCAL *s,uint16_t a) { WAIT(a,4);return Z80_OPCODE(a); }
ACCESS(uint8_t,Z_READ)(Z80LOCAL *s,uint16_t a) { WAIT(a,3);return Z80_READ(a); }
#ifdef Z80_CONTEND
ACCESS(void,Z_WRITE)(Z80LOCAL *s,uint16_t a,uint8_t d) { WAIT(a,3);z80.elapsed = cycles;Z80_WRITE(a,d); }
#else
ACCESS(void,Z_WRITE)(Z80LOCAL *s,uint16_t a,uint8_t d) { Z80_WRITE(a,d); }
#endif

INLINE void Z_JUMP(Z80LOCAL *s,uint16_t pc) { s->pc = pc; }
INLINE void Z_JUMPBY(Z80LOCAL *s,int d) { s->pc += d; }
ACCESS(uint8_t,Z_IMM)(Z80LOCAL *s) { return FETCH(s->pc++); }
ACCESS(uint16_t,Z_IMM16)(Z80LOCAL *s) { uint16_t v = FETCH(s->pc);v |= FETCH((uint16_t)(s->pc + 1)) << 8;s->pc += 2;return v; }
#define JUMP(a)         Z_JUMP(s,a)
#define JUMPBY(d)       Z_JUMPBY(s,d)
#define IMM()           Z_IMM(s)
#define IMM16()         Z_IMM16(s)

ACCESS(uint16_t,Z_READ16)(Z80LOCAL *s,uint16_t a) { uint16_t v = READ(a);return v | (READ((uint16_t)(a + 1)) << 8); }
ACCESS(void,Z_WRITE16)(Z80LOCAL *s,uint16_t a,uint16_t d) { WRITE(a,d & 0xFF);WRITE((uint16_t)(a + 1),d >> 8); }
INLINE void Z__Attention(Z80LOCAL *s) { if (z80.irq | z80.nmi | z80.stop) s->limit = 0; }

#ifdef Z80_CONTEND

ACCESS(uint8_t,Z_INPORT)(Z80LOCAL *s,uint16_t p) {
    cycles += Z80_CONTEND_PORT(cycles,p) + 1;
    cycles += Z80_CONTEND_PORT_2(cycles,p) + 2;
    z80.elapsed = cycles++;z80.portPC = s->pc;
    uint8_t d = Z80_IN(p);
    _Attention();                                                                   // It might have asked for an interrupt.
    return d;
}
ACCESS(void,Z_OUTPORT)(Z80LOCAL *s,uint16_t p,uint8_t d) {
    cycles += Z80_CONTEND_PORT(cycles,p) + 1;
    z80.elapsed = cycles;z80.portPC = s->pc;
    Z80_OUT(p,d);
    cycles += Z80_CONTEND_PORT_2(cycles,p) + 3;
    _Attention();
}

#else

ACCESS(uint8_t,Z_INPORT)(Z80LOCAL *s,uint16_t p) {
    z80.elapsed = cycles;z80.portPC = s->pc;
    uint8_t d = Z80_IN(p);
    _Attention();
    return d;
}
ACCESS(void,Z_OUTPORT)(Z80LOCAL *s,uint16_t p,uint8_t d) { z80.elapsed = cycles;z80.portPC = s->pc;Z80_OUT(p,d);_Attention(); }

#endif

//
//      Those that only wait. The last time round is left to the instruction, for its flags.
//
#ifdef Z80_SPINS
#define SPIN_A          if (Z80_SPINS()) Z_SPIN(s,&A,0x20,0xFD,16);
#define SPIN_B          if (Z80_SPINS() && !Z80_IS_CONTENDED(IR)) Z_SPIN(s,&B,0xFE,0xFE,13);
ACCESS(void,Z_SPIN)(Z80LOCAL *s,uint8_t *count,uint8_t next,uint8_t last,int time) {
    const uint16_t end = s->pc + (time == 16);
    if (Z80_FETCH(s->pc) != next || Z80_FETCH(end) != last || Z80_IS_CONTENDED(end) || Z80_IS_CONTENDED((uint16_t)(s->pc - 1))) return;
    int times = (uint8_t)(*count - 1);
    if (cycles + times * time >= s->limit) times = (s->limit - cycles - 1) / time;
    if (s->limit <= cycles || times <= 0) return;
    *count -= times;cycles += times * time;s->r += (time == 16) ? times * 2 : times;
    WZ = s->pc - 1;
}
#else
#define SPIN_A
#define SPIN_B
#endif

INLINE void Z_PUSH(Z80LOCAL *s,uint16_t v) { WRITE((uint16_t)(SP - 1),v >> 8);SP -= 2;WRITE(SP,v & 0xFF); }
INLINE uint16_t Z_POP(Z80LOCAL *s) { uint16_t v = READ16(SP);SP += 2;return v; }

// *******************************************************************************************
//
//                                      Arithmetic
//
// *******************************************************************************************

//
//      a ^ b ^ result is the carry into each bit : into bit 4 is H, and there is an overflow if those
//      into bits 7 and 8 differ, which adding $80 leaves in bit 8.
//
#define OVERFLOW(c)     ((((c) + 0x80) >> 6) & FP)

INLINE void Z_ADD8(Z80LOCAL *s,uint8_t v) {
    unsigned r = A + v;
    unsigned c = A ^ v ^ r;
    F = z80SZ[r & 0xFF] | (r >> 8) | (c & FH) | OVERFLOW(c);
    A = r;
}

INLINE void Z_ADC8(Z80LOCAL *s,uint8_t v) {
    unsigned r = A + v + (F & FC);
    unsigned c = A ^ v ^ r;
    F = z80SZ[r & 0xFF] | (r >> 8) | (c & FH) | OVERFLOW(c);
    A = r;
}

INLINE void Z_SUB8(Z80LOCAL *s,uint8_t v) {
    unsigned r = A - v;
    unsigned c = A ^ v ^ r;
    F = z80SZ[r & 0xFF] | ((r >> 8) & FC) | FN | (c & FH) | OVERFLOW(c);
    A = r;
}

INLINE void Z_SBC8(Z80LOCAL *s,uint8_t v) {
    unsigned r = A - v - (F & FC);
    unsigned c = A ^ v ^ r;
    F = z80SZ[r & 0xFF] | ((r >> 8) & FC) | FN | (c & FH) | OVERFLOW(c);
    A = r;
}

INLINE void Z_CP8(Z80LOCAL *s,uint8_t v) {                                          // X and Y from the operand
    unsigned r = A - v;
    unsigned c = A ^ v ^ r;
    F = (z80SZ[r & 0xFF] & (FS | FZ)) | (v & (FX | FY)) | ((r >> 8) & FC) | FN | (c & FH) | OVERFLOW(c);
}

INLINE void Z_AND8(Z80LOCAL *s,uint8_t v) { A &= v;F = z80SZP[A] | FH; }
INLINE void Z_XOR8(Z80LOCAL *s,uint8_t v) { A ^= v;F = z80SZP[A]; }
INLINE void Z_OR8(Z80LOCAL *s,uint8_t v) { A |= v;F = z80SZP[A]; }

INLINE uint8_t Z_INC8(Z80LOCAL *s,uint8_t v) {
    uint8_t r = v + 1;
    F = (F & FC) | z80Inc[r];
    return r;
}

INLINE uint8_t Z_DEC8(Z80LOCAL *s,uint8_t v) {
    uint8_t r = v - 1;
    F = (F & FC) | z80Dec[r];
    return r;
}

INLINE uint16_t Z_ADD16(Z80LOCAL *s,uint16_t a,uint16_t b) {
    uint32_t r = a + b;
    F = (F & (FS | FZ | FP)) | ((r >> 16) & FC) | (((a ^ b ^ r) >> 8) & FH) | ((r >> 8) & (FX | FY));
    WZ = a + 1;
    return r;
}

INLINE uint16_t Z_ADC16(Z80LOCAL *s,uint16_t a,uint16_t b) {
    uint32_t r = a + b + (F & FC);
    F = ((r >> 8) & (FS | FX | FY)) | ((r & 0xFFFF) ? 0 : FZ) | ((r >> 16) & FC) |
            (((a ^ b ^ r) >> 8) & FH) | (((a ^ ~b) & (a ^ r) & 0x8000) >> 13);
    WZ = a + 1;
    return r;
}

INLINE uint16_t Z_SBC16(Z80LOCAL *s,uint16_t a,uint16_t b) {
    uint32_t r = a - b - (F & FC);
    F = ((r >> 8) & (FS | FX | FY)) | ((r & 0xFFFF) ? 0 : FZ) | ((r >> 16) & FC) | FN |
            (((a ^ b ^ r) >> 8) & FH) | (((a ^ b) & (a ^ r) & 0x8000) >> 13);
    WZ = a + 1;
    return r;
}

INLINE void Z_NEG(Z80LOCAL *s) { uint8_t v = A;A = 0;SUB8(v); }

INLINE void Z_DAA(Z80LOCAL *s) {
    uint8_t a = A,correct = 0,carry = F & FC,half;
    if ((F & FH) || (a & 0x0F) > 9) correct = 0x06;
    if (carry || a > 0x99) { correct |= 0x60;carry = FC; }
    if (F & FN) {
        half = ((F & FH) && (a & 0x0F) < 6) ? FH : 0;
        A = a - correct;
    } else {
        half = ((a & 0x0F) > 9) ? FH : 0;
        A = a + correct;
    }
    F = z80SZP[A] | half | carry | (F & FN);
}

INLINE void Z_CPL(Z80LOCAL *s) { A ^= 0xFF;F = (F & (FS | FZ | FP | FC)) | FH | FN | (A & (FX | FY)); }
//
//      SCF's X and Y are A's, and F's too if the last instruction didn't change it.
//
#define SETXY   (((s->q ^ F) | A) & (FX | FY))
INLINE void Z_SCF(Z80LOCAL *s) { F = (F & (FS | FZ | FP)) | SETXY | FC; }
INLINE void Z_CCF(Z80LOCAL *s) { F = ((F & (FS | FZ | FP | FC)) | ((F & FC) << 4) | SETXY) ^ FC; }

// *******************************************************************************************
//
//                                  Rotates, shifts and bits
//
// *******************************************************************************************

INLINE void Z_RLCA(Z80LOCAL *s) { A = (A << 1) | (A >> 7);F = (F & (FS | FZ | FP)) | (A & (FX | FY | FC)); }
INLINE void Z_RRCA(Z80LOCAL *s) { uint8_t c = A & 1;A = (A >> 1) | (c << 7);F = (F & (FS | FZ | FP)) | (A & (FX | FY)) | c; }
INLINE void Z_RLA(Z80LOCAL *s) { uint8_t c = A >> 7;A = (A << 1) | (F & FC);F = (F & (FS | FZ | FP)) | (A & (FX | FY)) | c; }
INLINE void Z_RRA(Z80LOCAL *s) { uint8_t c = A & 1;A = (A >> 1) | ((F & FC) << 7);F = (F & (FS | FZ | FP)) | (A & (FX | FY)) | c; }

INLINE uint8_t Z_RLC8(Z80LOCAL *s,uint8_t v) { uint8_t r = (v << 1) | (v >> 7);F = z80SZP[r] | (v >> 7);return r; }
INLINE uint8_t Z_RRC8(Z80LOCAL *s,uint8_t v) { uint8_t r = (v >> 1) | (v << 7);F = z80SZP[r] | (v & 1);return r; }
INLINE uint8_t Z_RL8(Z80LOCAL *s,uint8_t v) { uint8_t r = (v << 1) | (F & FC);F = z80SZP[r] | (v >> 7);return r; }
INLINE uint8_t Z_RR8(Z80LOCAL *s,uint8_t v) { uint8_t r = (v >> 1) | ((F & FC) << 7);F = z80SZP[r] | (v & 1);return r; }
INLINE uint8_t Z_SLA8(Z80LOCAL *s,uint8_t v) { uint8_t r = v << 1;F = z80SZP[r] | (v >> 7);return r; }
INLINE uint8_t Z_SRA8(Z80LOCAL *s,uint8_t v) { uint8_t r = (v >> 1) | (v & 0x80);F = z80SZP[r] | (v & 1);return r; }
INLINE uint8_t Z_SLL8(Z80LOCAL *s,uint8_t v) { uint8_t r = (v << 1) | 1;F = z80SZP[r] | (v >> 7);return r; }
INLINE uint8_t Z_SRL8(Z80LOCAL *s,uint8_t v) { uint8_t r = v >> 1;F = z80SZP[r] | (v & 1);return r; }

INLINE void Z__BITFlags(Z80LOCAL *s,int n,uint8_t v,uint8_t xy) {
    uint8_t f = (F & FC) | FH | (xy & (FX | FY));
    if (v & (1 << n)) { if (n == 7) f |= FS; } else f |= FZ | FP;
    F = f;
}
#define BIT(n,v)        _BITFlags(n,v,v)
#define BITMEM(n,v)     _BITFlags(n,v,z80.wz.b.h)                                   // X, Y from MEMPTR

INLINE void Z_LDAIR(Z80LOCAL *s) { F = (F & FC) | z80SZ[A] | (z80.iff2 ? FP : 0); }
INLINE uint8_t Z_INC_FLAGS(Z80LOCAL *s,uint8_t v) { F = (F & FC) | z80SZP[v];return v; }

INLINE void Z_RRD(Z80LOCAL *s) {
    uint8_t v = READ(HL);
    IDLE(HL,4);
    WRITE(HL,(A << 4) | (v >> 4));
    A = (A & 0xF0) | (v & 0x0F);
    F = (F & FC) | z80SZP[A];WZ = HL + 1;
}

INLINE void Z_RLD(Z80LOCAL *s) {
    uint8_t v = READ(HL);
    IDLE(HL,4);
    WRITE(HL,(v << 4) | (A & 0x0F));
    A = (A & 0xF0) | (v >> 4);
    F = (F & FC) | z80SZP[A];WZ = HL + 1;
}

INLINE void Z_EXAFAF(Z80LOCAL *s) {
    uint8_t a = A,f = F;
    A = z80.af_.b.h;F = z80.af_.b.l;
    z80.af_.b.h = a;z80.af_.b.l = f;
}
INLINE void Z_POPAF(Z80LOCAL *s) { uint16_t v = POP();A = v >> 8;F = v; }
INLINE void Z_EXX(Z80LOCAL *s) {
    uint16_t t;
    t = BC;BC = z80.bc_.w;z80.bc_.w = t;
    t = DE;DE = z80.de_.w;z80.de_.w = t;
    t = HL;HL = z80.hl_.w;z80.hl_.w = t;
}
INLINE void Z_HALT(Z80LOCAL *s) { z80.halted = true;s->limit = 0; }
INLINE void Z_IM(Z80LOCAL *s,int mode) { z80.im = mode; }
INLINE void Z_EI(Z80LOCAL *s) { z80.iff1 = z80.iff2 = z80.eiDelay = true;s->limit = 0; }

INLINE void Z_RETN(Z80LOCAL *s) { uint16_t pc = POP();JUMP(pc);WZ = pc;z80.iff1 = z80.iff2;s->limit = 0; } // (RETI is the same.)

// *******************************************************************************************
//
//                                    Block instructions
//
// *******************************************************************************************

//
//      One that repeats goes back two bytes, and X and Y are then from PC's high byte. (As David Banks, and others, have found.)
//
#define AGAIN(a) { \
    IDLE(a,5);EXTRA(5);JUMPBY(-2);WZ = PC + 1; \
    F = (F & ~(FX | FY)) | ((PC >> 8) & (FX | FY)); \
}

INLINE void Z__LDBlock(Z80LOCAL *s,int dir,bool repeat) {
    const uint8_t v = READ(HL);
    const uint16_t to = DE;
    WRITE(to,v);
    IDLE(to,2);
    HL += dir;DE += dir;BC--;
    const uint8_t n = v + A;
    F = (F & (FS | FZ | FC)) | (BC ? FP : 0) | (n & FX) | ((n << 4) & FY);
    if (repeat && BC != 0) AGAIN(to);
}

INLINE void Z__CPBlock(Z80LOCAL *s,int dir,bool repeat) {
    const uint16_t from = HL;
    const uint8_t v = READ(from),r = A - v;
    IDLE(from,5);
    HL += dir;BC--;WZ += dir;
    F = (F & FC) | FN | (z80SZ[r] & (FS | FZ)) | ((A ^ v ^ r) & FH) | (BC ? FP : 0);
    const uint8_t n = r - ((F & FH) ? 1 : 0);
    F |= (n & FX) | ((n << 4) & FY);
    if (repeat && BC != 0 && !(F & FZ)) AGAIN(from);
}

INLINE void Z__IOFlags(Z80LOCAL *s,uint8_t v,unsigned k) {
    F = z80SZ[B] | ((v >> 6) & FN) | (k > 0xFF ? (FH | FC) : 0) | (z80SZP[(k & 7) ^ B] & FP);
}

/**
 * @brief      INIR and the others, when they repeat : H and P are changed again, by what B is to be next.
 */
INLINE void Z__IOAgain(Z80LOCAL *s,uint8_t v,uint16_t a) {
    AGAIN(a);
    uint8_t p = B;
    if (F & FC) {
        const bool down = (v & 0x80) != 0;
        p = down ? B - 1 : B + 1;
        F = (F & ~FH) | (((B & 15) == (down ? 0 : 15)) ? FH : 0);
    }
    F ^= (z80SZP[p & 7] & FP) ^ FP;
}

INLINE void Z__INBlock(Z80LOCAL *s,int dir,bool repeat) {
    IDLE(IR,1);
    const uint8_t v = INPORT(BC);
    const uint16_t to = HL;
    WZ = BC + dir;
    WRITE(to,v);
    HL += dir;B--;
    _IOFlags(v,v + (uint8_t)(C + dir));
    if (repeat && B != 0) _IOAgain(v,to);
}

INLINE void Z__OUTBlock(Z80LOCAL *s,int dir,bool repeat) {
    IDLE(IR,1);
    const uint8_t v = READ(HL);
    B--;
    OUTPORT(BC,v);
    HL += dir;
    WZ = BC + dir;
    _IOFlags(v,v + L);
    if (repeat && B != 0) _IOAgain(v,BC);
}

#define LDI()   _LDBlock(1,false)
#define LDD()   _LDBlock(-1,false)
#define LDIR()  _LDBlock(1,true)
#define LDDR()  _LDBlock(-1,true)
#define CPI()   _CPBlock(1,false)
#define CPD()   _CPBlock(-1,false)
#define CPIR()  _CPBlock(1,true)
#define CPDR()  _CPBlock(-1,true)
#define INI()   _INBlock(1,false)
#define IND()   _INBlock(-1,false)
#define INIR()  _INBlock(1,true)
#define INDR()  _INBlock(-1,true)
#define OUTI()  _OUTBlock(1,false)
#define OUTD()  _OUTBlock(-1,false)
#define OTIR()  _OUTBlock(1,true)
#define OTDR()  _OUTBlock(-1,true)

//
//      Each unprefixed instruction ends by going straight to the next one's code : the processor
//      guesses where a jump goes by where it is, so it is right more often than with one for all.
//
#define OP(n)   op_##n: case n:
#ifdef Z80_CONTEND
#define NEXT    goto next                                                           // (With its wait, this would be too big for each.)
#else
#define NEXT    { if (cycles >= s->limit) goto stopped; s->r++;opcode = OPCODE(PC++);goto *where[opcode]; }
#endif

// *******************************************************************************************
//
//                                      The run loop
//
// *******************************************************************************************

/**
 * @brief      Take an interrupt, if there is one and it can be.
 *
 * @return     T-states it took, 0 if none.
 */
INLINE int _Z80Interrupt(Z80LOCAL *s) {
    z80.elapsed = cycles;
    if (z80.nmi) {
        z80.nmi = z80.halted = z80.iff1 = false;
        s->r++;s->q = 0;
        WAIT(PC,5);
        PUSH(PC);
        JUMP(0x0066);WZ = 0x0066;
        return TIMED(11);
    }
    if (!z80.irq || !z80.iff1 || z80.eiDelay) return 0;
    z80.halted = z80.iff1 = z80.iff2 = false;
    s->r++;s->q = 0;
    const uint8_t vector = Z80_ACKNOWLEDGE();
    #ifdef Z80_CONTEND
    cycles += 7;
    #endif
    PUSH(PC);
    if (z80.im == 2) {
        uint16_t pc = READ16((z80.i << 8) | vector);
        JUMP(pc);WZ = pc;
        return TIMED(19);
    }
    JUMP(0x38);WZ = 0x38;                                                           // IM 1, and IM 0 : the bus is $FF, RST 38
    return TIMED(13);
}

/**
 * @brief      Run instructions for (at least) a number of T-states.
 *
 * @param[in]  cyclesWanted  T-states to run
 *
 * @return     T-states run.
 */
int Z80_NAME(int cyclesWanted) {
    Z80LOCAL local = { .a = z80.af.b.h,.f = z80.af.b.l,.q = z80.q,.r = z80.r };
    Z80LOCAL *s = &local;
    uint16_t ea;
    JUMP(z80.pc);
    static const void *const labels[256] = {
        #include "../src/z80_labels.h"
    };
    const void *const *where = labels;
    __asm__("" : "+r"(where));                                                      // (Kept in a register, not made each time.)
    z80.stop = false;
    while (cycles < cyclesWanted && !z80.stop) {
        #ifdef Z80_INT_FROM_R
        z80.irq = z80.iff1 && !((s->r - 1) & 0x40);
        #endif
        if (z80.irq | z80.nmi) cycles += _Z80Interrupt(s);
        s->limit = cyclesWanted;
        #ifdef Z80_INT_FROM_R
        if (z80.iff1) {
            s->limit = 0;                                                           // Look after each instruction
            if (z80.halted) {                                                       // One NOP. (After EI : HALT the interrupt can come.)
                WAIT(PC,4);DONE(4);s->r++;z80.eiDelay = false;
                continue;
            }
        }
        #endif
        if (z80.eiDelay) { z80.eiDelay = false;s->limit = 0; }                      // After EI : just one instruction
        if (z80.halted) {                                                           // HALT : NOPs, to the end
            #ifdef Z80_CONTEND
            if (Z80_IS_CONTENDED(PC)) {
                while (cycles < cyclesWanted) { WAIT(PC,4);s->r++; }
                break;
            }
            #endif
            const int n = (cyclesWanted - cycles + 3) / 4;                          // (An interrupt can only come between calls.)
            s->r += n;cycles += n * 4;
            break;
        }
        #ifdef CPU_DEBUGGER
        if (z80.breakEnabled) {
            if (PC == z80.breakAddress[0] || PC == z80.breakAddress[1]) { z80.breakHit = true;break; }
            s->limit = 0;                                                           // Look before each instruction
        }
        #endif
        //
        //      Whatever needs one of those looked at again sets the limit to 0, so there is nothing
        //      to check in here.
        //
        do {
            s->r++;
            uint8_t opcode = OPCODE(PC++);
            switch (opcode) {
                #include "../src/z80_main.h"
                OP(0xCB)                                                            // CB : bit instructions
                    opcode = OPCODE(PC++);s->r++;
                    ea = HL;
                    switch (opcode) {
                        #include "../src/z80_cb.h"
                    }
                    break;
                OP(0xED)                                                            // ED : the others
                    opcode = OPCODE(PC++);s->r++;
                    switch (opcode) {
                        #include "../src/z80_ed.h"
                        default:
                            DONE(8);KEEP;break;                                     // (NOP)
                    }
                    break;
                OP(0xDD)                                                            // DD and FD : IX and IY
                OP(0xFD) {
                    Z80PAIR *xy = (opcode == 0xDD) ? &z80.ix : &z80.iy;
                    #define XY  (*xy)
                    const int first = cycles;
                    opcode = OPCODE(PC++);s->r++;
                    if (opcode == 0xCB) {                                           // DD CB d op
                        ea = (uint16_t)(XY.w + (int8_t)IMM());WZ = ea;
                        opcode = IMM();
                        IDLE(PC - 1,2);
                        switch (opcode) {
                            #include "../src/z80_indexcb.h"
                        }
                        break;
                    }
                    switch (opcode) {
                        #include "../src/z80_index.h"
                        default:                                                    // Not indexed : the prefix is
                            cycles = first;DONE(4);KEEP;                            // a NOP, the instruction runs
                            JUMPBY(-1);s->r--;                                      // as it is next time round,
                            z80.eiDelay = true;s->limit = 0;                        // before any interrupt.
                            break;
                    }
                    #undef XY
                    break;
                }
            }
            #ifdef Z80_CONTEND
            next: ;
            #endif
        } while (cycles < s->limit);
        #ifndef Z80_CONTEND
        stopped: ;
        #endif
    }
    z80.pc = PC;z80.af.b.h = A;z80.af.b.l = F;z80.r = s->r;z80.q = s->q;
    z80.totalCycles += cycles;
    return cycles;
}

#undef A
#undef F
#undef B
#undef C
#undef D
#undef E
#undef H
#undef L
#undef BC
#undef DE
#undef HL
#undef SP
#undef PC
#undef IR
#undef AF
#undef WZ
#undef cycles
#undef WAIT
#undef IDLE
#undef DONE
#undef EXTRA
#undef TIMED
#undef FLAGS
#undef KEEP
#undef INLINE
#undef FETCH
#undef OPCODE
#undef READ
#undef WRITE
#undef READ16
#undef WRITE16
#undef INPORT
#undef OUTPORT
#undef _Attention
#undef SPIN_A
#undef SPIN_B
#undef PUSH
#undef POP
#undef ADD8
#undef ADC8
#undef SUB8
#undef SBC8
#undef CP8
#undef AND8
#undef XOR8
#undef OR8
#undef INC8
#undef DEC8
#undef ADD16
#undef ADC16
#undef SBC16
#undef NEG
#undef DAA
#undef CPL
#undef SCF
#undef CCF
#undef RLCA
#undef RRCA
#undef RLA
#undef RRA
#undef RLC8
#undef RRC8
#undef RL8
#undef RR8
#undef SLA8
#undef SRA8
#undef SLL8
#undef SRL8
#undef _BITFlags
#undef LDAIR
#undef INC_FLAGS
#undef RRD
#undef RLD
#undef EXAFAF
#undef POPAF
#undef EXX
#undef HALT
#undef IM
#undef EI
#undef RETN
#undef _LDBlock
#undef _CPBlock
#undef _IOFlags
#undef _IOAgain
#undef _INBlock
#undef _OUTBlock
#undef JUMP
#undef JUMPBY
#undef IMM
#undef IMM16
#undef OVERFLOW
#undef SETXY
#undef BIT
#undef BITMEM
#undef AGAIN
#undef LDI
#undef LDD
#undef LDIR
#undef LDDR
#undef CPI
#undef CPD
#undef CPIR
#undef CPDR
#undef INI
#undef IND
#undef INIR
#undef INDR
#undef OUTI
#undef OUTD
#undef OTIR
#undef OTDR
#undef OP
#undef NEXT
