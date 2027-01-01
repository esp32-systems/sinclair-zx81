# Using it

It is a ZX81. It needs one of its ROMs, which isn't included : see `roms.md`. With one, it starts by itself with a white display and an inverse K at the bottom.

## On a PC

```
make -C source/zx81 emulator
build/zx81 -load game.p
build/zx81 -ram 1K -type 'p6*7\n'
```

It needs a C compiler, CMake and SDL3. `build/zx81 --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-load <file>` | A tape from the PC (`.p`, `.p81`, `.81`, `.tzx`, `.wav`, `.csw`), or a `.zip` with one in it. It is loaded and started |
| `-tape <path>` | A tape on the storage. It isn't started |
| `-rom <name>` | `3rd`, `2nd` or `1st`, the editions of BASIC, or `h4th` or `tree4th` |
| `-ram <size>` | `1K`, `2K`, `16K`, `32K` or `48K`. It is 16K unless you choose another |
| `-chars <name>` | What is at 8192 : `none`, `"8K RAM"`, or a board for characters, which are `64`, `chr$128` and `qs` |
| `-60hz` | For a television with 60 pictures a second, as in the United States |
| `-inverse` | White on black |
| `-joystick <keys>` | `none`, `cursor`, `qaop`, or five keys : left, right, up, down and fire. `_` is SPACE, and `^` is NEWLINE |
| `-stereo <name>` | The ZonX's : `mono`, `abc` or `acb` |
| `-buzz` | Hear the television's speaker |
| `-real` | Tapes take as long as they did |
| `-turbo` | Programs as fast as they will go |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when it has started. `\n` is NEWLINE, `\u` `\d` `\l` `\r` the arrows, `\f` FUNCTION, `\g` GRAPHICS, `\b` BREAK, and `\p` waits a second |
| `-typeat <n>` | Type it at that frame |
| `-frames <n>` | Run for so long, then close, with any of the next four |
| `-screenshot` `-text` `-dump` `-samples` `<file>` | Save the picture, the characters on the screen, the memory, or the sound |
| `-debug` | Start in the debugger |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Keys

| | |
| --- | --- |
| Shift, Ctrl | SHIFT |
| Return, Escape | NEWLINE, and SPACE, which is BREAK too |
| The arrows, Backspace | The arrows, RUBOUT |
| Tab, `` ` ``, Insert | FUNCTION, GRAPHICS, EDIT |
| `, . ; ' / - =` | Those signs, and the ones above them with Shift, if a ZX81 has them |
| `[` and `]` | Brackets, ( and ) |
| The numeric pad | A joystick : 8 4 6 2, and 0 or `.` to fire |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo |
| Ctrl-Escape | Restart, as if it was turned off and on |

Two USB gamepads are two joysticks. They press keys, as those that were sold for a ZX81 did : the arrows with 0 to fire, unless the menu changes them. Menu on a gamepad is NEWLINE, and View is SPACE.

### What each key types

A key is a whole word at the start of a line, when the cursor is K. After that it is a letter, and the cursor is L. FUNCTION (Tab) gives the next key its third meaning.

| Key | At the start | With SHIFT | After FUNCTION | | Key | At the start | With SHIFT | After FUNCTION |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| A | NEW | STOP | ARCSIN | | N | NEXT | < | NOT |
| B | SCROLL | * | INKEY$ | | O | POKE | ) | PEEK |
| C | CONT | ? | AT | | P | PRINT | " | TAB |
| D | DIM | SLOW | ARCTAN | | Q | PLOT | "" | SIN |
| E | REM | STEP | TAN | | R | RUN | <= | INT |
| F | FOR | FAST | SGN | | S | SAVE | LPRINT | ARCCOS |
| G | GOTO | LLIST | ABS | | T | RAND | <> | RND |
| H | GOSUB | ** | SQR | | U | IF | $ | CHR$ |
| I | INPUT | ( | CODE | | V | CLS | / | |
| J | LOAD | - | VAL | | W | UNPLOT | OR | COS |
| K | LIST | + | LEN | | X | CLEAR | ; | EXP |
| L | LET | = | USR | | Y | RETURN | >= | STR$ |
| M | PAUSE | > | PI | | Z | COPY | : | LN |

SHIFT with 1 is EDIT, 2 is AND, 3 is THEN, 4 is TO, 5 to 8 are the arrows, 9 is GRAPHICS and 0 is RUBOUT. SHIFT with `.` is a comma, and with SPACE is £.

So `-type 'p6*7\n'` is `PRINT 6*7`, and `j""\n` is `LOAD ""`.

## Tapes

"Start a program" in the menu does it all. By hand, put a tape in with "Tape", then type `LOAD ""` and NEWLINE. There is no need to press play : the tape moves while a program listens to it, and stops when it doesn't.

`LOAD "NAME"` looks for it on the tape that is in, and then for `name.p` on the storage.

Many programs were saved with nothing to start them. Those that the menu or `-load` starts are told `GOTO 1`, or the line in the file's name if it has one as in `Quest [GOTO 20].p`, which unlike RUN keeps the variables that were saved with them. If a program's own instructions say otherwise, such as `RUN 9000` or `RAND USR 16514`, press Escape, and type that.

With "Tapes" at "Fast", what the ROM loads goes straight in. At "Real" it takes as long as it did, about five minutes for 16K, with its stripes and its sound.

`SAVE "NAME"` makes `name.p` on the storage.

**A program that needs more memory than there is** : if its file is too big, the memory is made bigger. If it isn't, but the program stops with `4/` and a line, choose more with "RAM". BASIC still only uses 16K of it until it is told, as on a real one : type `POKE 16389,191` for 32K, or `POKE 16389,255` for 48K, then `NEW`, wait for the K to come back, and `LOAD` the program. ZX-Paint and 3D Fractals need this. Those that say "SRAM", "WRX" or "hi-res board", and most by Fred Nachbaur or Gregory Harder, need "At 8192" to be "8K RAM". Those with a pattern like noise need one of the character boards.

## The menu

What you choose is kept in `zx81.cfg`, which on the board is in `/software/sinclair-zx81` on the SD card. The ROM, the RAM, what is at 8192 and the television change at the next restart.

- **At 8192** : a ZX81 has nothing there but its ROM again. "8K RAM" is for high resolution. "64", "CHR$128" and "QS" are boards that let a program have its own characters.
- **Made for a television of** 50Hz or 60Hz : a ZX81 has a wire inside that says which.
- **Picture** : black on white, or the other way round.
- **Programs run at** "Turbo" : everything but the picture is faster. **Speed** makes the whole of it faster.
- **The television's buzz** : a ZX81 has no sound, but some programs made the television buzz, which is off unless you want it.
- **Display** (the board) : 50Hz or 60Hz, for the monitor. RETURN twice restarts the board with the other. If it is 50Hz, press RETURN when you see it. If you don't, it goes back to 60Hz after 15 seconds.

## The printer

What `LPRINT`, `LLIST` and `COPY` print is a picture, `printer.pbm`, on the storage (on the board, in `/software/sinclair-zx81`). It has all that was printed since the emulator started.

## The debugger

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F5, Escape | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F1 | The reset button |
| 0-9, A-F | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. `control.md` has it all.

```
control.py try game.p         send it, and start it
control.py type 'p6*7\n'      type
control.py shot               save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
