#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      program.py
#       Purpose :   Makes ZX81 programs for the tests, and runs the emulator with them.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       So the tests need nobody else's programs. Program() makes what is in a .p file, from lines of BASIC. In a line, names of
#       commands in {brackets} are their one character, and numbers have their value after them, as the ROM puts it.
#
#       Machine code is in line 1, which is a REM, so it is at 16514.
#
# *******************************************************************************************
# *******************************************************************************************

import os,re,struct,subprocess,sys,tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
EMULATOR = os.path.join(HERE,"..","..","build","zx81")
ENVIRONMENT = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
CODE = 16514
CHARACTERS = " ##########\"&$:?()><=+-*/;,.0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
TOKENS = { "RND":0x40,"INKEY$":0x41,"PI":0x42,"AT":0xC1,"TAB":0xC2,"CODE":0xC4,"VAL":0xC5,"LEN":0xC6,"SIN":0xC7,"LN":0xCD,"INT":0xCF,"PEEK":0xD3,"USR":0xD4,"STR$":0xD5,
           "CHR$":0xD6,"NOT":0xD7,"**":0xD8,"OR":0xD9,"AND":0xDA,"<=":0xDB,">=":0xDC,"<>":0xDD,"THEN":0xDE,"TO":0xDF,"STEP":0xE0,"LPRINT":0xE1,
           "LLIST":0xE2,"STOP":0xE3,"SLOW":0xE4,"FAST":0xE5,"NEW":0xE6,"SCROLL":0xE7,"CONT":0xE8,"DIM":0xE9,"REM":0xEA,"FOR":0xEB,"GOTO":0xEC,
           "GOSUB":0xED,"INPUT":0xEE,"LOAD":0xEF,"LIST":0xF0,"LET":0xF1,"PAUSE":0xF2,"NEXT":0xF3,"POKE":0xF4,"PRINT":0xF5,"PLOT":0xF6,"RUN":0xF7,
           "SAVE":0xF8,"RAND":0xF9,"IF":0xFA,"CLS":0xFB,"UNPLOT":0xFC,"CLEAR":0xFD,"RETURN":0xFE,"COPY":0xFF }

def Characters(text): return bytes(CHARACTERS.index(c) for c in text)

def Float(n):                                                                       # A whole number that isn't negative
    if n == 0: return bytes(5)
    bits = n.bit_length()
    return bytes([ 128 + bits ]) + struct.pack(">I",(n << (32 - bits)) & 0x7FFFFFFF)

def Line(number,text):                                                              # text is a string, or a REM's bytes
    body = b""
    if isinstance(text,bytes): body = bytes([ TOKENS["REM"] ]) + text
    else:
        for part in re.findall(r"\{[^}]+\}|\"[^\"]*\"|[A-Z][A-Z0-9$]*|\d+|.",text):
            if part[0] == "{": body += bytes([ TOKENS[part[1:-1]] ])
            elif part.isdigit(): body += Characters(part) + b"\x7E" + Float(int(part))
            else: body += Characters(part)
    body += b"\x76"
    return struct.pack(">H",number) + struct.pack("<H",len(body)) + body

def Program(lines,runs = True,fast = False):                                        # { number : text }. It runs when it is loaded, or not
    basic = b"".join(Line(n,lines[n]) for n in sorted(lines))
    display = 0x407D + len(basic)
    variables = display + 25
    end = variables + 1
    memory = bytearray(0x407D - 0x4009)
    def Put(address,value,size = 2): memory[address - 0x4009:address - 0x4009 + size] = value.to_bytes(size,"little")
    Put(0x400A,min(lines));Put(0x400C,display);Put(0x400E,display + 1);Put(0x4010,variables);Put(0x4014,end);Put(0x4016,end + 4)
    Put(0x401A,end + 5);Put(0x401C,end + 5);Put(0x401F,0x405D);Put(0x4022,2,1);Put(0x4023,min(lines));Put(0x4025,0xFFFF);Put(0x4027,0xFF,1)
    Put(0x4028,55,1);Put(0x4029,0x407D if runs else display);Put(0x4030,0x0C8D);Put(0x4034,0xFFFF);Put(0x4038,0xBC,1)
    Put(0x4039,0x1821);Put(0x403B,0 if fast else 0x40,1);Put(0x405C,0x76,1)
    return bytes(memory) + basic + b"\x76" * 25 + b"\x80"

def Assemble(source):                                                               # With z80asm
    with tempfile.TemporaryDirectory() as d:
        with open(d + "/a.asm","w") as f: f.write("org {0}\n".format(CODE) + source)
        subprocess.run([ "z80asm","-o",d + "/a.bin",d + "/a.asm" ],check = True)
        with open(d + "/a.bin","rb") as f: return f.read()

#
#       WRX high resolution : 192 lines of 32 bytes, at 6000. Its own routine for the display is given to the ROM in IX.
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

def HighProgram(source,picture,address):                                            # A program that shows it, with the picture in the file too
    program = Program({ 1:Assemble(source),10:"{RAND}{USR}16514" })
    program = bytearray(program + bytes(address - 0x4009 - len(program)) + picture)
    program[0x4014 - 0x4009:0x4016 - 0x4009] = (0x4009 + len(program)).to_bytes(2,"little") # (E_LINE is after it, so that it is loaded.)
    return bytes(program)

class Result: pass

def Run(*args,files = None,keep = ()):                                              # Until it ends by itself. files go on the "card", and keep come back
    with tempfile.TemporaryDirectory() as card:
        for name,data in (files or {}).items():
            with open(os.path.join(card,name),"wb") as f: f.write(data)
        subprocess.run([ EMULATOR,"-storage",card,"-headless","-speed","0" ] + [ a.replace("CARD",card) for a in args ]
                       + [ "-text",card + "/text","-dump",card + "/dump","-screenshot",card + "/shot","-samples",card + "/samples" ],
                       stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = ENVIRONMENT,timeout = 200,check = True)
        r = Result()
        r.files = sorted(set(os.listdir(card)) - { "text","dump","shot","samples" } - set(files or {}))
        for name in ("text","dump","shot","samples"):
            with open(card + "/" + name,"rb") as f: setattr(r,name,f.read())
        r.text = r.text.decode("latin-1")
        r.kept = {}
        for name in keep:
            if os.path.exists(card + "/" + name):
                with open(card + "/" + name,"rb") as f: r.kept[name] = f.read()
    return r

def Picture(shot):                                                                  # The display's dots : 240 rows of 352, 1 for black
    head,size,most,data = shot.split(b"\n",3)
    width,height = map(int,size.split())
    left = (width - 352 * 3) // 2
    return [ [ int(data[((y * 3 + 1) * width + left + x * 3 + 1) * 3] < 128) for x in range(352) ] for y in range(240) ]

failed = 0
def Check(what,ok,seen = ""):
    global failed
    print(("ok      " if ok else "FAILED  ") + what + ("" if ok else " : " + str(seen)[:300]),flush = True)
    failed += not ok
def Finish(): sys.exit(failed != 0)
