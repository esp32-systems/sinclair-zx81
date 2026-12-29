#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      picture.py
#       Purpose :   Tests the picture and the timing : where it is, SLOW and FAST, 50Hz and 60Hz, high resolution, and character boards.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       picture.py [port]                      It needs build/zx81 and z80asm, and uses this port (18510)
#
#       The display is 352 dots by 240 lines, with the ROM's 256 by 192 from 48,24. The pictures are compared dot by dot with what the
#       program put in the memory.
#
# *******************************************************************************************
# *******************************************************************************************

import os,random,subprocess,sys,tempfile,time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [ os.path.join(HERE,".."),os.path.join(HERE,"..","..","scripts") ]
from program import *
import program,control

port = int(sys.argv[1]) if len(sys.argv) > 1 else 18510
LEFT,TOP = 48,24

def Text(r,font = None,isInverse = False):                                          # What the picture should be, from the display file
    font = r.dump[0x1E00:0x2000] if font is None else font
    dots = [ [ 0 ] * 352 for i in range(240) ]
    at = r.dump[0x400C] | (r.dump[0x400D] << 8)
    for row in range(24):
        at += 1;x = 0
        while r.dump[at] != 0x76:
            c = r.dump[at]
            for y in range(8):
                b = font[(c & 63) * 8 + y] ^ (255 if c & 128 else 0)
                for i in range(8): dots[TOP + row * 8 + y][LEFT + x * 8 + i] = (b >> (7 - i)) & 1
            at += 1;x += 1
    return dots

def Different(a,b): return sum(p != q for r,s in zip(a,b) for p,q in zip(r,s))

EVERY = Program({ 10:"{FOR}I=0{TO}63",20:"{PRINT}{CHR$}I;{CHR$}(I+128);",30:"{NEXT}I",40:"{GOTO}40" })
r = Run("-load","CARD/a.p","-frames","700",files = { "a.p" : EVERY })
Check("Every character, and where the picture is",Different(Picture(r.shot),Text(r)) == 0,Different(Picture(r.shot),Text(r)))
r = Run("-load","CARD/a.p","-inverse","-frames","700",files = { "a.p" : EVERY })
Check("The same, white on black",all(p != q for a,b in zip(Picture(r.shot),Text(r)) for p,q in zip(a,b)))
for options in ([ "-60hz" ],[ "-60hz","-ram","1K" ],[ "-ram","2K" ]):
    r = Run("-type","p6*7\\n","-frames","700",*options)
    Check("PRINT 6*7's picture with " + " ".join(options),r.text.startswith("42 ") and Different(Picture(r.shot),Text(r)) == 0,Different(Picture(r.shot),Text(r)))

r = Run("-load","CARD/a.p","-frames","900",files = { "a.p" : Program({ 10:"{FAST}",20:"{PRINT}\"FAST\"",30:"{GOTO}30" }) })
Check("Nothing is shown while a program runs in FAST",sum(map(sum,Picture(r.shot))) == 0 and r.text.startswith("FAST "),r.text)
r = Run("-load","CARD/a.p","-frames","900",files = { "a.p" : Program({ 10:"{FAST}",20:"{PRINT}\"FAST\"",30:"{PAUSE}30000" }) })
Check("but it is in a PAUSE",Different(Picture(r.shot),Text(r)) == 0 and r.text.startswith("FAST "),Different(Picture(r.shot),Text(r)))

#
#       Time : how long a frame is, and how many times a loop goes round in 10 seconds. (Those in FAST and SLOW were measured in MAME too.)
#
COUNT = Program({ 5:"{IF}{PEEK}16507=0{THEN}{FAST}",10:"{LET}A=0",20:"{LET}A=A+1",30:"{POKE}16507,A-256*{INT}(A/256)",40:"{POKE}16508,{INT}(A/256)",50:"{GOTO}20" })
def Counted(isFast,*options):
    with tempfile.TemporaryDirectory() as card:
        data = bytearray(COUNT)
        data[16507 - 0x4009] = 0 if isFast else 1                                   # (Two bytes that the ROM doesn't use)
        with open(card + "/a.p","wb") as f: f.write(data)
        process = subprocess.Popen([ EMULATOR,"-storage",card,"-headless","-speed","0","-control",str(port),"-load",card + "/a.p" ] + list(options),
                                   stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = ENVIRONMENT)
        for i in range(50):
            try: link = control.Link("tcp:localhost:{0}".format(port));break
            except control.ControlError: time.sleep(0.1)
        def Now():
            link.Command("PAUSE")
            return int(link.Command("PORTS").split()[9],16),int.from_bytes(bytes.fromhex(link.Command("PEEK","407B","2")),"little"),int(link.Command("STATUS").split()[2],16)
        def Frames(n):
            link.Command("RUN","{0:X}".format(n))
            while int(link.Command("STATUS").split()[1],16): time.sleep(0.002)
        link.Command("PAUSE");Frames(600)
        first = Now();Frames(500);last = Now()
        process.terminate();process.wait()
    cycles,count,frames = [ b - a for a,b in zip(first,last) ]
    return cycles / frames,count * 3250000 / cycles

for options,length in (([],310 * 207),([ "-60hz" ],262 * 207)):
    frame,slow = Counted(False,*options)
    print("        A frame is {0:.1f} T-states, and the loop goes round {1:.3f} times a second in SLOW".format(frame,slow))
    Check("A frame is {0} T-states{1}".format(length," at 60Hz" if options else ""),abs(frame - length) < 1,frame)
frame,fast = Counted(True)
print("        In FAST it goes round {0:.3f} times a second".format(fast))

#
#       High resolution, by a program that has the ROM call it for the picture (by IX), and runs 32 NOPs for each line. Each line is
#       207 T-states, without interrupts. It has the RAM at 4000 answer for I and R : a picture of random dots, at 6000.
#
HIRES = """
        ld      ix,show
wait:   jr      wait
show:   ld      b,7
delay:  djnz    delay
        dec     b
        ld      hl,6000h
        ld      de,32
        ld      b,192
line:   ld      a,h             ; 4
        ld      i,a             ; 9
        ld      a,l             ; 4
        call    dots + 8000h    ; 17
        add     hl,de           ; 11
        dec     b               ; 4
        jp      nz,line         ; 10
        call    0292h           ; back to the program, with NMIs, for the lines below
        call    0220h           ; the frame's sync, and the lines above
        ld      ix,show
        jp      02a4h
dots:   ld      r,a             ; 9
        ds      32              ; 128
        ret     nz              ; 11
"""
def HighResolution(source,picture,address):
    program = Program({ 1:Assemble(source),10:"{RAND}{USR}16514" })
    program += bytes(address - 0x4009 - len(program)) + picture                     # (E_LINE is after it, so that it is loaded.)
    program = bytearray(program)
    end = 0x4009 + len(program)
    program[0x4014 - 0x4009:0x4016 - 0x4009] = end.to_bytes(2,"little")
    return Run("-load","CARD/a.p","-frames","900",files = { "a.p" : bytes(program) })

def Found(r,picture):                                                               # Where on the display the picture is
    dots = [ "".join(map(str,row)) for row in Picture(r.shot) ]
    rows = [ "".join("{0:08b}".format(b) for b in picture[y * 32:y * 32 + 32]) for y in range(192) ]
    for y in range(240 - 192 + 1):
        x = dots[y].find(rows[0])
        if x >= 0: return x,y,sum(dots[y + i][x:x + 256] != rows[i] for i in range(192))
    return None
random.seed(81)
noise = bytes(random.randrange(256) for i in range(192 * 32))
r = HighResolution(HIRES,noise,0x6000)
found = Found(r,noise)
print("        WRX's picture is at {0}".format(found))
Check("WRX high resolution : 192 lines of random dots",found is not None and found[2] == 0,found)
program.Finish()
