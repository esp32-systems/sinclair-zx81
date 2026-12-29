#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      board.py
#       Purpose :   Makes the tapes and disks for trying it on the board, from the tests' own programs.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       board.py <directory>                   It needs z80asm
#
#       stripes48.tap      The border and the attributes changed as they are drawn, for the 16K and 48K,
#       stripes128.tap     and for the others, whose lines are longer
#       loader.tzx         A loader of a tape's own. The border is green at the end if it loaded, and red if not
#       modes.dsk          Starts by itself on a +3, and tries the memory's modes. The border is green at the end
#
# *******************************************************************************************
# *******************************************************************************************

import os,struct,subprocess,sys,tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ORDER = [ 1,6,2,7,3,8,4,9,5 ]

def Assemble(name,before = ""):
    with tempfile.TemporaryDirectory() as directory:
        with open(os.path.join(HERE,name)) as f: source = before + f.read()
        with open(directory + "/a.asm","w") as f: f.write(source)
        subprocess.run([ "z80asm","-o",directory + "/a.bin",directory + "/a.asm" ],check = True)
        with open(directory + "/a.bin","rb") as f: return f.read()

def Block(flag,data):
    check = flag
    for b in data: check ^= b
    return bytes([ flag ]) + data + bytes([ check ])

def Number(n): return str(n).encode() + bytes([ 14,0,0,n & 255,n >> 8,0 ])

def Program(name,code,address):                                                     # BASIC that loads it and runs it : the blocks
    line = b"\xFD" + Number(address - 1) + b":\xEF\"\"\xAF:\xF9\xC0" + Number(address) + b"\r" # CLEAR : LOAD ""CODE : RANDOMIZE USR
    basic = struct.pack(">H",10) + struct.pack("<H",len(line)) + line
    name = name.encode().ljust(10)
    return [ Block(0,b"\0" + name + struct.pack("<HHH",len(basic),10,len(basic))),Block(255,basic),
             Block(0,b"\3" + name + struct.pack("<HHH",len(code),address,32768)),Block(255,code) ]

def Tap(blocks): return b"".join(struct.pack("<H",len(b)) + b for b in blocks)

def Tzx(blocks,secret):                                                             # And the block that is only for that loader
    out = b"ZXTape!\x1A\x01\x14" + b"".join(b"\x10" + struct.pack("<HH",1000,len(b)) + b for b in blocks)
    return out + b"\x11" + struct.pack("<HHHHHHBH",2168,600,650,560,1120,2000,8,1000) + struct.pack("<I",len(secret))[:3] + secret

def Disk(boot):
    out = (b"MV - CPCEMU Disk-File\r\nDisk-Info\r\n".ljust(0x30,b"\0") + bytes([ 40,1 ]) + struct.pack("<H",256 + 9 * 512)).ljust(256,b"\0")
    for t in range(40):
        info = b"Track-Info\r\n".ljust(16,b"\0") + bytes([ t,0,0,0,2,9,0x4E,0xE5 ]) + b"".join(bytes([ t,0,s,2,0,0,0,0 ]) for s in ORDER)
        out += info.ljust(256,b"\0") + b"".join(boot if (t,s) == (0,1) else b"\xE5" * 512 for s in ORDER)
    return out

secret = bytes((i * 7 + (i >> 4)) & 255 for i in range(1024))
check = 0
for b in secret: check ^= b
boot = bytearray(Assemble("disk/boot.asm"))
boot[15] = (3 - sum(boot)) & 255                                                    # A sector to start from adds up to 3
files = {
    "stripes48.tap" : Tap(Program("stripes48",Assemble("screen/stripes.asm","LINE: equ 224\nSTART: equ 24 * 224\n"),32768)),
    "stripes128.tap" : Tap(Program("stripes128",Assemble("screen/stripes.asm","LINE: equ 228\nSTART: equ 24 * 228\n"),32768)),
    "loader.tzx" : Tzx(Program("loader",Assemble("tape/loader.asm"),40000),secret + bytes([ check ])),
    "modes.dsk" : Disk(bytes(boot))
}
for name,data in files.items():
    with open(os.path.join(sys.argv[1],name),"wb") as f: f.write(data)
