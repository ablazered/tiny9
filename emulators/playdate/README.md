# Playdate

Playdate games in Lua 5.4 run on Tiny9 from their source with the compatibility layer in `lib/pd_*.lua`, a reimplementation of the Playdate API from the public documentation. Compatibility layers and licenses are covered in [docs/platforms.md](../../docs/platforms.md).

## Games

The games in `games.json` are Ekans (MIT), Lonely Tennis (BSD Zero Clause) and 2048 (MIT). They are fetched at build at a pinned commit.

Extra credits belong in the game's `notices` entry in `games.json`. These can cover assets such as the Playdate SDK fonts (CC BY 4.0). They appear after the license text on the About screen.

## What a game gets

- Screen: 400x240, 1 bit, 30 updates a second. `display.setRefreshRate` has no effect. Black is ink. Pictures use a half-brightness threshold, with pixels below 50 % alpha treated as transparent.
- Buttons: D-pad, A and B map to Tiny9 buttons 0 to 5. MENU opens the system menu. Games can add up to four entries with `addMenuItem`. About follows them, with author details, source and license text.
- Crank: Docked by default. Set `"crank": "xy"` in `games.json` to turn it clockwise with X and counter-clockwise with Y.
- Saves: `datastore` and `file` write JSON into the cart's save area from byte 256. The first 256 bytes are reserved for `dget` and `dset`.
- Sound: Samples aren't played directly. A `sampleplayer` uses a synthesizer sound derived from its WAV file during the build. `fileplayer` is silent, and `synth` plays notes.
- Launcher: Cart ids are `pd-<id>`, grouped under the shelf name "Playdate".

## Adding a game

1. Find a Playdate Lua game with a `LICENSE` file containing the text of an accepted license: MIT, BSD, Apache, CC0, Unlicense or 0BSD. Games without a license, GPL games and ports of other studios' games are excluded.
2. Add an entry to `games.json`. Use the output of `git rev-parse HEAD` for `commit`. Set `subdir` to the folder containing `main.lua` and `pdxinfo`.
3. Build and run the cart from the root of the repository, then check the screen:

   ```shell
   python3 emulators/playdate/tools/playdate_build.py <id>
   tiny9 run engine/build/playdate/carts/pd-<id>.t9 --frames 300 --keys "..."
   ```

Test all games with:

```shell
sh emulators/playdate/test.sh
```

If `git fetch` fails, for example while offline, that game is skipped with the message `playdate: skipped <id>: ...`, and you get SKIP from `test.sh`. The build stops on any other error.

## Not supported

Choose games that work without these features:

- Image rotation (`drawRotated` draws the image upright)
- Image masks supplied as separate images
- Image blur and dithering
- `tilemap`, `ui.gridview` and `nineSlice`
- Sound samples and music
- `network` and `keyboard`
- File names built at run time for `import`
- Kerning pairs outside the `.fnt` file
- Text markup beyond `*` and `_`. These two markers are removed without styling.

Games written against the Playdate C API aren't supported.
