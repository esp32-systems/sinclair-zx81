# The rest

From `/aux/systems/components`, by way of `sinclair-spectrum` : `display`, `keyboard`, `hid`, `usb`, `storage`, `sound`, `network`, `roms` and `common`. `archive` reads `.zip` files. `source/runtime` is what stands in for the board on the PC, with SDL3.

- `source/zx81/main.c` has the options and the main loop, `input.c` the special keys, and starting programs, `menu.c` the menu, and `settings.c` what is kept.
- `control` answers `scripts/control.py`, by USB or by TCP.
- `roms` was changed to say, on a PC, that the ROMs go beside the program.
- A new library part goes in both `source/components/CMakeLists.txt` and `source/runtime/CMakeLists.txt`.
