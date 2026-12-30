#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      play.py
#       Purpose :   Plays a whole collection of programs with keys at random, and says which answer.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       play.py <directory> <results> [-jobs <n>] [-checked] [-list <file>] [-frames <n>] [-seed <n>] [-sheets]
#
#       Every .p file under <directory> is played by build/play, which make -f play.mk in this directory builds. Each result goes in a file of its
#       own in <results> as it comes, and one that is there isn't done again. So it can be stopped, and carry on. There are no programs
#       in here, and no pictures of any : it is for those that somebody has.
#
#       -list has a file on each line, and perhaps options for play after a tab : only those are played. Two of the options are play.py's : "-fast 1"
#       has it loaded in FAST, and "-goto 45" starts it there. -checked uses the build that
#       looks for faults in the emulator's use of memory, and compares nothing, as that takes it a minute a program. -sheets only draws : three pictures of each program, which are soon after it
#       started, a moment of play with nothing held, and the same moment with a key held. What the key changed is red.
#
#       A program that stops for want of memory is tried again with 32K, and one that points I at 2000-3FFF with something there.
#
# *******************************************************************************************
# *******************************************************************************************

import concurrent.futures,hashlib,os,shlex,shutil,subprocess,sys,tempfile
from PIL import Image,ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
BUILD = os.path.join(HERE,"..","..","..","build")
TIMEOUT = 150
ACROSS,DOWN = 3,13                                                                  # Programs on a sheet
WIDTH,HEIGHT = 180,130                                                              # of a picture
CLASSES = [ "fault","refused","restarted","blank","striped","stopped","no keys","keys only","answers","one key","in play" ]

def Files(root):
    out = []
    for directory,_,names in sorted(os.walk(root)): out += [ os.path.relpath(os.path.join(directory,n),root) for n in sorted(names) if n.lower().endswith(".p") ]
    return out

def Result(results,name): return os.path.join(results,hashlib.sha1(name.encode()).hexdigest()[:12])

def Play(root,name,result,options):                                                 # The lines that it says, as a dictionary
    source = os.path.join(root,name)
    with tempfile.TemporaryDirectory() as card:
        file = os.path.basename(name)
        wanted = os.listdir(os.path.dirname(source)) if "[Multipart]" in name else [ file ]     # It may want the others
        for other in wanted: shutil.copy(os.path.join(os.path.dirname(source),other),card)
        options,own = list(options),{}
        for o in ("-fast","-goto"):
            if o in options: i = options.index(o);own[o] = options[i + 1];del options[i:i + 2]
        if "-fast" in own:                                                          # As if it had been saved in FAST
            with open(os.path.join(card,file),"r+b") as f: f.seek(0x403B - 0x4009);f.write(b"\0")
        if "-goto" in own:
            old,file = file,"X [GOTO {0}].p".format(own["-goto"])
            os.rename(os.path.join(card,old),os.path.join(card,file))
        command = [ os.path.join(BUILD,"play-checked" if isChecked else "play"),card,file,result + ".pic" ] + options
        try:
            r = subprocess.run(command,capture_output = True,timeout = TIMEOUT * (8 if isChecked else 1),env = dict(os.environ,PLAY_NAME = name))
            out,error,code = r.stdout.decode("latin-1"),r.stderr.decode("latin-1"),r.returncode
        except subprocess.TimeoutExpired: out,error,code = "","took too long",-1
    d = { "options":" ".join(options + [ x for o in own.items() for x in o ]),"screen":[] }
    for line in out.split("\n"):
        if line.startswith("|"): d["screen"].append(line[1:])
        elif "\t" in line: key,value = line.split("\t",1);d[key] = value.replace("\t"," ").strip()
    if code != 0: d["fault"] = "{0} {1}".format(code,d.get("fault","") + error[:3000].replace("\n"," / "))
    return d

def Class(d):                                                                       # The first guess. Somebody has to look
    n = lambda key : int(d.get(key,"0").split()[0] or 0)
    if "fault" in d: return "fault"
    if "refused" in d: return "refused"
    if n("finds") > 0: return "in play"
    if n("best") > 0: return "one key"
    if n("empty") > 1: return "restarted"
    if n("answers") >= 6 and n("screens") >= 5: return "answers"
    if n("givenup") > 0 or n("stops") > 12: return "stopped"
    if n("blank") * 10 > n("turns") * 7: return "blank"
    if n("stripes") * 2 > n("turns"): return "striped"
    return "keys only" if n("answering") > 0 or n("answers") > 0 else "no keys"

def UsesRAM(file):                                                                  # Does it set I to 20-3F, or write there ?
    with open(file,"rb") as f: data = f.read()
    ends = [ data[i - 1] for i in range(1,len(data) - 1) if data[i:i + 2] == b"\xED\x47" and data[i - 2] == 0x3E ]
    writes = sum(data[i] in (0x11,0x21,0x22,0x32,0xCD) and 0x20 <= data[i + 2] < 0x40 for i in range(len(data) - 2))
    return any(0x20 <= e < 0x40 for e in ends) or writes >= 4 and b"\xED\xB0" in data

def One(job):
    name,options = job
    result = Result(RESULTS,name)
    if os.path.exists(result): return False
    base = shlex.split(options)
    if frames: base += [ "-frames",frames ]
    if seed: base += [ "-seed",seed ]
    if isChecked: base += [ "-plain","1" ]
    d = Play(ROOT,name,result,base)
    tries = []
    if "fault" not in d and "refused" not in d and not options:
        lowi = d["lowi"].split()
        if UsesRAM(os.path.join(ROOT,name)): tries.append([ "-chars","1" ])
        elif int(lowi[0]) > 100 : tries.append([ "-chars","3" ])
        if " 4/" in " " + d["reports"]: tries.append([ "-ram","3","-top","191" ] + (tries[0] if tries else []))
    for more in tries:
        again = Play(ROOT,name,result + "b",base + more)
        if "fault" in again or CLASSES.index(Class(again)) >= CLASSES.index(Class(d)):
            d = again;os.replace(result + "b.pic",result + ".pic")
    if os.path.exists(result + "b.pic"): os.remove(result + "b.pic")
    with open(result + ".new","w") as f:
        f.write("name\t{0}\nclass\t{1}\n".format(name,Class(d)))
        for key,value in d.items(): f.write("\n".join("|" + l for l in value) + "\n" if key == "screen" else "{0}\t{1}\n".format(key,value))
    os.replace(result + ".new",result)
    return True

def Read(result):
    d = { "screen":[] }
    with open(result) as f:
        for line in f:
            if line[0] == "|": d["screen"].append(line[1:].rstrip("\n"))
            elif "\t" in line: key,value = line.rstrip("\n").split("\t",1);d[key] = value
    return d

SIZE = 44 * 240
def Picture(data,n): return Image.frombytes("1",(352,240),data[n * SIZE:n * SIZE + SIZE]).convert("L").point(lambda v : 255 - v)

def Panel(data,n,against = None):
    image = Picture(data,n).convert("RGB")
    if against is not None:
        a,b = data[n * SIZE:n * SIZE + SIZE],data[against * SIZE:against * SIZE + SIZE]
        over = Image.new("RGB",image.size,(255,90,90))
        mask = Image.new("L",image.size,0)
        draw = ImageDraw.Draw(mask)
        for y in range(0,240,8):
            for x in range(44):
                if any(a[(y + i) * 44 + x] != b[(y + i) * 44 + x] for i in range(8)): draw.rectangle((x * 8,y,x * 8 + 7,y + 7),fill = 110)
        image.paste(over,(0,0),mask)
    return image.crop((32,16,320,224)).resize((WIDTH,HEIGHT),Image.LANCZOS)

def Sheets(results,names):                                                          # In the order of their classes
    every = [ Read(Result(results,n)) for n in names if os.path.exists(Result(results,n)) ]
    every.sort(key = lambda d : (CLASSES.index(d["class"]),d["name"]))
    where = os.path.join(results,"sheets")
    shutil.rmtree(where,ignore_errors = True);os.makedirs(where)
    index = open(os.path.join(where,"index.txt"),"w")
    for first in range(0,len(every),ACROSS * DOWN):
        some = every[first:first + ACROSS * DOWN]
        sheet = Image.new("RGB",(ACROSS * (WIDTH * 3 + 14),DOWN * (HEIGHT + 15)),"#446688")
        draw = ImageDraw.Draw(sheet)
        for i,d in enumerate(some):
            x,y = i % ACROSS * (WIDTH * 3 + 14),i // ACROSS * (HEIGHT + 15)
            draw.text((x + 2,y + 1),"{0} {1} : {2} {3} {4}".format(first + i,os.path.basename(d["name"])[:42],d["class"],d.get("keys",""),d.get("reports","")[:16]),fill = "white")
            print(first + i,d["class"],d["name"],d.get("options",""),d.get("reports",""),sep = "\t",file = index)
            path = Result(results,d["name"]) + ".pic"
            if not os.path.exists(path) or os.path.getsize(path) < SIZE * 6: continue
            with open(path,"rb") as f: data = f.read()
            hasTry = d.get("at","0") != "0"
            for n,panel in enumerate((Panel(data,0),Panel(data,3 if hasTry else 1),Panel(data,4,3) if hasTry else Panel(data,2))): sheet.paste(panel,(x + n * (WIDTH + 2),y + 14))
        sheet.save(os.path.join(where,"{0:02d}.png".format(first // (ACROSS * DOWN))))
    index.close()
    print(len(every),"done :",", ".join("{0} {1}".format(sum(d["class"] == c for d in every),c) for c in CLASSES))

def Option(name,value = True):
    if name not in sys.argv: return None
    i = sys.argv.index(name);out = sys.argv[i + 1] if value else True
    del sys.argv[i:i + (2 if value else 1)]
    return out
if __name__ == "__main__":
    jobs = int(Option("-jobs") or 10)
    isChecked,isDrawing = Option("-checked",False),Option("-sheets",False)
    chosen,frames,seed = Option("-list"),Option("-frames"),Option("-seed")
    ROOT,RESULTS = sys.argv[1:3]
    os.makedirs(RESULTS,exist_ok = True)
    if chosen: work = [ (l.rstrip("\n").split("\t") + [ "" ])[:2] for l in open(chosen) if l.strip() ]
    else: work = [ (n,"") for n in Files(ROOT) ]
    if not isDrawing:
        with concurrent.futures.ThreadPoolExecutor(jobs) as pool: print(sum(pool.map(One,work)),"played")
    Sheets(RESULTS,[ n for n,_ in work ])
