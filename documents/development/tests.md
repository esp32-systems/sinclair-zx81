# The tests

They need `build/zx81` and a ROM of BASIC in `build/roms/sinclair-zx81`. Most want `z80asm`, as they make their own programs : `source/tests/program.py`.

| | Against | |
| --- | --- | --- |
| `make -C source/shared/parts/z80-spectrum/test test` | Itself | 35840 instructions, by the Z80 with each access timed and without : the same time, registers, memory and ports. 1 second |
| `make -C source/shared/parts/z80-spectrum/test zex ZEX=<file> JOBS=4` | ZEXDOC or ZEXALL, which you need | 67 tests. 10 seconds |
| `python3 source/tests/tape/tape.py` | Worked out | Each kind of file, fast and with its waves, names, two programs on a tape, and SAVE. 30 checks, a minute |
| `python3 source/tests/machine/machine.py [port]` | Worked out | BASIC with each ROM and memory, all the keys, joysticks, the ZonX's pitch, the printer, and that quick taps of the debugger's and the menu's keys work. 35 checks, a minute |
| `python3 source/tests/picture/picture.py [port]` | The ROM's characters, MAME's frame, a magazine's times | Every dot of BASIC's picture, FAST and SLOW, how long a frame is, how fast a program is, turbo, WRX, and the character boards. 19 checks, a minute |
| `python3 source/tests/programs/programs.py <list> <directory> <pictures> [-keys]` | Looking at them | Your own programs, many at once, with their pictures put on sheets, and which keys they answer. Its heading has the list's layout |
| `make -C source/tests/programs -f play.mk`, then `python3 source/tests/programs/play.py <directory> <results>` | Looking at them | Plays every `.p` file in a directory. It answers what they ask, presses keys at random, and looks for something that follows a key. It carries on from where it was stopped, and puts pictures on sheets. With `-checked` it looks for faults in the emulator's use of memory, and doesn't compare. The headings of `play.py` and `play.c` have the rest. An hour for 1461 programs, with 10 at once |

`python3 source/tests/board.py <directory>` makes programs for trying it on the board.

A run that ends by itself, and leaves a picture to look at :

```
build/zx81 -headless -speed 0 -frames 700 -type 'p6*7\n' -screenshot out.ppm
```
