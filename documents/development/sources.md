# Sources

**No code was copied from any source in the first table** : they were read for facts, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| Wilf Rigter's "ZX81 Video Display System" : https://8bit-museum.de/heimcomputer-2/sinclair/sinclair-scans/scans-zx81-video-display-system/ , and https://timexsinclair.com/article/zx-81-video-display-system-part-1 | How the picture is made, sync, WAIT, WRX |
| "The ZX80 and ZX81", in CLK's wiki : https://git.applefritter.com/6502/CLK/wiki/The-ZX80-and-ZX81 | The same, more briefly |
| nocash's ZX specifications : https://problemkaputt.de/zxdocs.htm | Ports, tapes, memory, the ZonX, the printer |
| zxsp's ULA, by Kio : https://k1.spdns.de/Develop/Projects/zxsp/ | NMI and WAIT |
| https://hackaday.io/project/31458/log/223942 | Where in a line things happen |
| sz81's `zx81.c` (GPL v2) : https://github.com/SegHaxx/sz81 | When the count of 207 starts again |
| MAME 0.289's `zx` driver (GPL v2, and BSD) | The 31 after a program's sync. It was run with the same ROMs and programs, and compared |
| Personal Computer World's benchmarks : http://www.apj.co.uk/zx81/zx81-software.asp for SLOW, and The Back Shed's forum for FAST | How fast a real one is |

## The ROMs

None is included : `../roms.md` says why. They were looked at here to find where LOAD, SAVE and the keyboard's loop are. Only those addresses are in the code.

## Code from the owner's other projects

Everything but `components/zx81`, `source/zx81` and the tests is `sinclair-spectrum`'s, of commit 811963e.

| | |
| --- | --- |
| `common` `display` `usb` `hid` `keyboard` `sound` `storage` `network` `archive`, `control.py`, `runtime`, `environment`, `testdisplay` | As it is |
| `roms` | The message on a PC says where they go |
| `z80` | `../components/z80.md` has what was added |
| The menu, settings, `control` and `zx81_run.c` | The names, commands and items are the ZX81's |
| `zx81_tape.c` `zx81_sound.c` | The waves, `.tzx`, `.csw` and `.wav`, and the AY, are the Spectrum's. The rest is new |
| `zx81_video.c` | The queue is `sam-coupe`'s |

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | The font, from the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.

## Programs that it was tried with

The TOSEC collection of 23rd April 2012, which is the owner's copy. None of it is in the repository. The tests make their own programs.
