# NES

An NES (Famicom) emulator written as an ordinary Tiny9 program.

The emulator is a WASM cart. ROMs are data carts for the `nes` target, or `.nes` files opened directly. See [docs/platforms.md](../../docs/platforms.md) and [docs/play.md](../../docs/play.md) for emulators in general, licenses and file handling. The commands on this page run in the root of the repository.

## Your own ROMs

Pack a ROM with `tiny9 pack MYGAME.nes --for nes`, or run the packing script directly:

```
python3 emulators/nes/tools/pack_rom.py MYGAME.nes [OTHER.nes ...] [--out DIR] [--threshold] [--ranged]
```

iNES and NES 2.0 ROMs up to 1 MiB are supported. The program needs 1.5 MiB of WASM memory, so a cart cannot start on a board with a smaller `heap_kb`.

### Cart format

`tools/nes_body.py` uses the same cart body format as the [Game Boy program](../gameboy/README.md):

1. A 16-byte header (version 1). Bit 0 of byte 1 selects the threshold picture mode. The ROM length is at offset 4 and the notices length at offset 12.
2. The ROM.
3. The notices text.

For a `.nes` file opened directly, the host calls `cart_file(0)`, and the body is the ROM without a cart header.

Carts that exceed the 448 KB cart file window after deflation are packed as ranged data carts (see `docs/cart.md`, "Ranged data carts").

## Games

`games.json` lists:

- Falling (MIT)
- Stallar (MIT)
- openNES Snake (zlib)
- openNES Breakout (zlib)
- Famidash (MIT)

Famidash has `"page": false` in `games.json`: its cart is built but left off the page.

## Screen and controls

The NES picture is cropped by 8 lines at the top and bottom to 256x224.

The game's backdrop color (palette RAM `$3F00`) is drawn flat. The picture mode chosen by the player applies to the other pixels.

MENU pauses the program.

### Frame rate

NTSC ROMs run at 60 updates per second. PAL ROMs select 50 through `set_fps` (iNES byte 9 bit 0, NES 2.0 timing mode 1 or 3). Dendy uses PAL timing.

On a board that can't keep up, some frames are skipped, while the game and its sound run in full.

## Sound

If frame skipping is not enough to keep up, sound slows down and drops in pitch without gaps.

## Battery saves

Battery RAM (8 KB at `$6000` to `$7FFF`) is saved at most once per second. There are 7 save slots, and when all are full, the least recently used one is reused.

## Cartridge boards

Tested mappers: 0 (NROM), 1 (MMC1), 2 (UxROM), 3 (CNROM), 4 (MMC3) and 7 (AxROM). Mappers 5, 6, 19, 24, 26, 31 and 85 are disabled in `nes_conf.h`. An unsupported cartridge gives an error message on screen.

## Emulator core

The CPU, PPU, APU and cartridge boards come from [PeakRacing/nes](https://github.com/PeakRacing/nes) (Apache-2.0).

The source is fetched at build at the commit pinned in `core.json` (`f61a6ba`).

In offline builds the program and games are skipped, and you get SKIP from their tests.

### Patches

These patches in `patches/` are applied at build:

1. `0001-frame-step.patch` splits `nes_run()` into `nes_run_start()` and `nes_run_frame()`.
2. `0002-palette-index.patch` adds color depth 8 for `blit_pal`: 0 for the backdrop color, or the NES color number plus 1.
3. `0003-crc-table.patch` computes the CRC-32 eight bytes per loop iteration. Without it, ROMs of 128 KB or more exceed the engine's limit of 1,000,000 loop iterations per call.
4. `0004-fast-cpu.patch` adds a faster loop for common official instructions. The others use the original loop, `nes_opcode_slow()`.

Each patched file includes the change notice required by Apache-2.0.

## Tests

```
PY=<python with ziglang> sh emulators/nes/test.sh
```

Test ROMs are fetched into `engine/build/` and checked against pinned SHA-256 hashes. For a failed download you get SKIP, and the run fails on a wrong hash.

`tools/check_games.py` compares the frame hashes of each game with `games.json`. After a change of the core or a patch, these hashes can be different. Get the new ones with `--update`.

## Limitations

Expansion audio and the grayscale and emphasis bits of PPUMASK aren't implemented. Mid-frame backdrop changes and Dendy timing are unsupported. Mapper 28 (Action 53) is unsupported too: its games start with a broken picture.
