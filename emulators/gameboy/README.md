# Game Boy

A Game Boy (DMG) emulator running as an ordinary Tiny9 program. The emulator is a WASM cart, and each ROM is a data cart with the target `gameboy`.

[Peanut-GB](https://github.com/deltabeard/Peanut-GB) handles emulation apart from sound. It's a single header under the MIT license, downloaded at build at the commit pinned in `core.json`. The sound unit is our own.

Without a network connection, the build skips the program and games with a warning, and their tests print SKIP.

See [docs/platforms.md](../../docs/platforms.md) and [docs/play.md](../../docs/play.md) for emulators in general, licenses and how Tiny9 opens a file. The commands on this page run in the root of the repository.

## Packing your own ROMs

```
python3 emulators/gameboy/tools/pack_rom.py MYGAME.gb [OTHER.gbc ...] [--out DIR] [--threshold]
```

You get one `<title>.t9` per ROM, and existing files are not overwritten. Use `--threshold` to make threshold mode the cart's default picture mode.

Accepted files are `.gb` and `.gbc`, from 336 bytes to 1 MiB, with no mapper or an MBC1, MBC2, MBC3 or MBC5. Cartridge types are in `SUPPORTED` in `tools/pack_rom.py`.

## Screen and buttons

Use the D-pad, A, B, START and SELECT to play. MENU pauses the program.

The picture stays at the Game Boy's original 160x144 size in the middle of the screen, with space below for hints. The smallest display is 384x156.

The player chooses in the settings (Picture) how the four shades of gray are converted to 1 bit.

When a board can't keep up, every second frame is skipped, while the game and its sound run in full.

## Battery saves

Cartridge RAM and the clock are stored in the program's save area:

- Three 8 KB slots hold saves for cartridges with up to 8 KB of RAM, reusing the least recently used slot first.
- One 32 KB slot is shared by cartridges with more than 8 KB of RAM. Only one such game can keep a save at a time. Larger cartridges save only 32 KB.

Changed RAM is saved at most once a second. The clock runs only while the program is running.

## Games

`games.json` lists the games, with URLs and SHA-256 hashes for each ROM and license text:

- Tobu Tobu Girl (MIT), with assets separately licensed under CC BY 4.0.
- Shock Lobster (zlib), crediting FridgeMusic by Tomas Danko under CC BY 4.0.
- Squishy the Turtle (MIT)
- Max Pirate (MIT)

## Sound

Sound is mono and played with one engine voice per Game Boy channel. The 7-bit noise channel uses a 32-sample table instead of the LFSR.

## Cart body

`tools/gb_body.py` writes the body read by `gb_prog.c`. Fields are little-endian. Unlisted bytes are 0.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | version, 1 |
| 1 | 1 | bit 0: request threshold picture mode as the default |
| 4 | 4 | ROM length |
| 12 | 2 | notices length, at most 4096 |
| 16 | ROM length | ROM file as it is |
| after the ROM | notices length | UTF-8 text, at most 63 bytes per line, paged before the game |

The WASM module exports:

- `cart_buffer(len)` returns 0 if `len` is above 1052688.
- `cart_start(len)` returns 0 on success or -1 with an error message on screen.
- `cart_file(kind)` takes 0 for `.gb` and 1 for `.gbc`, matching the order of `--opens "gb gbc"` in `pack.sh`.

Packing a file with `tiny9 pack FILE.gb --for gameboy` puts just the ROM in the body.

## Tests

```
PY=<python with ziglang> sh emulators/gameboy/test.sh
```

Test ROMs (Blargg's, `dmg-acid2`) are downloaded into `engine/build/`. Failed downloads count as SKIP. A hash mismatch or a 404 from a pinned URL fails the test.

### Known test failures

- `dmg_sound` 02, 03, 04, 05 and 08 fail because Peanut-GB runs the divider and timers too fast while the CPU is halted.
- `dmg_sound` 09, 10 and 12 need the wave channel's sample position.
- `halt_bug` fails. Peanut-GB doesn't emulate the HALT bug.

## Limits

Only the original Game Boy (DMG) is emulated, without the HALT or OAM bugs.

Not supported: Game Boy Color functions, Super Game Boy, stereo, exact memory timing, access to wave RAM during playback, and the MBC6, MBC7 and HuC mappers.
