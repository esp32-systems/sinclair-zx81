# What it was checked with

On 29th December 2026, on the PC, and for part of an evening on the board. Pictures were looked at.

## The tests

`development/tests.md` says how to run them. All pass : 30 of tapes, 36 of the machine, and 17 of the picture.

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

The Olimex ESP32-P4-PC, with its display at 60Hz. It was needed for something else before all of it was done.

| | |
| --- | --- |
| Starting | It says which ROM is missing, and starts by itself when it is there. A program begins about 1 second after it is chosen |
| Speed | 50.6 frames a second, all drawn and none late. The sound never ran out. A third of core 0. The longest frame was 6.9ms, in high resolution, and there are 20 |
| `PRINT 6*7` | 42, typed through the cable |
| BM3 in SLOW | 65.82 seconds by a clock outside, with the time that the cable takes |
| Tapes | A program loaded fast and with its real waves, with the stripes. `SAVE` wrote a file, which loaded after a reset |
| WRX, ZonX, printer | The rings are right, the A is about 439Hz, and the paper is the same as the PC's |
| Menu | The files that can't be used are grey and last. The settings were there after the board was reset. A quick tap of Scroll Lock works both ways |
| Programs | The title screens of Rocket Man, Booster, Rock Crush, Mandelbrot Sets and Hi-Res Invaders are right. **No game was played there** |

## Time

| | Here | Compared with |
| --- | --- | --- |
| A frame | 64162 T-states, and 54226 at 60Hz | 64155 and 54219 in MAME. `development/hardware.md` says why |
| BM3 in SLOW | 64.2 seconds | 65.3 on a real one, by Personal Computer World |
| BM3 in FAST | 16.0 seconds | 16.4 on a real one |

## Every program in the collection

The TOSEC collection of 2012 has 1398 `.p` files. Each was loaded, run for 70 seconds with a few keys, and closed. None crashed the emulator or hung it. Three were refused, as they aren't programs. **This says nothing about whether they work** : nobody looked at them.

## 221 programs, looked at

One in seven of the games, one in fourteen of the applications, and 42 more chosen as they are hard : pseudo and WRX high resolution, characters of their own, 1K, and machine code. Each was given the keys that it asked for, as well as could be told, and its picture was looked at. Then 12 keys were each held, from the same moment, to see if anything changed.

- **All 221 have a picture, or a reason for none.**
- **180 answered a key.** That means that something was listening. In about 30 of them it was BASIC, as the program had ended, stopped with a report, or been left by a wrong key. In many others it was a question, such as "HOW MANY PLAYERS?".
- 41 didn't. Most were busy drawing or working something out, or show a picture and nothing else, or wanted another key.

**Seen in play**, with something moving, or a move being made : 3D Defender, 3D Highway Race, Alien Attack, Ambulance, Asteroids, Avoid, Backgammon, Battlestar Galactica, Bipods, Bomb Squad, Booster, Bowling, City Patrol, Curse of the Aztec Tomb, Dan's Revenge, Digger, Double Inversion, Ferry, Frogger, Frustration, Ghost Hunt, Grand Prix, Guus Flater, Hi-Res Invaders, Krazy Kong, Laser Duel, Martian Cricket, Meteor, Micro Mouse Goes De-Bugging, Minesweeper, Night Gunner, Pacman, Panzer Schlacht, Pongy, Rock Crush, Rocket Man, Sabotage, Sea War, Slurpslurfmonster, Space Pirate, Starfight, Tic Tac Toe, Trace, Treibjagd, Zombies (both). None was played for long, or listened to.

**High resolution that is right** : Bi-Plot, Black Jack, Booster, Dan's Revenge, Forty Niner, Guus Flater, High Resolution Graphics, Hi-Res Invaders, Julia Sets, Macro-Life (both), Mandelbrot Sets, Micro Mouse Goes De-Bugging, Rock Crush, Rocket Man, Slurpslurfmonster, Spacetravel Hi-Res, Spirograph, SRAM Hi-Res Extended BASIC's demonstration, Starfight, WRX Demo, ZX-81 Sinusoide.

### Those that don't work, or stop with an error

| | |
| --- | --- |
| `ZZZ-UNK-chess` | It crashes. It has the same program as a Chess that works, but was saved in SLOW. MAME only gets back to BASIC with it |
| ZX-Chess II `[a]` | It saves itself, and then the display is blank. The other copy works |
| ZX Scramble, Hi-Res Word Processor, Music Plus, ZX-81 High-Resolution Graphics v1.0 | They stop with C/2, C/1, 3/210 and 2/14. MAME says the same |
| Breakout (Vinsoft), Artist, Renumber | They end at once |
| ZX-81 Video-Index `[b]` | Blank. It is a bad copy. MAME gave no picture to compare |
| Hi-Res Typewriter | It says that RAMTOP has to be changed first. That wasn't tried. ZX-Paint and 3D Fractals v2.0 stop with 4, no more memory, for the same reason, and do work when it has been, with 32K or 48K : `usage.md` says how |
| Catalogue, High Resolution Sound Analysis, Special Load Break Routine, Monster Mine `[a]` | They listen to a tape, or SAVE themselves, so there are stripes or nothing |

### Compared with MAME

22 that were blank, striped or stopped were run in MAME 0.289 as well. 10 had the same picture or report. In 6 one had got further, or been given its keys at another moment. 4 were saving or loading, and had stripes in MAME. MAME gave no picture for one, and `ZZZ-UNK-chess` is above.

## Not checked

- **On the board** : a game in play, a USB keyboard's or gamepad's every key, CHR$128, turbo, 48K, the television at 60Hz, a display at 50Hz, the buzz, and F7, Ctrl-F12, Ctrl-Escape and Shift-Pause.
- A real ZX81, by anybody here.
- Loaders of a program's own, as there are no tapes with one here.
- How it sounds. The ZonX's pitch was measured, and nobody listened to it or to the buzz. No program for the ZonX was tried.
- The picture on a real television, and how smooth it is.
- Windows itself : it was run with Wine.
