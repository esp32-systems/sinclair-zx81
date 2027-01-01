# Changes

Version 1.0 is the first release.

## 1st January 2027 : version 1.2

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.1

- **On the SD card, everything but the ROMs is in `/software/sinclair-zx81`**, which was `/sinclair-zx81`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/sinclair-zx81`.
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 30th December 2026 : version 1.0

The first that works : a ZX81 with 1K to 48K, whose Z80 makes the picture, with FAST and SLOW, high resolution, tapes, SAVE, character boards, a ZonX, a printer and joysticks. It needs a ROM, which isn't included.
