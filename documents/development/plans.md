# Plans

A box is ticked once it is done and has been tried.

## The machine

- [x] The Z80, with the ULA's NOPs, INT from R, NMI and WAIT
- [x] It starts, and PRINT 6*7 gives 42
- [x] FAST and SLOW, and lines of 207 T-states
- [x] 50Hz and 60Hz
- [x] Pseudo and WRX high resolution
- [x] 1K, 2K, 16K, 32K and 48K
- [x] 8K of RAM at 8192, and the 64, CHR$128 and QS character boards
- [x] ZonX sound, and the television's buzz
- [x] ZX Printer
- [x] Keyboard, joysticks and the menu
- [x] Turbo

## Tapes

- [x] .p, .p81, .81 loaded fast, and with their real pulses
- [x] .tzx, .wav and .csw
- [x] SAVE
- [x] LOAD "NAME" finds the file

## Checking it

- [x] Automatic tests : the Z80, a typed line, LOAD and SAVE, FAST and SLOW, high resolution, timing, the debugger and keys
- [x] At least 100 programs on the PC, their pictures looked at
- [x] Those that fail compared with MAME
- [x] Windows, with Wine
- [x] It builds for the board, in under 2MB
- [ ] The board : part of the list is done, and `../validation.md` has it
- [ ] The whole collection, played with keys at random
- [ ] The whole collection again, with checks on the emulator's memory
- [x] The documents

## Put off till later

- The ZX80 : there is no ROM of it here to try it with, so .o files aren't loaded either.
- Chroma 81 colour.
- QuickSilva's sound board.

## Decided without asking

- No ROM is included, as nobody's clear permission was found : `../roms.md`.
- The third edition of BASIC is the usual one, and 16K the usual memory, as most programs need it.
- A program that doesn't start itself is told `GOTO 1`.
- The buzz is off, as a ZX81 makes it all the time.
- The ULA's count after a program's sync is MAME's 31, and it isn't proved : `hardware.md`.
