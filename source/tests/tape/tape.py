#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      tape.py
#       Purpose :   Tests tapes : each kind of file, fast and with the real waves, names, and SAVE.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       tape.py                                It needs build/zx81
#
# *******************************************************************************************
# *******************************************************************************************

import io,os,struct,sys,wave,zipfile

sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),".."))
from program import *
import program

def Says(word): return Program({ 10:"{PRINT}\"" + word + "\"",20:"{STOP}" })
def Name(text): return Characters(text[:-1]) + bytes([ Characters(text[-1])[0] | 0x80 ])

HALF,GAP = 488,4225                                                                 # T-states : 150us, and 1300us
def Waves(data):                                                                    # Each half, the first of them high
    out = []
    for byte in data:
        for i in range(7,-1,-1):
            pulses = 9 if (byte >> i) & 1 else 4
            out += [ HALF ] * (pulses * 2 - 1) + [ GAP ]
    return out

def Wav(tapes,rate = 44100,isInverted = False,bits = 8):                            # Each with silence before it
    samples,at,done = [],0,0
    def Add(level,length):
        nonlocal at,done
        at += length
        while done * 3250000 < at * rate: samples.append(level);done += 1
    for data in tapes:
        Add(0,3250000)
        for i,length in enumerate(Waves(data)): Add(1 - (i & 1),length)
    Add(0,3250000)
    out = io.BytesIO()
    with wave.open(out,"wb") as w:
        w.setnchannels(1);w.setsampwidth(bits // 8);w.setframerate(rate)
        if bits == 8: w.writeframes(bytes(200 if s != isInverted else 50 for s in samples))
        else: w.writeframes(struct.pack("<%dh" % len(samples),*[ 20000 if s != isInverted else -20000 for s in samples ]))
    return out.getvalue()

def Tzx(tapes):                                                                     # Block 19, as others make them
    out = b"ZXTape!\x1A\x01\x14"
    for data in tapes:
        table = b"".join(b"\0" + struct.pack("<18H",*([ 530 ] * (n * 2 - 1) + [ 4689 ] + [ 0 ] * (18 - n * 2))) for n in (4,9))
        body = struct.pack("<HIBBIBB",1000,0,0,0,len(data) * 8,18,2) + table + data
        out += b"\x19" + struct.pack("<I",len(body)) + body
    return out

def Csw(tapes,rate = 44100):                                                         # Version 1 : how many samples each half is
    out = bytearray(b"Compressed Square Wave\x1A\1\1" + struct.pack("<HBB",rate,1,0) + bytes(3))
    for data in tapes:
        at,done = 0,0
        for length in [ 3250000 ] + Waves(data):
            at += length
            samples = at * rate // 3250000 - done
            done += samples
            out += bytes([ samples ]) if samples < 256 else b"\0" + struct.pack("<I",samples)
    return bytes(out)

def Zip(name,data):
    out = io.BytesIO()
    with zipfile.ZipFile(out,"w",zipfile.ZIP_DEFLATED) as z: z.writestr(name,data)
    return out.getvalue()

one,two = Says("FIRST"),Says("SECOND")
tapes = [ Name("ONE") + one,Name("TWO") + two ]
kinds = {
    "game.p" : one,"game.p81" : tapes[0],"game.81" : tapes[0],"game.zip" : Zip("GAME.P",one),
    "game.tzx" : Tzx(tapes[:1]),"game.wav" : Wav(tapes[:1]),"game.csw" : Csw(tapes[:1])
}
for name,data in kinds.items():
    for how in ([],[ "-real" ]):
        r = Run("-load","CARD/" + name,*how,"-frames","900" if not how else "4000",files = { name : data })
        Check("{0}{1}".format(name," with its waves" if how else ""),r.text.startswith("FIRST ") and "9/20" in r.text,r.text)

r = Run("-load","CARD/a.wav","-frames","900",files = { "a.wav" : Wav(tapes[:1],22050,True,16) })
Check("A .wav of 16 bits at 22050Hz, upside down",r.text.startswith("FIRST "),r.text)
r = Run("-load","CARD/a.p","-frames","900",files = { "a.p" : Program({ 10:"{PRINT}\"HELLO\"",20:"{STOP}" },runs = False) })
Check("One that has to be told to RUN",r.text.startswith("HELLO "),r.text)

r = Run("-load","CARD/A [GOTO 30].p","-frames","900",files = { "A [GOTO 30].p" : Program({ 10:"{PRINT}\"HELLO\"",20:"{STOP}",30:"{PRINT}\"THERE\"" },runs = False) })
Check("One that says where in its name",r.text.startswith("THERE "),r.text)

for name,data in (("two.p81",b"".join(tapes)),("two.tzx",Tzx(tapes)),("two.wav",Wav(tapes))):
    r = Run("-tape","/" + name,"-type","j\"two\"\\n","-frames","1500",files = { name : data })
    Check("LOAD \"TWO\" goes past ONE, in " + name,r.text.startswith("SECOND "),r.text)
    r = Run("-tape","/" + name,"-type","j\"\"\\n\\pj\"\"\\n","-frames","1500",files = { name : data })
    Check("LOAD \"\" twice loads both, in " + name,r.text.startswith("SECOND "),r.text)

r = Run("-type","j\"two\"\\n","-frames","900",files = { "two.p" : two,"one.p" : one })
Check("LOAD \"TWO\" with no tape finds two.p",r.text.startswith("SECOND "),r.text)
r = Run("-tape","/one.p","-type","j\"two\"\\n","-frames","900",files = { "TWO.P" : two,"one.p" : one })
Check("LOAD \"TWO\" with another tape in finds TWO.P",r.text.startswith("SECOND "),r.text)
r = Run("-tape","/one.p","-type","j\"three\"\\n","-frames","900",files = { "one.p" : one })
Check("LOAD \"THREE\", that there isn't, loads the .p that is in",r.text.startswith("FIRST "),r.text)

for how in ([],[ "-real" ]):
    typed = "10p42\\n20p\"SAVED\"\\n\\ps\"my prog\"\\n"
    r = Run("-type",typed,*how,"-frames","1500" if not how else "6000",keep = [ "MY PROG.p" ])
    Check("SAVE \"MY PROG\"" + (" slowly" if how else ""),"MY PROG.p" in r.kept and "0/0" in r.text,(r.files,r.text))
    saved = r.kept.get("MY PROG.p",b"")
    if saved:
        r = Run("-load","CARD/a.p","-frames","900",files = { "a.p" : saved })
        Check("and what it saved runs",r.text.startswith("42") and "\nSAVED" in r.text,r.text)
program.Finish()
