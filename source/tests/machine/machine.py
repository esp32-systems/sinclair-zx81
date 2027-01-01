#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   Tests the machine : BASIC on each ROM and memory, every key, joysticks, the ZonX, the printer, and the emulator's keys.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       machine.py [port]                      It needs build/zx81, and uses five ports from this one (18500)
#
#       A ROM that isn't in build/roms/sinclair-zx81 is passed over, and it says so.
#
# *******************************************************************************************
# *******************************************************************************************

import os,struct,subprocess,sys,tempfile,time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [ os.path.join(HERE,".."),os.path.join(HERE,"..","..","scripts") ]
from program import *
import program,control

port = int(sys.argv[1]) if len(sys.argv) > 1 else 18500
ROMS = { "3rd":"zx81b.rom","2nd":"zx81a.rom","1st":"zx81.rom" }

for rom,name in ROMS.items():
    if not os.path.exists(os.path.join(os.path.dirname(EMULATOR),"roms","sinclair-zx81",name)): print("There is no " + name + " to try");continue
    r = Run("-rom",rom,"-type","p6*7\\n","-frames","500")
    Check("PRINT 6*7 with the {0} edition".format(rom),r.text.startswith("42 ") and "0/0" in r.text,r.text)

#       Where BASIC finds the end of the memory : RAMTOP, which is at 16388
for size,top in (("1K",17408),("2K",18432),("16K",32768),("32K",32768),("48K",32768)): # (The ROM doesn't look further than 32768.)
    r = Run("-ram",size,"-type","p{P} 16388+256*{P} 16389\\n".replace("{P}","\\fo") ,"-frames","700")
    Check("RAMTOP with " + size,r.text.startswith(str(top) + " "),r.text)
HIGH = Assemble("ld hl,8000h\nld (hl),12h\nld a,0c0h\nld h,a\nld (hl),34h\nld hl,4000h\nld b,(hl)\nld a,(8000h)\nld c,a\nret\n")
for size,wanted in (("16K",0x34),("32K",0x12),("48K",0x12)):
    r = Run("-load","CARD/a.p","-ram",size,"-frames","900",files = { "a.p" : Program({ 1:HIGH,10:"{PRINT}{USR}16514",20:"{STOP}" }) })
    value = int(r.text.split()[0]) if r.text.split()[0].isdigit() else -1
    high = value >> 8 == 0x34                                                       # C000 is 4000 again
    Check("What is at 8000 and C000 with " + size,(size == "16K" and high) or (value & 255 == wanted and high == (size != "48K")),value)

#
#       Keys, by a program that keeps the eight rows at $5000. (With no NMIs)
#
KEYS = bytes.fromhex("D3FDF321005001FEFEED78E61F7723CB0038F618EE")
USB = { "\n":0x28," ":0x2C,"shift":0xE1,".":0x37,"0":0x27 }
for i in range(26): USB[chr(65 + i)] = 4 + i
for i in range(9): USB[chr(49 + i)] = 0x1E + i
ROWS = [ [ "shift","Z","X","C","V" ],list("ASDFG"),list("QWERT"),list("12345"),list("09876"),list("POIUY"),[ "\n","L","K","J","H" ],[ " ",".","M","N","B" ] ]
def Held(*keys):                                                                    # What the rows are then
    expected = bytearray(b"\x1F" * 8)
    for r,row in enumerate(ROWS):
        for key in keys:
            if key in row: expected[r] &= ~(1 << row.index(key))
    return bytes(expected)

class Machine:                                                                      # One that runs that program
    count = 0
    def __init__(self,card,*args):
        n = self.port = port + Machine.count % 5
        Machine.count += 1
        self.process = subprocess.Popen([ EMULATOR,"-storage",card,"-headless","-speed","0","-control",str(n) ] + list(args),
                                        stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = ENVIRONMENT)
        for i in range(50):
            try:
                self.link = control.Link("tcp:localhost:{0}".format(n))
                break
            except control.ControlError: time.sleep(0.1)
        self.link.Command("PAUSE")
        self.link.Command("POKE","6000",KEYS.hex())
        self.link.Command("SETREG","PC","6000")
        self.Frames(5)
    def Frames(self,n):
        self.link.Command("RUN","{0:X}".format(n))
        while int(self.link.Command("STATUS").split()[1],16): time.sleep(0.002)
    def Read(self): return bytes.fromhex(self.link.Command("PEEK","5000","8"))
    def Press(self,modifiers,*codes):
        self.link.Command("KEYS","{0:X}".format(modifiers),"".join("{0:02X}".format(c) for c in codes))
        self.Frames(3)
    def Close(self):
        self.process.terminate()
        self.process.wait()

with tempfile.TemporaryDirectory() as card:
    m = Machine(card)
    link = m.link
    wrong = [] if m.Read() == Held() else [ "none" ]
    for row in ROWS:
        for key in row:
            if key == "shift": m.Press(2,0)
            else: m.Press(0,USB[key])
            if m.Read() != Held(key): wrong.append(key + " " + m.Read().hex())
    Check("All 40 keys",not wrong,wrong)
    wrong = []
    #       A PC's keys, by what they show, and what a ZX81 presses for that
    for name,modifiers,code,keys in (("Up",0,0x52,"7"),("Down",0,0x51,"6"),("Left",0,0x50,"5"),("Right",0,0x4F,"8"),("Backspace",0,0x2A,"0"),
                                     ("Tab",0,0x2B,"\n"),("`",0,0x35,"9"),("Insert",0,0x49,"1"),(",",0,0x36,"."),("<",2,0x36,"N"),(">",2,0x37,"M"),
                                     ("quote",2,0x34,"P"),(";",0,0x33,"X"),(":",2,0x33,"Z"),("-",0,0x2D,"J"),("=",0,0x2E,"L"),("+",2,0x2E,"K"),
                                     ("/",0,0x38,"V"),("?",2,0x38,"C"),("(",0,0x2F,"I"),(")",0,0x30,"O"),("*",0,0x31,"B")):
        m.Press(modifiers,code)
        if m.Read() != Held("shift",*keys): wrong.append(name + " " + m.Read().hex())
    Check("A PC's other keys",not wrong,wrong)
    m.Press(0)
    m.Close()
    for name,keys in (("cursor","58760"),("qaop","OPQA "),("ZMK_^","ZMK \n")):       # Left, right, up, down, fire
        m = Machine(card,"-joystick",name)
        wrong = []
        for bit,key in zip((4,8,1,2,16),keys):                                      # control.py's bits
            m.link.Command("JOYSTICK","{0:X}".format(bit))
            m.Frames(3)
            if m.Read() != Held(key): wrong.append((key,m.Read().hex()))
        Check("The " + name + " joystick",not wrong,wrong)
        m.Close()

#
#       The ZonX, playing an A : 440Hz is 231 at 1.625MHz / 16
#
def Frequency(samples):                                                             # Of the last second
    left = struct.unpack("<%dh" % (len(samples) // 2),samples)[0::2][-48000:]
    middle = (max(left) + min(left)) / 2
    ups = [ i for i in range(len(left) - 1) if left[i] < middle <= left[i + 1] ]
    return 0 if len(ups) < 20 else (len(ups) - 1) * 48000 / (ups[-1] - ups[0])
SOUND = Assemble("ld hl,list\nld b,4\nloop: ld a,(hl)\nout (0dfh),a\ninc hl\nld a,(hl)\nout (0fh),a\ninc hl\ndjnz loop\nret\nlist: db 0,231,1,0,7,62,8,15\n")
r = Run("-load","CARD/a.p","-frames","700",files = { "a.p" : Program({ 1:SOUND,10:"{RAND}{USR}16514",20:"{GOTO}20" }) })
Check("The ZonX plays 440Hz",abs(Frequency(r.samples) - 440) < 3,Frequency(r.samples))

#       The printer : LPRINT, and COPY, compared with the ROM's characters
r = Run("-load","CARD/a.p","-frames","900",files = { "a.p" : Program({ 10:"{LPRINT}\"HELLO 42\"",20:"{PRINT}\"SCREEN\"",30:"{COPY}",40:"{STOP}" }) },keep = [ "printer.pbm" ])
paper = r.kept.get("printer.pbm",b"")
Check("LPRINT makes 8 lines, and COPY 176, as it is only of 22 rows",paper[:3] == b"P4\n" and paper.split(b"\n")[1].split() == [ b"256",b"184" ],paper[:20])
if paper:
    rows = paper.split(b"\n",2)[2]
    font = r.dump[0x1E00:0x2000]
    def Printed(text,row): return all(rows[(row * 8 + y) * 32 + x] == font[c * 8 + y] for x,c in enumerate(Characters(text)) for y in range(8))
    Check("What is on the paper",Printed("HELLO 42",0) and Printed("SCREEN ",1),rows[:64].hex())

#
#       The emulator's own keys, each down and up again within one frame, so that nobody sees it held.
#
with tempfile.TemporaryDirectory() as card:
    m = Machine(card)
    link = m.link
    def Tap(*codes,modifiers = 0):                                                  # All sent at once
        words = [ word for code in codes for word in ("KEYS {0:X} {1:02X}".format(modifiers,code),"KEYS 0") ]
        link._Send(("\n".join(words) + "\n").encode())
        for word in words: link._ReadLine(5)
    def Count(): return int(link.Command("STATUS").split()[2],16)
    def IsStopped():
        time.sleep(0.05)
        before = Count()
        time.sleep(0.1)
        return Count() == before
    def PC(): return int(link.Command("REGS").split()[7],16)
    SCROLL,F11,ESCAPE,F5,F7,F12,M = 0x47,0x44,0x29,0x3E,0x40,0x45,0x10
    link.Command("SPEED","1");link.Command("RESUME")
    wrong = [] if not IsStopped() else [ "at the start" ]
    for i in range(10):
        time.sleep(0.007 * i)
        Tap(SCROLL)
        if not IsStopped(): wrong.append("stop {0}".format(i))
        Tap((SCROLL,F5,ESCAPE)[i % 3])
        if IsStopped(): wrong.append("run {0}".format(i));Tap(F5)
    Check("Quick taps of Scroll Lock stop it, and run it",not wrong,wrong)
    def Watch(seconds):                                                             # Is it stopped ? Each time that it changes, in this long
        end,now,states = time.time() + seconds,Count(),[]
        while time.time() < end:
            time.sleep(0.08)
            before,now = now,Count()
            if not states or states[-1] != (now == before): states.append(now == before)
        return states
    wrong = []
    for name,seconds in ("30ms",0.03),("300ms",0.3),("3 seconds",3):
        for stops in (True,False):                                                  # It stops when the key goes down, and runs when it comes up
            link.Command("KEYS","0","{0:02X}".format(SCROLL))
            if seconds < 1: time.sleep(seconds)
            else:
                time.sleep(0.05)
                during = Watch(seconds)
                if during != [ True ]: wrong.append((name,"held",stops,during))
            link.Command("KEYS","0")
            time.sleep(0.1)
            after = Watch(5)
            if after != [ stops ]: wrong.append((name,"let go",stops,after))
    Check("Scroll Lock does one thing however long it is held, and nothing in the 5 seconds after",not wrong,wrong)
    Tap(M);Tap(SCROLL);time.sleep(0.05)
    link.Command("POKE","5800","F3" + "00" * 20);link.Command("SETREG","PC","5800")
    Tap(*[ F7 ] * 9);time.sleep(0.3)
    Check("Nine quick taps of F7 are nine steps",PC() == 0x5809,hex(PC()))
    link.Command("SETREG","PC","6000")
    Tap(F5)
    Tap(F11,modifiers = 1)
    isOpen = IsStopped()
    Tap(SCROLL);Tap(F11,modifiers = 1)
    Check("A quick tap of Ctrl-F11 opens the menu and another closes it, and Scroll Lock in it does nothing",isOpen and not IsStopped())
    Tap(F12,modifiers = 1);time.sleep(0.05)
    isTurbo = link.Command("TURBO")
    Tap(F12,modifiers = 1);time.sleep(0.05)
    Check("Quick taps of Ctrl-F12",(int(isTurbo),int(link.Command("TURBO"))) == (1,0),isTurbo)
    Tap(ESCAPE,modifiers = 1);time.sleep(0.05)
    Check("A quick tap of Ctrl-Escape restarts it",PC() < 0x4000,hex(PC()))
    m.Close()

#
#       Starting a program at the real speed, as on the board : BASIC, LOAD and the tape go by flat out. And a reset forgets all that
#       was still to be typed.
#
def Screen(link): return bytes.fromhex(link.Command("SCREEN")).decode("latin-1")
def Until(link,text,most = 10):                                                     # How long it is until that is on the screen
    start = time.time()
    while text not in Screen(link):
        if time.time() - start > most: return None
        time.sleep(0.01)
    return time.time() - start
with tempfile.TemporaryDirectory() as card:
    with open(card + "/hello.p","wb") as f: f.write(Program({ 10:"{PRINT}\"HELLO\"" }))
    with open(card + "/told.p","wb") as f: f.write(Program({ 10:"{PRINT}\"TOLD\"" },runs = False))
    m = Machine(card)
    m.link.Command("RESET");m.link.Command("RESUME");m.link.Command("SPEED","1")
    for name,text in (("hello.p","HELLO"),("told.p","TOLD")):
        m.link.Command("START",control.Name("/" + name))
        took = Until(m.link,text)
        Check("Starting " + name + " takes less than 1.5 seconds",took is not None and took < 1.5,took)
    for wait in (0,0.05,0.1,0.15,0.2,0.3):
        m.link.Command("START",control.Name("/told.p"))
        time.sleep(wait)
        m.link.Command("RESET")
        m.link.Command("TYPE",control.Hex(b"p6*7\n"))
        took = Until(m.link,"42 ")
        time.sleep(0.5)
        Check("A reset {0} seconds after a start, and then PRINT 6*7".format(wait),took is not None and Screen(m.link).startswith("42 ") and "0/0" in Screen(m.link),Screen(m.link).split())
    m.link.Command("TYPE",control.Hex(b"10p42\\n"));Until(m.link,"PRINT 42")
    before = Screen(m.link)
    m.link.Close()
    for words in ([ "reset" ],[ "reset","16k" ]):                                   # Both ways of saying it, by control.py itself
        subprocess.run([ sys.executable,control.__file__,"--port","tcp:localhost:{0}".format(m.port) ] + words,check = True)
        time.sleep(0.3)
        m.link = control.Link("tcp:localhost:{0}".format(m.port))
        after = Screen(m.link)
        Check("control.py " + " ".join(words),"PRINT 42" in before and "PRINT 42" not in after,after)
        m.link.Command("TYPE",control.Hex(b"10p42\\n"));Until(m.link,"PRINT 42")
        before = Screen(m.link)
        m.link.Close()
    m.Close()
program.Finish()
