#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      board.py
#       Purpose :   Makes the programs for trying it on the board.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       board.py <directory>                   It needs z80asm
#
#       wrx.p         High resolution : rings, that should be round, smooth and still. SPACE does nothing
#       zonx.p        The ZonX plays an A, 440Hz, for as long as it runs
#       bm3.p         Times itself in SLOW, by the ZX81's own count of frames. It should say 65.8 seconds, as it takes a frame to be a fiftieth, after 65
#       fast.p        The same in FAST, by a clock : the display is blank for 16 seconds
#       print.p       LPRINT and COPY. What they print is in printer.pbm
#
# *******************************************************************************************
# *******************************************************************************************

import os,sys
from program import Assemble,HIRES,HighProgram,Program

def Rings():                                                                        # 192 lines of 32 bytes
    out = bytearray()
    for y in range(192):
        bits = "".join("1" if int(((x - 128) ** 2 + (y - 96) ** 2) ** 0.5) % 12 < 3 else "0" for x in range(256))
        out += bytes(int(bits[i:i + 8],2) for i in range(0,256,8))
    return bytes(out)

LOOP = { 100:"{LET}K=0",110:"{LET}K=K+1",120:"{LET}A=K/K*K+K-K",130:"{IF}K<1000{THEN}{GOTO}110" }
ZONX = Assemble("ld hl,list\nld b,4\nloop: ld a,(hl)\nout (0dfh),a\ninc hl\nld a,(hl)\nout (0fh),a\ninc hl\ndjnz loop\nret\nlist: db 0,231,1,0,7,62,8,15\n")
files = {
    "wrx.p" : HighProgram(HIRES,Rings(),0x6000),
    "zonx.p" : Program({ 1:ZONX,10:"{RAND}{USR}16514",20:"{PRINT}\"A : 440HZ\"",30:"{GOTO}30" }),
    "bm3.p" : Program({ 10:"{SLOW}",20:"{PRINT}\"START\"",30:"{POKE}16437,255",40:"{POKE}16436,255",**LOOP,         # FRAMES counts down
                        200:"{PRINT}(65535-{PEEK}16436-256*{PEEK}16437)/50;\" SECONDS\"" }),
    "fast.p" : Program({ 10:"{FAST}",**LOOP,200:"{SLOW}",210:"{PRINT}\"READY\"" }),
    "print.p" : Program({ 10:"{FOR}I=1{TO}5",20:"{LPRINT}\"LINE \";I",30:"{PRINT}\"COPIED \";I",40:"{NEXT}I",50:"{COPY}" })
}
for name,data in files.items():
    with open(os.path.join(sys.argv[1],name),"wb") as f: f.write(data)
