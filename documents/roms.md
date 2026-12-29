# The ROMs

**They go in `/systems/roms/sinclair-zx81` on the board's SD card.** On a PC that is `roms/sinclair-zx81`, in the directory that the program is in, or `build/roms/sinclair-zx81` if you built it yourself.

**None is included, and one is needed.** Any one will do. If there are several, the menu's "ROM" chooses. Each is 8192 bytes. The name matters, in capitals or not.

| File | | SHA-256 |
| --- | --- | --- |
| `zx81b.rom` | BASIC, the third edition. It is the best one to have | `eadcbff4479cd88013286ef3111312333112fcd8895c23138bc2d1ca495269f8` |
| `zx81a.rom` | BASIC, the second edition | `14ad84f4243efcd41587ff46ab932d11087043e8d455a1ed2a227b9657828dfa` |
| `zx81.rom` | BASIC, the first edition. It gets some square roots wrong | `dae1906d2ef01acb3fffd0994b0cd5d551b5b354ae6bede0f16c6fb4ee2a2177` |
| `h4th.rom` | ZX81-FORTH, by David Husband, 1983. It isn't BASIC, and can't load its programs | `c61de846bf91bf52b915c145ee5fb018913691981870a2708388ced484359053` |
| `tree4th.rom` | Tree-Forth, by Tree Systems, 1983. It is the same sort of thing | `205ae512ca45bfcbf7935874a5fc1bc5c728fa5b0f10638789a9f2a608a0c717` |

Check the sums if you aren't sure which you have, as the names differ from place to place. Without a ROM the emulator says which it wants, and starts when it is there.

## Why it isn't included

Nobody's clear permission has been found. The BASIC was written by Nine Tiles for Sinclair, and Amstrad bought Sinclair's computers in 1986. In 1999 Amstrad allowed its ROMs to go with emulators, and the Spectrum's are given out by that, but it didn't name the ZX81's, and some say that Nine Tiles kept the rights to it. The Forths belong to their authors.

You can read it out of your own ZX81, with a program that saves the first 8K of memory.
