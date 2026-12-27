# ZX Spectrum

A ZX Spectrum 48K emulator written as an ordinary Tiny9 program.

The ROM and games aren't included in the repository. They are downloaded at build from the URLs in `games.json`. In offline builds the games are skipped with a warning, and you get `SKIP` from their tests.

See [docs/platforms.md](../../docs/platforms.md) and [docs/play.md](../../docs/play.md) for emulators in general, licenses and how Tiny9 opens a file.

## Screen and buttons

The player chooses the picture mode (Settings, Picture, or MENU + LEFT or RIGHT). In the default threshold mode, the brighter of INK and PAPER in each 8x8 cell becomes the console's ink, so white-on-black games look as they would on a monitor and the black-on-white BASIC screen appears inverted. BRIGHT is ignored.

Use the D-pad to move and A to fire. Kempston is always active, including for games that read port 0x1F without a key map.

For keyboard controls, `keys[9]` in the cart header maps LEFT, RIGHT, UP, DOWN, A, B, X, Y and START to one Spectrum key each. Unused buttons can be left unmapped.

Press SELECT to open the on-screen keyboard. The mapped Spectrum keys are suspended while it's open.

## Sound

Sound is a single square tone per 1/60 s. Beeps and tunes work, but sampled music and speech won't sound right.

## ROM

The 48K ROM is copyright Amstrad plc:

> "Amstrad have kindly given their permission for the redistribution of their copyrighted material but retain that copyright."

A build without the ROM (offline) refuses every cart with "no ROM in this build".

## Games

Distribution permission for each freeware game is recorded either in ZXDB (`permissions`, type Allowed) or on Spectrum Computing ("Freeware (free but copyrighted)"). These records come from the databases, not directly from the authors.

To add a game, put an entry in `games.json` with a standard-loader `.tap` and its URL, SHA-256 hashes of both the zip and the file, a key map and help text of at most 480 bytes.

Then run this from the root of the repository:

```
python3 emulators/zxspectrum/tools/zx_build.py --only ID
python3 emulators/zxspectrum/tools/check_games.py
```

## Cart body

`pack.py --type data --target zxspectrum` writes a 16-byte header followed by the game file (at most 120000 bytes) and notices text (at most 4096 bytes).

| Byte | Content |
|---|---|
| 0 | version, 2 |
| 1 | kind: 0 tap, 1 sna, 2 z80 |
| 2 | bit 0: type `LOAD ""` after boot, for tapes |
| 4..12 | key codes (row * 5 + bit of the matrix, 255 for none) |
| 14..15 | length of the notices text |

`cart_buffer(len)` and `cart_start(len)` work as in the [CHIP-8 program](../chip8/README.md). For an invalid header or snapshot, `cart_start` returns -1 and displays an error.

Files opened directly (`tap`, `z80`, `sna`) use the default keys. Tiny9 calls `cart_file(kind)` with the file type's position in the `--opens` list in `pack.sh`, and the body contains just the file.

### Tape loading

Tape blocks are read by a trap at the ROM's LD-BYTES (0x0556), so a tape has to use the standard loader.

TZX, tape input and tape saving aren't supported.

## Tests

From the root of the repository:

```
sh emulators/zxspectrum/test.sh
```

Set `PY` to a Python interpreter with the `ziglang` module. For the longer Z80 test, run `sh emulators/zxspectrum/test_z80.sh zexall`.

Browser screenshots use `emulators/zxspectrum/verify/web_check.py OUTDIR [id...]` (requires playwright).

## Limits

128K machines and AY sound aren't supported. The border isn't shown: the screen around the picture is black. Other omissions include port contention, beeper samples, TZX and saving the machine state.

`tiny9 check` fails the speed check on the chip model for carts that target this program, because the interpreter exceeds the frame budget.
