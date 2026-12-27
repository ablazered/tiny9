# Contributing

Games, boards, fixes and documentation are welcome. This is a hobby project, so an answer can take a while, and some pull requests stay without one. Before a large change, open an issue and ask.

## Build and test

You'll need `sh`, `git` and Python 3, and the build details are in [`docs/build.md`](docs/build.md).

```sh
./t9 test         # engine tests
./t9 build        # build the page and the tiny9 tool
./t9 page-check   # test the page in headless Chromium (run ./t9 setup-browser once first)
```

Before you open a pull request, run `./t9 test` and `./t9 build`.

## Send a game

Put your game in the directory that fits how you made it:

- `games/originals/` for a game of your own.
- `games/demakes/` for a new version of a known game that you redrew and redesigned.
- `games/ports/` if you carried over the code or rules of an existing game.

Include the source, a `pack.sh` and a short `README.md` with the controls. The packing script can be this short (the name, the id and the help texts come from the comments at the top of `main.lua`):

```sh
#!/bin/sh
set -e
cd "$(dirname "$0")"
mkdir -p ../../../engine/build/carts
python3 ../../../engine/tools/pack.py --type lua --shelf Featured main.lua ../../../engine/build/carts/mygame.t9
```

For a game that must fit on the 128x64 board, see `games/classics/reversi/pack.sh`.

The game must be playable on the default board with the ten game buttons (D-pad, A, B, X, Y, START, SELECT). Run `tiny9 check path/to/game.lua`, then look at the screenshots yourself. For the pull request you need a passing check and screenshots with the game on screen.

If the game has data files, also run `tiny9 check game.t9` on the packed cart. To try other screen sizes, add `--sizes`.

Say which license the game and each asset use. Submit only your own work or material you may redistribute under MIT-compatible terms. ROMs and assets from commercial games are not accepted.

If your game needs data from another project, download it from the original source during the build, as `engine/tools/fetch_sources.sh` does, and include its license file, so that it appears in `THIRD-PARTY.md`.

## Add a board

Each board is one JSON file in `boards/`. Copy the file closest to your hardware, change the numbers and pins, and run `python3 boards/tools/board_gen.py`.

Commit the files in `boards/generated/` together with your JSON file.

The full procedure is in [`docs/boards.md`](docs/boards.md) and the individual fields are in [`boards/README.md`](boards/README.md).

Run `python3 boards/tools/test_board_gen.py` and `./t9 firmware BOARD`, and say in the pull request that you did. Set `status` to `verified` only after you have run the firmware on a real board.

## Add a platform

An emulator or compatibility layer is a cart that uses the public API. Put yours in `emulators/<name>/`. See [`docs/platforms.md`](docs/platforms.md).

## Change the engine

Keep engine changes small and add a test next to the code you change (`engine/tests/`, `cli/tests/`, `boards/tools/tests/` or `firmware/t9/test/`). Follow `.editorconfig` for formatting.

Read [how it works](docs/how-it-works.md) first. The code is split across these directories:

| Directory | Contents |
| --- | --- |
| `engine/core` | C engine core |
| `web` | Browser page |
| `cli` | `tiny9` command-line tool |
| `engine/launcher` | Launcher (the game menu) |
| `engine/tools` | Packer and the API definition (`api.def`) |
| `emulators` | Emulators and compatibility layers |
| `boards` | Board and chip files, and the generator of `boards/generated` |
| `firmware/t9` | Firmware (ESP-IDF) |

From 1.0 on, changes to the program API, cartridge format and board file may only add things. See [versioning](docs/versioning.md).

A new Lua function or WASM import goes in `engine/tools/api.def` with its `@N` engine version, and in `docs/api.md`. Run `./t9 test` to check that both match the code.

## Language models

You can make a game, board file or patch with a language model, as most of this repository was made. Run it, play it, pass the checks, check the license of anything copied into it, and name the model in your pull request.

We close pull requests that don't build or that the author hasn't run.

## Pull requests and issues

Keep each pull request to one change. By submitting a contribution, you agree to release it under this repository's MIT license.

Report security problems as described in [`SECURITY.md`](SECURITY.md).
