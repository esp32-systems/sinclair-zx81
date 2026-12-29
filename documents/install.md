# Installing the ZX81 emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. You also need a ZX81's ROM, a file called `zx81b.rom`, `zx81a.rom` or `zx81.rom`. It isn't included : `roms.md` says why, and how to check that yours is right.

## Installing it on the board

You need the file `zx81-board.bin`. You copy it to the board over USB with a program called esptool.

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `zx81-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 zx81-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 zx81-board.bin
   ```

If you build it yourself, the file is `source/zx81/build/board/p4/firmware.factory.bin`.

### The SD card

Put the board's SD card in your PC.

1. Create the folder `/systems/roms/sinclair-zx81` on it, and copy the ROM into that.
2. Create a folder called `sinclair-zx81`, and copy your programs (`.p`, `.p81`, `.81`, `.tzx`, `.wav`, `.csw`, or `.zip` files of them) into it.
3. Put the card back in the board and restart it. The screen is white, with an inverse K at the bottom left.
4. Press Print Screen, and choose "Start a program".

### If it doesn't work

**It says that ROMs are needed.** The ROM isn't where the message says, or has another name, or isn't 8192 bytes.

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use, by putting `--port COM3` (or whichever it is) before `write-flash`. On Windows, Device Manager shows this under "Ports".

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\zx81`. Keep `zx81.exe` and `SDL3.dll` together.
2. Make a folder in it called `roms`, one in that called `sinclair-zx81`, and copy the ROM there.
3. Double-click `zx81.exe`. A ZX81 starts.
4. Copy your programs into the same folder as `zx81.exe`. Press Print Screen to open the menu, choose "Start a program", then choose one.

## Installing it on Linux

1. Unpack the Linux download, and open a terminal in the folder that it makes.
2. Copy the ROM to `roms/sinclair-zx81` in that folder.
3. Type `./zx81`, or `./zx81 -load game.p`.
