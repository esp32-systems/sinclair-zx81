# Where it has got to

**It works on the PC, on Linux, and the Windows version with Wine. It runs on the board, where part of the list has been tried** (29th December 2026).

For whoever picks this up. Read it first, then `plans.md`, and `../todo.md` for what is left.

- `../validation.md` has what was tried and what was seen. `hardware.md` has how the machine works, and where each fact is from. `tests.md` has the tests : run them after changing anything.
- The ROMs are in `build/roms/sinclair-zx81`, and the owner's collection of programs in `disks/tosec`. Git ignores both. `disks/board` has what `source/tests/board.py` makes.

## What is easily broken

- **Time.** `at` is the T-state in the frame at which the Z80's present run began, and `z80.elapsed` how far into it this access is. `ZXTime()` is the two together, with turbo allowed for.
- **The ULA's count**, after a program's sync (31) and after an interrupt (0 and a T-state more). A change of one there can spoil every pseudo high resolution game and leave BASIC as it was. `picture.py` only has WRX, so look at Booster, Rocket Man and Rock Crush too.
- **WAIT.** It decides how fast SLOW is, and `picture.py` tests it by BM3.
- An NMI has to come before an instruction's last T-state to be taken after it.
- **MAME isn't right about everything** : its SLOW is 9% too quick, and its lines don't start again at an interrupt. Check with the ROM and `hardware.md` before changing anything to be the same as it.
- **Turbo's rate has to be 1 whenever the display's routine runs**, and the ROM times the first NMIs when it starts, to see whether it is a ZX81.
- Typing goes by where the ROM's loop for keys is. All three editions are the same there, and the Forths aren't.
- A program that somebody saved by typing SAVE is told `GOTO 1`, not RUN, which would lose its variables.
- **A key pressed before a program looks is lost.** Many here are BASIC, and take a minute to draw a title. A game that seems to ignore its keys has usually been given them too soon.
- The Z80's and `_RunDisplay()`'s code is in internal RAM on the board. If the build stops with "discards section .iram1", something has grown.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **No ROMs and no games in the repository.**
