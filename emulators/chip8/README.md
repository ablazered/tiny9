# CHIP-8

A CHIP-8, SUPER-CHIP and XO-CHIP interpreter that runs as an ordinary Tiny9 program.

Behavior follows the Octo emulator (MIT), without copying its code. ROMs are byte arrays in type 3 data carts with the target `chip8`.

See [docs/platforms.md](../../docs/platforms.md) and [docs/play.md](../../docs/play.md) for emulators in general, ROM licenses and how to open a file.

## Buttons and saves

Press START to pause or SELECT to restart the ROM.

`keys[6]` maps LEFT, RIGHT, UP, DOWN, A and B to CHIP-8 keys, in that order. Assign a key from 0..15 to each button, or 255 to leave it unassigned. The default layout is `4 6 2 8 5 0`. Individual ROM layouts are in `roms/keymaps.md`.

RPL flags are saved per ROM, for the last 64 ROMs.

## Screen

Lores (64x32) is scaled by 4. Hires (128x64, `00FF`) is scaled by 3, or by 2 on a screen with fewer than 192 rows. The smallest display is 256x168.

A program that selects XO-CHIP's second screen plane (`Fx01` with bit 1) has a picture of four colors, so the player can choose the picture mode (Settings, Picture, or MENU + LEFT or RIGHT). In the default threshold mode colors 1, 2 and 3 are all ink. Only the Bayer matrix shows all three apart.

Resolution changes clear both planes, as in Octo.

## Quirks

All ROMs accept SCHIP and XO instructions. The platform choice sets the default quirks and speed.

`chip8_quirks.flags` uses Octo's names. Each set bit has the following effect:

| Bit | Name | Effect |
|---|---|---|
| 1 | `C8_Q_SHIFT_VX` | `8xy6`/`8xyE` shift VX in place |
| 2 | `C8_Q_KEEP_I` | `Fx55`/`Fx65` leave I unchanged |
| 4 | `C8_Q_JUMP_VX` | `Bnnn` adds V[high digit of nnn] instead of V0 |
| 8 | `C8_Q_VBLANK` | `Dxyn` ends this frame's instruction batch |
| 16 | `C8_Q_CLIP` | sprites clip at the edge instead of wrapping |
| 32 | `C8_Q_LOGIC_VF0` | `8xy1`/`8xy2`/`8xy3` reset VF |

`chip8_defaults(platform)` follows Octo's table:

| Platform | Flags | Instructions per frame |
|---|---|---|
| chip8 | CLIP, LOGIC_VF0, VBLANK | 15 |
| schip | SHIFT_VX, KEEP_I, JUMP_VX, CLIP | 30 |
| xochip | none | 100 |

For unknown instructions and stack overflows you get an error on screen, and for `00FD` and `0000` the message "Program finished".

## Timers and sound

DT and ST count down at 60 Hz. While ST is above 0, a 440 Hz square wave plays. The frequency is changed by an `F002` pattern, but its waveform isn't played. Sound can stop up to 4 frames late.

## ROMs and key layouts

ROMs come from chip8Archive at the commit pinned in `import_archive.py`, under CC0 (see `roms/LICENSE`). Platform and quirk settings are in `programs.json`.

Fetch the ROMs and build the `.t9` carts from the root of the repository:

```
python3 emulators/chip8/import_archive.py --fetch --carts engine/build/chip8/carts
```

To add a ROM, put `KEY.ch8` in `roms/`, add `KEY` to `programs.json` and run the importer with `--only KEY`.

### How the importer assigns buttons

The keys that change the screen of each ROM are found with `tools/key_reach.py` (`roms/reach.json`). They are assigned to the buttons by one of two templates, `keypad-2468` (`4 6 2 8 5 0`) or `octo-wasd` (`7 9 5 8 6 4`).

Keys used only in later levels can be missed. Set these layouts by hand in `roms/keymap_overrides.json` (see `knight` and `octovore`). Import fails if a key under `must_reach` is missing from `reach.json` or isn't assigned to a button.

## Cart body

`pack.py --type data --target chip8` writes a 20-byte little-endian header followed by the ROM. The ROM size limit is 65024 bytes.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | header version, 1 |
| 1 | 1 | platform: 0 chip8, 1 schip, 2 xochip |
| 2 | 2 | quirks |
| 4 | 2 | instructions per frame, at least 1 |
| 6 | 6 | keys LEFT RIGHT UP DOWN A B |
| 12 | 8 | the author's four colors as RGB565: background, plane 1, plane 2, both planes (for the debug mode with colors) |

### Loading a cart in WASM

The WASM module exports `init`, `update` and `draw`, plus `cart_buffer(len)` and `cart_start(len)` for loading carts:

1. Call `cart_buffer(len)` to get a pointer to a static buffer. It returns 0 if `len` exceeds 65044 (`C8_HDR + C8_ROM_MAX`).
2. Write the cart body into the buffer.
3. Call `cart_start(len)`. It returns 0 on success or -1 if the header is invalid or `len` exceeds 65044.

Do not write to the buffer while the program is running: the ROM stays there, and it is read again when the player presses SELECT.

For ROM files opened directly (`ch8`, `sc8`, `xo8`), the host calls `cart_file(kind)` with the platform as `kind`. ROM defaults come from `chip8_defaults(kind)`.

## Tests

From the root of the repository:

```
sh emulators/chip8/test.sh [--update-golden]
```

The Timendus chip8-test-suite (GPL-3) is cloned into `engine/build/chip8/test-suite` (not committed). Without a network connection, the suite and archive are missing. Tests that need them print `SKIP`, and `--update-golden` refuses to run.

## Limits

Legacy SCHIP 1.1 behavior isn't supported, including half-pixel scroll in lores and row counting on collision. `screenRotation` in `programs.json` isn't applied.
