# Emulators and compatibility layers

Games written for other machines run in Tiny9 as ordinary carts. Emulators and compatibility layers use only the public API ([`api.md`](api.md)).

To play your own files, see [`play.md`](play.md).

CHIP-8, ZX Spectrum, Game Boy, NES, Master System, Mega Drive and Neo Geo Pocket games run in an emulator, which is a WASM cart. Pack the original game file as a data cart (a cart that holds only data) and set the emulator as its target.

Arduboy and Playdate games are compiled from source against our own version of that platform's API, a compatibility layer. Each game becomes one cart.

| Platform | Folder | Machine | Games downloaded at build time |
|---|---|---|---|
| CHIP-8 | `emulators/chip8` | CHIP-8, SUPER-CHIP, XO-CHIP | all 104 ROMs from chip8Archive (CC0), 5 of them shown on the page |
| ZX Spectrum | `emulators/zxspectrum` | 48K | the 48K ROM and 5 freeware games |
| Game Boy | `emulators/gameboy` | Original Game Boy (DMG), using Peanut-GB | 4 homebrew games |
| NES | `emulators/nes` | NES, using PeakRacing/nes | 5 homebrew games, 4 on the page |
| Master System | `emulators/sega` | Master System, Game Gear and SG-1000 | 7 homebrew games, 5 on the page |
| Mega Drive | `emulators/megadrive` | Mega Drive (Genesis), using Musashi. Browser only: a board is too slow for it | 3 homebrew games |
| Neo Geo Pocket | `emulators/ngp` | Neo Geo Pocket and Neo Geo Pocket Color | 3 homebrew games |
| Arduboy | `emulators/arduboy` | Arduboy2 API | 20 games, built from source |
| Playdate | `emulators/playdate` | Playdate Lua API | 3 games, built from source |
| Music | `emulators/music` | MOD, XM and S3M player, using the engine's module player | 8 tracker modules: 7 from The Mod Archive (Public Domain and CC BY 4.0) and an arrangement of "In the Hall of the Mountain King" made for Tiny9 (MIT) |

Each platform folder has a README with notes for maintainers. Parts that several emulators share, such as the Z80, are in `emulators/common`.

The repository contains no emulator games or ROMs. They are downloaded at build time, at a fixed commit or SHA-256 hash. Sources are listed in [`THIRD-PARTY.md`](../THIRD-PARTY.md). Offline, they are skipped with a warning, and you'll see `SKIP` for the tests that need them.

## Adding a game

Check that the license allows redistribution, and use a fixed commit. We accept Arduboy games under MIT, BSD, Apache, Zlib or Unlicense. Playdate games can also be CC0 or 0BSD.

In the table, `<platform>/...` is in `emulators/`, and `tools/...` is in the folder of that platform.

| Platform | Steps |
|---|---|
| CHIP-8 | Put `KEY.ch8` in `chip8/roms/` and add `KEY` to `roms/programs.json` with its platform and quirks. Run `python3 emulators/chip8/import_archive.py --carts DIR --only KEY` |
| ZX Spectrum | Add the `.tap` URL, its SHA-256, the key map and help text to `zxspectrum/games.json`. Run `tools/zx_build.py --only ID` and `tools/check_games.py` |
| Game Boy | Add the ROM URL and the SHA-256 hashes of both the ROM and its license text to `gameboy/games.json`. Run `tools/gb_build.py` and `tools/check_games.py` |
| NES | Same as Game Boy, but use `nes/games.json`, `tools/nes_build.py` and `tools/check_games.py` |
| Master System | Same as Game Boy, but use `sega/games.json`, `tools/sega_build.py` and `tools/check_games.py`. For a ROM in a zip file, add its name in the archive as `member` |
| Mega Drive | Same as Game Boy, but use `megadrive/games.json`, `tools/md_build.py` and `tools/check_games.py`. The games are for the browser only: list the cart in `firmware/t9/separate.txt` |
| Neo Geo Pocket | Same as Game Boy, but use `ngp/games.json`, `tools/ngp_build.py` and `tools/check_games.py` |
| Arduboy | Add the git URL and commit to `arduboy/games.json`. Run `python3 emulators/arduboy/tools/arduboy_build.py ID` |
| Playdate | Add the git URL and commit to `playdate/games.json`. Run `python3 emulators/playdate/tools/playdate_build.py ID` |
| Music | Add the module URL, its SHA-256 and the license its source states to `music/games.json`. Run `python3 emulators/music/tools/music_build.py --only ID` |

## File types

Write the extensions an emulator accepts in the `opens` record of its cart (see "User files" in [`cart.md`](cart.md)), which is read by the page, the `tiny9` tool and the board's launcher.

If two programs accept the same extension, you get an error from `tiny9 pack` with both names. Pick one with `--for PROGRAM`.

## What a platform program can use

### Timing

`set_fps` accepts whole numbers from 30 to 60 (50 for a PAL machine). For frame skipping, use `late()` to check whether the engine has fallen behind, and skip drawing that frame.

For machines with a real-time clock chip, `clock()` returns the wall clock time in seconds since 1970, or 0 when the host has no clock.

### BIOS and other fixed files

Install a BIOS once as a data cart for the program:

```sh
python3 engine/tools/pack.py --type data --target PROGRAM_ID --name bios --no-compress bios.bin bios.t9
```

Read it directly from flash with `data_read("bios", off, dst, len)`, without keeping it in program memory. Use `data_read("", off, dst, len)` for the cart the program was started with.

### Large ROMs

ROMs larger than the cart window (448 KB on ESP32-S3 boards) are packed as ranged data carts. See "Ranged data carts" in [`cart.md`](cart.md).

For ranged carts the engine calls `cart_start(len)` without calling `cart_buffer` first. Use `data_read` to load individual banks or the entire ROM at startup.

Examples handling both kinds of carts are in `gameboy/gb_prog.c` and `nes/nes_prog.c`.

## Music player

The music player plays tracker modules (`.mod`, `.xm`, `.s3m`) with the engine's module player, `music_module`. Each module of the set is a data cart of the program `music` on the shelf "Music". On its card in the launcher you see the author, the length and the license. You can open your own module file in the player like a ROM in an emulator.

On the screen you see the title, the author, the time, the order, pattern and row, a level bar per channel, and the pattern view: the notes of each channel scroll under a fixed bar that marks the row you hear. At the foot there is a scroller with the title, the notes of the cart and the instrument names of the module. On a screen smaller than 200x120 you see only the title, the position and the levels.

| Button | Action |
|---|---|
| A | pause, or go on from the same place |
| LEFT, RIGHT | the module before or after it in the set |
| UP, DOWN | the channels shown, when the module has more than fit |
| B | back to the launcher |

A module of at most 512 KB plays: the engine decodes it into 1.7 to 6 times its size, taken from the program's heap.

## Programs that block

Arduboy games and many others wait inside their game loop, using `delay()` or looping until a button is pressed.

A WASM program with its own loop must export `run` instead of `init`, `update` and `draw`, and call `flip()` at the end of each frame. Then transform the module with `wasm-opt --enable-bulk-memory --asyncify --pass-arg=asyncify-imports@env.flip -Oz in.wasm -o out.wasm` (`wasm-opt` is part of Binaryen), so that each frame it resumes and runs to the next `flip()`.

Waits use virtual time: `delay(2000)` waits for 120 frames at 60 updates a second.

With Asyncify the module is larger and slower.

## Licenses

The cart's notices include the original license and author credit for each downloaded file.

Check the license of each ROM you supply yourself, because Tiny9 doesn't grant you a license to those files.
