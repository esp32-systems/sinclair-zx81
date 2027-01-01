#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the ZX81 in control.py.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "the ZX81"
GREETING = "ZX81CONTROL"
ROMS = "sinclair-zx81"
HAS = "turbo sound network profile regs load type start try joy"
PLAYERS = {}
START_WORD = "START"
START_DIRECTORY = "/software/sinclair-zx81"
FRAME_RATE = 50
TYPING = None                                                                   # It says
REGISTERS = [ "AF","BC","DE","HL","IX","IY","SP","PC","AF'","BC'","DE'","HL'","I","R","IM","IFF" ]
FLAGS = ("AF","SZ5H3PNC")
DRIVES = { "tape":"0" }
ROM_NAMES = [ "3rd","2nd","1st","h4th","tree4th" ]                                  # In zx81_roms.c's order,
RAM_NAMES = [ "1k","2k","16k","32k","48k" ]                                         # and zx81_module.h's

@Command("reset [" + " | ".join(ROM_NAMES) + "] [" + " | ".join(RAM_NAMES) + "]","turn it off and on, perhaps with another ROM or memory",words = (0,2))
def ResetCommand(link,storage,words,args):
    rom,ram = [ int(n) for n in link.Command("RESET").split() ] if words else (0,0)
    for word in words:
        if word in ROM_NAMES: rom = ROM_NAMES.index(word)
        elif word in RAM_NAMES: ram = RAM_NAMES.index(word)
        else: raise ControlError("reset [" + " | ".join(ROM_NAMES) + "] [" + " | ".join(RAM_NAMES) + "]")
    if words: link.Command("RESET",rom,ram)
    else: link.Command("RESET")

@Command("resetkey","press the reset button","input")
def ResetkeyCommand(link,storage,words,args):
    link.Command("RESETKEY")

@Command("rewind","put the tape back to its start","media")
def RewindCommand(link,storage,words,args):
    link.Command("REWIND")

@Command("screen","print what is on the screen, as text")
def ScreenCommand(link,storage,words,args):
    for line in bytes.fromhex(link.Command("SCREEN")).decode("ascii").split("\n"): print(line.rstrip())

@Command("frames [seconds]","how long the longest frame took, why any weren't drawn, how often the display showed one again, and the sound ran out (default : 10 seconds)",words = (0,1))
def FramesCommand(link,storage,words,args):
    link.Command("FRAMES")
    time.sleep(float(words[0]) if words else 10)
    longest,over,elsewhere,late,busy,again,dry,buffers,missed,drawing,spare,rows = [ int(v) for v in link.Command("FRAMES").split() ]
    print("The longest frame took core 0 {0}us, and {1} took longer than they should. {2}us was the longest spent on anything else".format(longest,over,elsewhere))
    print("{0} weren't drawn as it was late, and {1} as the last was still being drawn".format(late,busy))
    print("{0} display buffer{1}. The longest to draw one was {2}us, and {3} were never shown".format(buffers,"" if buffers == 1 else "s",drawing,missed))
    print("The display showed one again {0} times. The sound ran out {1} times".format(again,dry))

@Command("ports","print the ROM and memory, what the ULA and the television are doing, and the AY's registers")
def PortsCommand(link,storage,words,args):
    n = [ int(x,16) for x in link.Command("PORTS").split() ]
    print(ROM_NAMES[n[0]],RAM_NAMES[n[1]],"NMIs {0}, frame's sync {1}, line's sync {2}".format(*[ "on" if v else "off" for v in n[2:5] ]),
          "ULA's line {0}, T {1}. Television's line {2}, T {3}".format(*n[5:9]))
    print("AY   "+" ".join("R{0}={1:02X}".format(i,v) for i,v in enumerate(n[10:])))
