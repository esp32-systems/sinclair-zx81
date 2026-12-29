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
START_DIRECTORY = "sinclair-zx81"
FRAME_RATE = 50
REGISTERS = [ "AF","BC","DE","HL","IX","IY","SP","PC","AF'","BC'","DE'","HL'","I","R","IM","IFF" ]
FLAGS = ("AF","SZ5H3PNC")
DRIVES = { "0":"0","1":"1","tape":"2" }
MODELS = [ "16k","48k","128k","plus2","plus2a","plus3" ]                           # In zx81_module.h's order

@Command("reset [" + " | ".join(MODELS) + "]","turn it off and on, perhaps as another model",words = (0,1))
def ResetCommand(link,storage,words,args):
    if words and words[0] not in MODELS: raise ControlError("reset [" + " | ".join(MODELS) + "]")
    link.Command("RESET",*([ MODELS.index(words[0]) ] if words else []))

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

@Command("ports","print the model, the paging and ULA ports, the T-state in the frame, and the AY's registers")
def PortsCommand(link,storage,words,args):
    n = [ int(x,16) for x in link.Command("PORTS").split() ]
    print(MODELS[n[0]],"FE={0:02X} 7FFD={1:02X} 1FFD={2:02X}{3} T={4}".format(n[1],n[2],n[3]," locked" if n[4] else "",n[5]))
    print("AY   "+" ".join("R{0}={1:02X}".format(i,v) for i,v in enumerate(n[6:])))
