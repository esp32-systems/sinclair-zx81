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
#       Time. How long a frame is, against MAME 0.289, where it is 64155.3 T-states, and 54218.5 at 60Hz. This is 7 or 8 longer, as MAME's
#       ULA doesn't start its line again at an interrupt, and the real one does : see hardware.md. So 10 are allowed.
#
#       How fast a program is, against a real ZX81 : BM3 of Personal Computer World's benchmarks, which it printed as 65.3 seconds in SLOW
#       and 16.4 in FAST. They were timed by hand, so 3% is allowed. (MAME's SLOW is 9% quicker, as its NMI holds up the Z80 for less.)
#
BENCHMARK = { 20:"{POKE}16507,5",30:"{LET}K=0",40:"{LET}K=K+1",45:"{LET}A=K/K*K+K-K",50:"{IF}K<1000{THEN}{GOTO}40",60:"{POKE}16507,6",70:"{GOTO}70" }
class Timed:                                                                        # One that is run a frame at a time. 16507 isn't used by the ROM
    def __init__(self,program,*options):
        self.card = tempfile.TemporaryDirectory()
        with open(self.card.name + "/a.p","wb") as f: f.write(program)
        self.process = subprocess.Popen([ EMULATOR,"-storage",self.card.name,"-headless","-speed","1","-control",str(port),"-load",self.card.name + "/a.p" ]
                                        + list(options),stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = ENVIRONMENT)
        for i in range(50):
            try: self.link = control.Link("tcp:localhost:{0}".format(port));break
            except control.ControlError: time.sleep(0.1)
        self.link.Command("PAUSE");self.link.Command("SPEED","0")
    def Frames(self,n):
        self.link.Command("RUN","{0:X}".format(n))
        while int(self.link.Command("STATUS").split()[1],16): time.sleep(0.0005)
    def Now(self): return int(self.link.Command("PORTS").split()[9],16)
    def Until(self,value):
        for i in range(10000):
            if int(self.link.Command("PEEK","407B","1"),16) == value: return self.Now()
            self.Frames(1)
        raise Exception("It never got there")
    def Close(self):
        self.process.terminate();self.process.wait();self.card.cleanup()

for options,length in (([],64155.3),([ "-60hz" ],54218.5)):
    m = Timed(Program(BENCHMARK),*options)
    m.Until(5);first = m.Now();m.Frames(200)
    frame = (m.Now() - first) / 200
    m.Close()
    Check("A frame is {0:.0f} T-states{1}, and {2} in MAME".format(frame," at 60Hz" if options else "",length),abs(frame - length) <= 10,frame)
for mode,real in (("SLOW",65.3),("FAST",16.4)):
    m = Timed(Program({ 10:"{" + mode + "}",**BENCHMARK }))
    first = m.Until(5)
    took = (m.Until(6) - first) / 3250000
    m.Close()
    Check("BM3 takes {0:.1f} seconds in {1}, and {2} on a real one".format(took,mode,real),abs(took / real - 1) < 0.03,took)

#       Turbo : the picture mustn't change, and a program has to be a lot quicker.
r = Run("-type","p6*7\\n","-frames","700","-turbo","-speed","1")
Check("The picture in turbo",r.text.startswith("42 ") and Different(Picture(r.shot),Text(r)) == 0,Different(Picture(r.shot),Text(r)))
m = Timed(Program({ 10:"{SLOW}",**BENCHMARK }),"-turbo")
m.link.Command("SPEED","1")
first = m.Until(5);took = (m.Until(6) - first) / 3250000
m.Close()
Check("BM3 in SLOW takes {0:.1f} seconds in turbo".format(took),took < 20,took)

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
def HighResolution(source,picture,address,*options):
    program = Program({ 1:Assemble(source),10:"{RAND}{USR}16514" })
    program += bytes(address - 0x4009 - len(program)) + picture                     # (E_LINE is after it, so that it is loaded.)
    program = bytearray(program)
    end = 0x4009 + len(program)
    program[0x4014 - 0x4009:0x4016 - 0x4009] = end.to_bytes(2,"little")
    return Run("-load","CARD/a.p","-frames","900",*options,files = { "a.p" : bytes(program) })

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

#       The same, in 8K of RAM at 2000, which has to be copied there
COPIED = HIRES.replace("        ld      ix,show\nwait:","        ld      hl,6000h\n        ld      de,2000h\n        ld      bc,6144\n        ldir\n        ld      ix,show\nwait:",1)
r = HighResolution(COPIED.replace("ld      hl,6000h\n        ld      de,32","ld      hl,2000h\n        ld      de,32"),noise,0x6000,"-chars","8K RAM")
found = Found(r,noise)
Check("The same in 8K of RAM at 2000",found is not None and found[2] == 0,found)

#
#       Character boards. Random characters are copied to the board, and every code printed.
#
def Board(name,address,i,used):
    code = Assemble("ld hl,6000h\nld de,{0}\nld bc,1024\nldir\nld a,{1}\nld i,a\nret\n".format(address,i))
    program = Program({ 1:code,10:"{RAND}{USR}16514",20:"{FOR}I=0{TO}63",30:"{PRINT}{CHR$}I;{CHR$}(I+128);",40:"{NEXT}I",50:"{GOTO}50" })
    font = noise[:1024]
    program = bytearray(program + bytes(0x6000 - 0x4009 - len(program)) + font)
    program[0x4014 - 0x4009:0x4016 - 0x4009] = (0x4009 + len(program)).to_bytes(2,"little")
    r = Run("-load","CARD/a.p","-chars",name,"-frames","900",files = { "a.p" : bytes(program) })
    expected = Text(r,font)
    if used == 128:                                                                 # Inverse ones have their own
        both = [ Text(r,font[:512]),Text(r,font[512:]) ]
        at = r.dump[0x400C] | (r.dump[0x400D] << 8)
        for row in range(24):
            at += 1;x = 0
            while r.dump[at] != 0x76:
                n = r.dump[at] >> 7
                for y in range(8): expected[TOP + row * 8 + y][LEFT + x * 8:LEFT + x * 8 + 8] = both[n][TOP + row * 8 + y][LEFT + x * 8:LEFT + x * 8 + 8]
                at += 1;x += 1
    wrong = Different(Picture(r.shot),expected)
    Check("A board with {0} characters : {1}".format(used,name),wrong == 0,wrong)
Board("64",0x2000,0x20,64)
Board("chr$128",0x2000,0x21,128)
Board("qs",0x8400,0x1E,128)
program.Finish()
