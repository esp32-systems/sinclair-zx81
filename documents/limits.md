# What it doesn't do

## What it hasn't got

- **The ZX80.** So its `.o` files aren't loaded. `todo.md` says why.
- Colour, such as the Chroma 81's, the QuickSilva sound board, and other sound boxes than the ZonX.
- Disk and memory card interfaces, such as the ZXpand.
- Saving the whole of the memory, to go on from later.
- In a `.tzx` : a choice block isn't followed.

## What differs

- **Where a program's own high resolution picture is, from side to side, isn't certain.** It is some dots left of where BASIC's text is. The ULA's count of 207 T-states is taken to go on from 31 after a program's sync, as MAME has it. Other numbers near it make the same picture, a few dots across, and 0 spoils it. Nobody here has measured a real one.
- **SLOW is about 2% quicker than magazines measured** : Personal Computer World's BM3 takes 64.2 seconds, and they had 65.3. FAST is too, 16.0 and 16.4. MAME's SLOW is 9% quicker than this one, as its NMI doesn't hold the Z80 up for as long.
- The television takes any picture. It follows frames of up to 380 lines, or 320 at 60Hz, where an old one's hold might need adjusting, and a program that sends lines of the wrong length has a picture that is straight, or rolls, and doesn't bend.
- **A tape stops when nobody listens.** A real one goes on. No program is known to mind.
- With 32K or 48K, programs can run between 32768 and 49151, as they could with the change that most big memories came with. Between 49152 and 65535 they can't.
- **The Forths' pictures begin near the top of the display**, as they send fewer blank lines than BASIC. Tree-Forth was made for 60Hz, and is better placed with `-60hz` or "Made for a television of 60Hz". H4TH's rolls with that : leave it at 50Hz.
- ZX Printer paper is always quick, whatever the program asks for.
- **On the board at 60Hz, one refresh in six shows the frame before again**, as a ZX81 makes 50 frames a second. "Display" in the menu makes it 50Hz, if the monitor can show that.
- 24 of the lines above and below the picture are shown, and 48 dots on each side.

## Files

- A `.p` doesn't say what its program was called, so `LOAD "NAME"` goes by the file's name. If nothing else has the name, the `.p` that is in is loaded, whatever was asked for.
- Some files that go around as ZX81 programs aren't : three sets of characters in the TOSEC collection, `ZZZ-UNK-karset`, are refused.
