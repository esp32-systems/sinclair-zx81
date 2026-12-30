# What it was checked with

On 29th and 30th December 2026, on the PC, and on the board. Pictures were looked at.

## The tests

`development/tests.md` says how to run them. All pass : 30 of tapes, 35 of the machine, and 19 of the picture.

| | |
| --- | --- |
| The Z80 | 35840 instructions, the same with each access timed and without. ZEXALL and ZEXDOC : all 67 of each |
| `PRINT 6*7`, typed | With each edition of BASIC, and 1K, 2K, 16K, 32K and 48K, at 50Hz and 60Hz |
| The picture | Every dot of all 128 characters is in the right place, black on white and white on black |
| WRX high resolution | 192 lines of random dots, all right, in ordinary memory and in 8K of RAM at 8192 |
| Character boards | 64, CHR$128 and QS, with random characters : every dot |
| Tapes | `.p`, `.p81`, `.81`, `.tzx`, `.wav`, `.csw` and `.zip`, fast and with their real waves, `LOAD "NAME"`, two programs on one tape, `SAVE`, and loading that again |
| Keys | All 40, the PC's other keys, joysticks, and quick taps of the debugger's, the menu's, and turbo's |
| ZonX | An A is 440Hz |
| ZX Printer | `LPRINT` and `COPY`, and what is on the paper |
| The Forths | `6 7 * .` gives 42 in both. No more than that was tried |

## On the board

The Olimex ESP32-P4-PC, with its display at 60Hz, and at 50Hz to see how fast it goes there.

| | |
| --- | --- |
| Starting | It says which ROM is missing, and starts by itself when it comes. A program begins about 1 second after it is chosen |
| Speed | 50.6 frames a second at 60Hz and 50.0 at 50Hz, all drawn and none late. The sound never ran out. The longest frame was 6.9ms, in high resolution, and there are 20 |
| Core 0 | 19% in BASIC with sound, and 33 to 36% in high resolution and with a character board |
| `PRINT 6*7` | 42, typed through the cable |
| BM3 in SLOW | 65.82 seconds, by the machine's own count |
| `fast.p` | Blank, and then it says READY |
| Tapes | A program loaded fast, and with its real waves and the stripes. `SAVE "TEST"` wrote TEST.p, and `LOAD "TEST"` ran it after a reset |
| WRX, ZonX, printer | The rings are right, the A is a steady 439 to 440Hz, and the paper is the same as the PC's |
| Menu | The files that can't be used are grey and last. The settings were there after the board was reset. One tap of Scroll Lock works each way |
| Games | Rocket Man, Booster, Rock Crush and Mandelbrot Sets get to their titles, and Hi-Res Invaders to its title and points. **Frogger, with CHR$128, was played** : it moved, and frogs were lost. It takes about 20 seconds to show anything |

## Time

| | Here | Compared with |
| --- | --- | --- |
| A frame | 64162 T-states, and 54226 at 60Hz | 64155 and 54219 in MAME. `development/hardware.md` says why |
| BM3 in SLOW | 64.2 seconds | 65.3 on a real one, by Personal Computer World |
| BM3 in FAST | 16.0 seconds | 16.4 on a real one |

## The whole collection, played

The TOSEC collection of 2012, with its programs in parts : 1461 `.p` files. `play.py` loaded each, answered what it asked, and pressed keys at random for three minutes of the ZX81's time, with the same keys if it is run again. Then the 966 that weren't clearly in play had about seven minutes. To see whether a key does anything, it runs on from one moment with a key held, and from the same moment without. It put pictures of each on sheets, and **every sheet was looked at**, and the classes put right by eye. About 60 had another go by hand, after reading the listing.

| | Programs |
| --- | --- |
| **In play** : something moves, or a score or a picture changes, with the keys | 546 |
| **In play, by answering** : adventures, boards, quizzes, and games of numbers that go on to the next turn | 196 |
| It answers, but only a question or a menu was reached, or it is a tool | 354 |
| It runs, and only BREAK, or nothing much, changes it : drawings, clocks, sums | 126 |
| It runs, and no key was seen to do anything | 14 |
| It waits for another tape, so there are stripes | 22 |
| It stopped with a report. Many had finished | 114 |
| It did NEW, or the ROM started again. Most are tools that put themselves above RAMTOP | 50 |
| Blank | 34 |
| Striped | 2 |
| Refused, as they aren't programs : `ZZZ-UNK-karset1`, 2 and 4 | 3 |

"In play" is that much and no more. None was played to its end, or by somebody trying to win, or listened to. The line between the second and third is a person's, from three small pictures, and some are sure to be on the wrong side of it.

**The emulator never crashed or hung.**

### With checks on the emulator's memory

All 1461 were run again with `-fsanitize=address,undefined`, for two minutes of the ZX81's time each, with random keys. **Every one has a result, and there were no faults.** 145 of them ended sooner, as they had stopped or done NEW again and again, and the 3 were refused. A fault put in on purpose was found.

This was shorter than the first, and didn't compare keys. It covers the machine, the picture, tapes and keys, and not the menu, the debugger, the window, or anything that is only on the board.

### Compared with MAME

233 programs were run in MAME 0.289 as well : all that stopped, did NEW, or were blank or striped, and others that looked wrong. **Those that stop with a report do the same in MAME**, or had only been given their keys at another moment. The one that doesn't is XTender System Information, which times the machine : 6/40 there, and 9/99 here. Those that begin with SAVE have stripes in MAME, as it takes the time to save, and this does it at once.

It found one fault, which is mended :

- **Defenda's picture rolled.** It sends 363 lines, and more than 340 were taken for no picture at all. Now a frame can have 380, or 320 at 60Hz, and `picture.py` tests it.

Where they still differ, it isn't thought to be a fault here :

| | |
| --- | --- |
| Platinen Editor, Graphics Toolkit Demo, ZX Bug (both), Hammurabi `[a]`, `ZZZ-UNK-hires-dr` and `tic-tac` | With 16K, a ZX81 has the same RAM again at C000, and MAME has nothing there. Platinen Editor clears that, and with it its own stack. It works with 48K, and so does the Demo as far as MAME gets |
| Mazogs (19xx)(-) | Its file is damaged : the display has no ends of lines. Another copy works |
| Hi-Res Line Editor 2 | It has to be started with `GOTO 9000`, which sets up its memory. Then it works |
| Missile Command `[a]`, `ZZZ-UNK-huntmc`, ZX-81 Toolkit `[64K]` | Wrong in both, but not in the same way. The last wants 64K |

**High resolution that is right** : Bi-Plot, Black Jack, Booster, Dan's Revenge, Forty Niner, Guus Flater, High Resolution Graphics, Hi-Res Invaders, Julia Sets, Macro-Life (both), Mandelbrot Sets, Micro Mouse Goes De-Bugging, Rock Crush, Rocket Man, Slurpslurfmonster, Spacetravel Hi-Res, Spirograph, SRAM Hi-Res Extended BASIC's demonstration, Starfight, WRX Demo, ZX-81 Sinusoide.

### Those that don't work

| | |
| --- | --- |
| Adventure A, Adventure D (both), `ZZZ-UNK-chess` | They crash as they are. They use IX, and were saved in SLOW, which needs it. They work if they were saved in FAST |
| Adventure C `[a2]`, Chess `[a]` | Their listings say to delete a line and use FAST. That was tried, and they still crash. Other copies work |
| ZX-Chess II `[a]`, 3D-Mover, ZX-81 Video-Index `[b]`, Extended Basic Level 2 Demo `[a]` | Blank here. MAME has no picture for them either, or is still saving |
| Raiders, Bomber, Tempest | Their listings say which lines to delete first. After that the first two were in play, and Tempest shows its titles |
| Hi-Res Word Processor, Pit, ZX-81 High-Resolution Graphics v1.0 | They stop with C/1, C/6912 and 2/14. MAME does too with the first two, and the third needs a key first |
| Battlestar Galactica (Zwerschke), Zonk, Dice | They were saved without their variables, and stop with 2 |
| Boliden (de) | Line 1100 is damaged |
| ZX-Paint, 3D Fractals v2.0, Hi-Res Typewriter, Coral Basic | RAMTOP has to be moved first : `usage.md` |
| SSS, ST, EN, RCDATA and others in parts | They are data for another part |

### Not followed up

- The 354 that got no further than a question, a menu or a tool, but for about 60.
- Trojan Dragon, Munchy and `ZZZ-UNK-qs-defen`, which ought to play, weren't got past their menus or instructions with certainty.
- Why Adventure C `[a2]` and Chess `[a]` still crash. Whether MAME does with the same changes wasn't tried.
- Casino Quickpoor wants RAM at 8704, and wasn't tried with it.

## Not checked

- **On the board** : a gamepad, the buzz, the television at 60Hz, 48K, turbo, each key of a USB keyboard, and F7, Ctrl-F12, Ctrl-Escape and Shift-Pause.
- A real ZX81, by anybody here.
- Loaders of a program's own, as there are no tapes with one here.
- How it sounds. The ZonX's pitch was measured, and nobody listened to it or to the buzz. No program for the ZonX was tried.
- The picture on a real television, and how smooth it is.
- Windows itself : it was run with Wine.
