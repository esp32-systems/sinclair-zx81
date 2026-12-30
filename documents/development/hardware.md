# How it works

Where each fact is from : **W** is Wilf Rigter's articles on the ZX81's video, **N** is nocash's ZX specifications, **C** is the CLK emulator's pages on the ZX80 and ZX81, **Z** is zxsp's notes on its ULA, **S** is sz81's source, **M** is MAME 0.289, whose source was read, and which was run to compare with, **R** is the ROM, by what it does, and **P** is programs, that only work if it is so. `sources.md` has where they are.

## Time

| | 50Hz | 60Hz | |
| --- | --- | --- | --- |
| Clock | 3.25MHz | 3.25MHz | W, N |
| T-states in a line | 207 | 207 | W, N, M |
| Lines | 310 | 262 | N |
| T-states in a frame, in BASIC | 64162 | 54226 | Measured here. M has 64155.3 and 54218.5 |

The 7 or 8 T-states between here and MAME are because its count of 207 goes on by itself, and this one starts again at an interrupt's acknowledge, as W and S say the real one does.

- Port `FE` bit 6 says which kind of television. The ROM puts 55 or 31 in `MARGIN`, the lines above the picture and below it. (R)

## Making a picture

- An opcode fetched from above 32K, with bit 6 clear and the Z80 not halted, is a NOP for the Z80, and a character for the ULA. (W, N, C)
- The character's dots are at `I` (top 7 bits), the code's low 6 bits, and the ULA's count of lines, 0 to 7. Bit 7 of the code inverts them. (W, N)
- **If `I` is where there is RAM, the byte comes from `I` and `R` instead**, which is WRX. The ULA puts its address only on the ROM's own lines, through resistors, and RAM sees the Z80's. (W, P)
- Two dots go out in each T-state, so a character is 4, the time of a NOP. (W)
- INT is A6. So it comes when R, in a refresh, has bit 6 clear. (W, N, R)

## Sync

- The ULA counts to 207. Its sync is from 16 to 32. An interrupt's acknowledge starts the count again, and moves the count of lines on. (W, S, M)
- In SLOW mode that sync is an NMI as well. `OUT (FE)` turns them on, and `OUT (FD)` off. (W, N, R)
- `IN` from an even port starts the frame's sync, if NMIs are off, and holds the count of lines at 0. Any `OUT` ends it. (W, N, C)
- **After it the count goes on from 31.** That is M's. It was checked with P : with 0, Bipods, Booster, Dan's Revenge, Rocket Man, Micro Mouse, Speltape 5 and Rock Crush have their pictures spoilt, as the ULA then sends a sync of its own soon after theirs. 25 is right as well, so 31 itself **isn't proved**. It decides how far across those pictures are.

## WAIT

- NMI is also wired to WAIT, unless the Z80 has halted. So the Z80 is held in its next use of memory or a port until the NMI's sync ends. (W, Z)
- Every line with no picture has one, so it decides how fast SLOW is. With it, BM3 takes 64.2 seconds, and Personal Computer World measured 65.3. MAME holds the Z80 up for less, and takes about 9% less time.

| Personal Computer World's | SLOW, theirs | here | FAST, theirs | here |
| --- | --- | --- | --- | --- |
| BM1 | 17.5 | 17.6 | 4.5 | 4.4 |
| BM2 | 27.2 | 26.6 | 6.9 | 6.6 |
| BM3 | 65.3 | 64.2 | 16.4 | 16.0 |
| BM8 | 91.6 | 90.2 | 22.9 | 22.5 |

BM3's loop in FAST takes the same here as in MAME, to one part in a thousand.

## Memory

- 1K and 2K are there again and again, from 4000 to 7FFF. The display file is run 32K above where it is. (N, W)
- With 16K, what is written at C000 goes to 4000 too. Platinen Editor loses its stack by it. MAME 0.289 has nothing at C000 for data, which was seen by writing there, so it differs. **It wasn't tried on a real one.**
- With 32K or 48K, programs can run from 8000 to BFFF if M1 is looked at, as the change to most such memories did. (W)

## Ports

| | |
| --- | --- |
| `FE` | Read : the keys in bits 0 to 4, by which of the top address lines are low, 6 the television, 7 the tape. It starts sync. Written : NMIs on |
| `FD` | Written : NMIs off |
| `FF` | Written : sync ends. This is SAVE's signal too |
| `FB` | The ZX Printer |
| `DF` `0F` | The ZonX : which register, and its data. Any port whose low digit is F, but `FF`, is it, and bit 7 says which. Its clock is half of the Z80's (N) |

## Tapes

A bit is 4 pulses for a 0 or 9 for a 1, each 150us high and 150us low, and then 1.3ms of nothing. A file is the name, with bit 7 set in its last character, and then memory from 4009 to `E_LINE`. (N, R)
