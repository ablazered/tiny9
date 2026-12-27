# Mega Drive (Genesis)

An emulator of the Mega Drive written as an ordinary Tiny9 program. ROMs are data carts for the `megadrive` target, or `.md`, `.gen`, `.bin` and `.smd` files opened directly.

It runs at full speed in the browser. An ESP32-S3 is too slow for it, so it is not in the full image of a board. Installed on a board anyway, it ends with a message that the board is too slow.

A file without `SEGA` at 0x100 is refused, because `.md` is also Markdown and `.bin` can be anything.

## Parts

- **68000**: [Musashi](https://github.com/kstenerud/Musashi) (MIT), fetched at build at the commit of `core.json`.
- **YM2612**: `md_ym.c`, a rewrite in C of the part of [ymfm](https://github.com/aaronsgiles/ymfm) (BSD-3-Clause) that this chip needs. `tools/ym_diff.sh` compares the two sample by sample.
- **Z80 and SN76489**: `../common`. **Battery save and sound pacing**: `../sega/sega_save.c` and `../sega/sega_sound.c`.

## Your own ROMs

From the root of the repository:

```
python3 emulators/megadrive/tools/pack_rom.py MYGAME.md [OTHER.bin ...] [--out DIR] [--threshold] [--ranged]
```

A ROM is at most 5 MiB.

## Buttons

A, B and C of the pad are Y, B and A here. START is START.

## Screen

The picture is 320x224. On a display of 168 lines some lines are the mean of two.

## Tests

Run the tests from the root of the repository with `sh emulators/megadrive/test.sh`. With `emulators/megadrive/tools/web_check.py PAGE OUTDIR ROM...` you can open ROM files on a page and get the frame rate.

The module is 503 KB, close to the limit of 512 KB for a WASM program.

## Limits

One pad with three buttons. Not supported: EEPROM saves, register changes in the middle of a picture line, the SVP chip, 32X and Mega-CD.
