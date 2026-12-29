#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      programs.py
#       Purpose :   Runs many programs at once, puts their pictures on sheets to look at, and sees which of them answer the keys.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       programs.py <list> <directory they are in> <directory for the pictures> [-keys]
#
#       Each line of the list is a file, and then, if they are wanted, options for the emulator, what to type, and the frames to run
#       for, with tabs between. There are no programs in here : it is for those that somebody has. It needs Pillow, and build/zx81.
#
#       With -keys, each is run again from the start for each of KEYS, which is held for the last HELD frames. An emulator that runs
#       flat out does the same thing every time, so if the picture differs from the one with nothing held, it was the key. It
#       prints the keys that did something. That says that a program is listening, not that it is right : for that, look.
#
#       A sheet has the picture with nothing held, and with -keys, one of those that differ under it.
#
# *******************************************************************************************
# *******************************************************************************************

import concurrent.futures,os,shlex,subprocess,sys,tempfile
from PIL import Image,ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [ os.path.join(HERE,"..","..","scripts") ]
import control

PROGRAM = os.path.join(HERE,"..","..","..","build","zx81")
ENVIRONMENT = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
FRAMES = 3500
HELD = 75
KEYS = [ "5","6","7","8","0","1","q","a","p","m","y","return" ]
CODES = { "return" : "28" }
SIZE = (352,240)
ACROSS,DOWN = 6,4
JOBS = 3
PORT = 18520                                                                        # and the ones after it

def Picture(item):                                                                  # Run it, with a key held at the end or None
    port,line,key = item
    name,options,text,frames = (line.split("\t") + [ "" ] * 4)[:4]
    frames = int(frames or FRAMES)
    with tempfile.TemporaryDirectory() as card:
        command = [ PROGRAM,"-storage",card,"-headless","-speed","1","-control",str(port),"-load",os.path.join(ROOT,name) ] + shlex.split(options)
        if text: command += [ "-type",text ]
        process = subprocess.Popen(command,env = ENVIRONMENT,stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
        try:
            for i in range(50):
                try: link = control.Link("tcp:localhost:" + str(port));break
                except (OSError,control.ControlError): control.time.sleep(0.05)
            else: return None
            link.Command("PAUSE")
            link.Command("SPEED","0")
            start = int(link.Command("STATUS").split()[2],16)                       # It has already run for a few
            Run(link,frames - start)
            if key is not None: link.Command("KEYS","0",CODES.get(key) or "{0:02X}".format((0x1E + (int(key) - 1) % 10) if key.isdigit() else 4 + ord(key) - 97))
            Run(link,HELD)
            rows = control.Rows(link)
            return Image.frombytes("RGB",(len(rows[0]) // 3,len(rows)),b"".join(rows)).crop((112,0,1168,720))
        except (OSError,control.ControlError): return None
        finally: process.terminate();process.wait()

def Run(link,frames):
    link.Command("RUN","{0:X}".format(frames))
    control.WaitFrames(link,280)

def One(item):
    n,line = item
    port = PORT + n % JOBS
    before = Picture((port,line,None))
    if before is None or not isKeys: return line,before,None,[]
    changed = [ (k,p) for k,p in ((k,Picture((port,line,k))) for k in KEYS) if p is not None and p.tobytes() != before.tobytes() ]
    return line,before,changed[0][1] if changed else None,[ k for k,p in changed ]

isKeys = "-keys" in sys.argv
sys.argv = [ a for a in sys.argv if a != "-keys" ]
ROOT,OUT = sys.argv[2:4]
os.makedirs(OUT,exist_ok = True)
with open(sys.argv[1]) as f: lines = [ l.rstrip("\n") for l in f if l.strip() and l[0] != "#" ]
with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:                           # Each job keeps to its own port
    parts = list(pool.map(lambda j : [ One((n,lines[n])) for n in range(j,len(lines),JOBS) ],range(JOBS)))
done = [ parts[n % JOBS][n // JOBS] for n in range(len(lines)) ]
height = SIZE[1] * (2 if isKeys else 1) + 16
for first in range(0,len(done),ACROSS * DOWN):
    some = done[first:first + ACROSS * DOWN]
    sheet = Image.new("RGB",(ACROSS * (SIZE[0] + 8),(len(some) + ACROSS - 1) // ACROSS * height),"#446688")
    draw = ImageDraw.Draw(sheet)
    for i,(line,before,after,keys) in enumerate(some):
        x,y = i % ACROSS * (SIZE[0] + 8),i // ACROSS * height
        draw.text((x,y + 2),"{0} {1}".format(first + i,os.path.basename(line.split("\t")[0]))[:58],fill = "white")
        if before is not None: sheet.paste(before.resize(SIZE),(x,y + 16))
        if after is not None: sheet.paste(after.resize(SIZE),(x,y + 16 + SIZE[1]))
    sheet.save(os.path.join(OUT,"sheet{0:02d}.png".format(first // (ACROSS * DOWN))))
for n,(line,before,after,keys) in enumerate(done): print(n,line.split("\t")[0],"NO PICTURE" if before is None else " ".join(keys),sep = "\t")
answered = sum(1 for d in done if d[3])
print("{0} programs, {1} with a picture".format(len(done),sum(1 for d in done if d[1] is not None)) + (", {0} answered a key".format(answered) if isKeys else ""))
