# Arduboy

Arduboy games are rebuilt from open source as WASM programs for Tiny9. The Arduboy2-compatible library is in `shim/`. There's no emulation.

`emulators/arduboy/tools/arduboy_build.py` builds an `ab-<id>.t9` cart for each game in `games.json`. The carts are embedded in the page by `web/build.sh`. See [docs/platforms.md](../../docs/platforms.md) for how compatibility layers work and how games are licensed.

## What a game gets

- Screen: 128x64, declared with `--screen 128x64`. Scaling uses the largest whole number that fits. A lit pixel is ink.
- Buttons: LEFT, RIGHT, UP and DOWN are buttons 0 to 3. A is 4 (the right button), B is 5 (the lower one). START and SELECT are reserved for the system menu.
- Saves: EEPROM is the first 1024 bytes of the cart's save area. Arduboy2 reserves addresses 0 to 15, so games use addresses 16 and up.
- Sound: `ArduboyTones`, `ArduboyPlaytune` and Arduino `tone()` play as square waves.
- Launcher: Every cart is on the shelf "Arduboy".

## Adding a game

1. Find an Arduboy2 sketch with a LICENSE file containing the text of the MIT, BSD, Apache, Zlib or Unlicense license. GPL and CC-NC games, or games without a license, aren't included.
2. Add an entry to `games.json` with the commit (`git rev-parse HEAD`), `subdir`, `ino` and the three help texts (at most 160, 480 and 240 bytes respectively).
3. From the root of the repository, run `python3 emulators/arduboy/tools/arduboy_build.py <id>` and then `python3 emulators/arduboy/test/check_games.py <id>`.

Optional fields include `repo` for a clone shared by several games, `srcdirs` for additional directories containing `.cpp` files, and `includes`, `cflags` and `ino_only`.

Check the sketch first. The compatibility layer doesn't support:

- Direct access to AVR registers (`PORTx`, timers, `ISR`)
- ArduboyFX (external flash)
- The Arglib and Gamebuino libraries
- `Arduboy.h` games that call `tunes` (ArduboyPlaytune v1 on the Arduboy object)

## Layout

- `games.json`: each game's source, pinned commit, license, build options and "How to play" texts.
- `shim/`: the Arduboy2 API on Tiny9.
- `vendor/`: Arduboy2 (BSD-3-Clause), patched by `tools/vendor_patch.py`, and the ArduboyTones pitch table. To rebuild it, clone Arduboy2 and ArduboyTones into `ext/` and run `tools/vendor.sh`.

## Timing

Waits such as `delay()` and `while (!pressed(A)) {}` work: every wait advances a virtual clock, and the program is suspended at the end of each 1/60 s frame (Asyncify). Only the last picture of a frame is shown, even if a loop calls `display()` repeatedly without `nextFrame()`.

All games run at 60 ticks a second on an ESP32-S3 with machine code (`engine/aot/README.md`). Games over the frame budget on wasm3 are in `KNOWN_SLOW` in `test/check_games.py`.

## Tests

From the root of the repository:

```
sh emulators/arduboy/test.sh
```

Without a network connection, games are not built and you get SKIP from the tests.

## Games and licenses

Every game in `games.json` has a LICENSE file with MIT, BSD-3-Clause or Unlicense text. Builds fetch sources at the pinned commit rather than copying them into this tree.

All games use Arduboy2 (BSD-3-Clause, `vendor/arduboy2/LICENSE.txt`). ARDecipher and Pong Hau K'i also include filmote's `Font4x6` library (BSD-3-Clause), as noted in the authors' README.

The Bounce has an MIT grant, but its LICENSE leaves the copyright holder unnamed: "Copyright (c) [year] [fullname]".
