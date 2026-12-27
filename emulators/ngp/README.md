# Neo Geo Pocket and Neo Geo Pocket Color

An emulator of the two handhelds written as an ordinary Tiny9 program. The code is our own (MIT). The BIOS in the program is the clean-room one of NgpCraft Emulator (Tixul, MIT), fetched at build and pinned in `bios.json`.

The emulator is a WASM cart. ROMs are data carts for the `ngp` target, or `.ngp`, `.ngc` and `.ngpc` files opened directly.

## Your own ROMs

From the root of the repository:

```
python3 emulators/ngp/tools/pack_rom.py MYGAME.ngc [OTHER.ngp ...] [--out DIR] [--threshold] [--ranged]
```

A ROM is at most 4 MiB, the largest cartridge of the console, and has to fit in the board's store. A ROM larger than 2 MiB has to be a ranged cart: you get one from `pack_rom.py`, or from the page.

To use a BIOS of your own, open a file of 64 KB named `bios.ngp` once. It stays in the store as the data cart `bios`, and every game then starts with it.

## Buttons

A and B are A and B, START is OPTION.

## Screen

The 160x152 picture is drawn at 1.5 times its size (240x228) where the display has room for it, and at its own size on 384x168.

Before the picture is converted to 1 bit, thin lines and the edges of sprites get more contrast, so that letters and figures stay readable. The default picture mode is threshold. In the tone and Bayer modes small figures are hard to see against the background.

## Limits

- Not supported: the link cable, the alarm of the calendar, the watchdog, the time a flash chip is busy.
- Sound is mono, and the battery is always reported as full.
- Bus timing is a mean: a byte of code from the cartridge adds 2 cycles.
- The size of the flash chip is not in a ROM file. It is taken as 16 Mbit until the game erases or programs the save blocks of a smaller chip.

## Saves

A game saves by writing its own cartridge. The changed sectors are saved half a second after the last write. If they do not fit in the save area of the data cart, the previous save stays.

## Tests

From the root of the repository:

```
sh emulators/ngp/test.sh
sh emulators/ngp/tests/diff.sh
python3 emulators/ngp/tools/web_check.py OUTDIR
python3 emulators/ngp/tools/web_own.py
```

`tests/diff.sh` compares the emulator with NgpCraft Emulator. `web_check.py` and `web_own.py` test the page.

## Sources

Toshiba, TMP95C061 data sheet and TLCS-900/H instruction lists. SNK, K2GE technical reference. NgpCraft Emulator and NgpCraft_dev_ref (Tixul, MIT), measurements on a console.
