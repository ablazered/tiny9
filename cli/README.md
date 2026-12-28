# The `tiny9` command-line tool

`pip install tiny9` installs it from [PyPI](https://pypi.org/project/tiny9/). To build it yourself, see below.

With `tiny9` you can run Tiny9 games headless: check a game, record a GIF or inspect a run in the interactive console. The console is also available in the browser with `?debug=1`.

The documentation for language models is in [`ai/`](../ai/README.md). With `tiny9 docs ai` you get the API text included in the binary.

## Building

To build, you need a Zig compiler, available through the `ziglang` Python package.

For a binary for your own machine, use `./t9 build`. Run the build script from the root of the repository for other targets:

    sh cli/build.sh                    # all five targets into cli/dist/
    sh cli/build.sh linux-x86_64       # one target
    PY=/path/to/python sh cli/build.sh # a python that has the ziglang module

The full build produces these static binaries:

- `tiny9-linux-x86_64`
- `tiny9-linux-aarch64`
- `tiny9-macos-aarch64`
- `tiny9-macos-x86_64`
- `tiny9-windows-x86_64.exe`

Rename the binary for your machine to `tiny9` and put it on your `PATH`. macOS also needs `xattr -d com.apple.quarantine tiny9` once.

The tests run on the Linux x86_64 binary. The other four are built from the same source. To test one on your own machine, run `test_kit.py` with the path to it (see [Tests](#tests)).

## Commands

| Command | What it does |
|---|---|
| `tiny9` | open the interactive console (`exit` to leave, piped input works too) |
| `tiny9 -c "load game.lua; run 120; report"` | run console commands in one call |
| `tiny9 check game.lua` | try a range of inputs over 1600 frames, report the verdict and chip figures, save PNGs and `report.json` in `--out DIR` |
| `tiny9 run game.lua` | run once with your input, write JSON to stdout and `DIR/report.json` |
| `tiny9 gif game.lua --out clip.gif` | record a deterministic GIF (`--scale 2`, `--every N`) |
| `tiny9 pack game.lua` | make a `.t9` cartridge, `#cart=` share link and base32768 text (`--out DIR`, `--page URL`, `--cover FILE.png`, `--min-engine N`, `--force`) |
| `tiny9 pack ROM` | pack a ROM, tape or snapshot as a data cart for the program that handles its extension (CHIP-8 is built in, other programs need `--for PROGRAM` or `--target PROGRAM.t9`) |
| `tiny9 image IN.png -o NAME.sheet` | convert a picture to a 1-bit sheet blob for `sheet()` and `data()` (`tiny9 image --help`) |
| `tiny9 boards` | list boards with their display, chip and memory limits |
| `tiny9 docs NAME` | print an embedded document: `ai`, `advanced`, `api`, `graphics`, `short`, `critique`, `art`, `genres`, `demake`, `checklist`, `input`, `skill`, or `c` for the header `tc_api.h` |
| `tiny9 examples [NAME\|all]` | list the examples and original games, or write the source of one into a folder (`--out DIR`) |

`check`, `run`, `gif` and `pack` also accept a game in C (`game.c`, compiled with the `ziglang` Python package: `pip install ziglang`), a `.wasm` module (`pack` takes its title from `--name` and `--id`) or any `.t9` cartridge, including Lua games with blobs and data carts such as CHIP-8 ROMs. Only the CHIP-8 program is built in: for a data cart of another program, pass that program with `--target`.

For games that read files with `data("name")`, `--blob-dir DIR` makes each file in `DIR` available as a blob. Pass `--data DATA.t9` once per cart.

### Options

- `--frames N` runs for N frames (600 for `run` and 1600 for `check` by default).
- `--keys "TEXT"` or `--input FILE` supplies a button script. `--random SEED` adds random button presses on frames left out of the script.
- `--board ID|FILE[:ID]` selects a board from `tiny9 boards` (default `esp32s3-ls027b7dh01-400x240`). `FILE` is your own board file, for example `boards/mine.json`.
- `--shots 60,300,600` saves the screen at each listed frame as `f<frame>.png` (1 bit, x2).
- `--out DIR` sets the output directory.
- `--seed N` sets the seed for the game's `rnd`. The default is fixed for repeatable runs.
- `--json` prints the `check` results as JSON.
- `--words N` warns about strings of more than N words in game text during `check` (default 6).

`check` also warns about hardcoded screen dimensions in drawing calls or next to `SCREEN_W` or `SCREEN_H`, reporting `file:line (value)` for each occurrence.

### Exit codes

`check` returns 0 for a pass and 1 for problems. A failed game load in `pack` or a failed command in `-c` also returns 1. Usage errors return 2.

## Input scripts

`check` tries menu taps, random button holds and a scripted sequence. For a particular sequence of presses, use `tiny9 run` with your own script:

    0-30 right; 31 a; 40-60 right+a

Entries have the form `FRAMES BUTTONS`, separated by `;` or a newline. A `#` starts a comment.

- `FRAMES` is a single frame `N` or an inclusive range `A-B`. `A-` holds the buttons until the run ends. The first update is frame 0.
- `BUTTONS` is any combination of `left right up down a b x y start select` joined by `+`.

Overlapping entries combine their buttons. Frames without an entry release all buttons.

### System keyboard

When a game opens the on-screen keyboard (`kbd()`), you can answer it from the script. All entries of one answer take the same frame number, the frame at which the keyboard opened, because the frame counter is paused while it is open. Without an answer the report has that number in `keyboard.stuck_frame`. Button presses that follow don't need renumbering.

    133 text:Ann; 133 done        # types Ann, then Done: kbd() returns "Ann"
    133 cancel                    # kbd() returns false

Entries are read in order, one key per frame. `F text:ABC` types the rest of the entry as UTF-8 text. Follow it with `F done` to finish or `F cancel` to cancel.

An unanswered keyboard stays open and adds `keyboard.stuck_frame` to the report's problems. Without `--keys` or `--input`, `check` types `AAA123` and presses Done whenever the keyboard opens.

## Checking different screen sizes

`tiny9 check game.lua --sizes [LIST]` checks drawing at different screen sizes using the same input. Drawing past an edge and cut text are found in Lua games only: the drawing calls of a C game are not read, so check its screenshots by eye.

`LIST` accepts these entries, separated by commas:

- `min` uses the minimum declared with `-- screen: min WxH`, or 400x240 if none is declared.
- `WxH` sets the width and height explicitly.
- `boards` tries every board in the catalog with a display large enough for the game.

The default is `min,400x240,432x256,480x320,512x384,640x480,boards`. Sizes below the declared minimum are skipped. The smallest remaining size is the baseline.

Where possible, the check uses a board with the requested display. At 480x320, for example, it uses `esp32s3-axs15231b-480x320`. Other sizes use a resized display on the base board with the panel bus omitted. Frame costs between these resized displays compare computing time alone.

Results are written to `DIR/sizes.json`, with screenshots in `DIR/size-WxH.png`. Any error returns exit code 1.

| Finding | Level | Rule |
|---|---|---|
| `text-cut` | error | part of the text box for `print` or `text_scaled` is off screen after removing the camera offset. Includes `file:line` |
| `empty-band` | error | an edge band a sixth of the screen wide is one flat color in at least 60% of frames, compared with under 40% at the baseline. Skipped for games declaring a fixed `-- screen: WxH` |
| `outside` | warning | a drawing call (shapes, `spr`, `sspr`, `blit`, `pset`, `line`, `rect...`, `circ...`, `tri...`) draws partly or wholly off screen, reported per call site |
| `cost-growth` | warning | worst frame cost grows more than 1.25 times as fast as screen area relative to the baseline (resized displays only) |
| `problem` | error | a problem reported by `check` at this size |

These findings cover calls by the global name only: `print(...)` is checked, while `obj.print(...)`, `rspr` and `map` aren't.

## Reading the report

`run` writes `report.json` and prints the same JSON to stdout.

Start with `problems[]` when `pass` is false. For a game that won't load, `load_error` contains the message, line number and a source `excerpt`. Other error fields include `syntax_error`, `runtime_errors[]` and `unknown_functions[]`.

Load failures, syntax or runtime errors, and calls to unknown or unavailable functions all fail the check. A blank screen, drawing confined to 128x128 or lack of response to input also fails it.

`tolerance_notes[]` lists issues the runtime ignored, such as unknown sound names or indexing nil. Calls to unknown functions or unavailable PICO-8 functions still count as failures.

The remaining fields cover `chip`, `screen`, `sound` and `shots[]`.

### Chip and display timing

Timing figures come from the engine's cost model for the `esp32s3` chip and are independent of the computer running the check.

`chip.estimate` is `null`, or for a WASM cart with machine code or packed with `--compiled` an object with `board_low` and `board_high`: the time on the board is usually between `board_low` and `board_high` times the `_ms` numbers of computing time. `tiny9 check` fails such a cart for its speed only when it is too slow at `board_low`.

`chip.frames_over_budget` counts computing time only. Panel transfer figures are in `panel_full_ms`, `panel_avg_ms` and `panel_max_ms`, alongside `frames_bus_limited` and `achieved_fps`.

Don't add computing and transfer times. DMA transfers the panel data while the engine computes the next frame. Frame time is the slower of the two.

## Console language

Run `tiny9` for an interactive session, or pass commands with `-c`:

    $ tiny9 -c "load game.lua; press right 30; peek player.x; save a; press a 5; restore a; screen; report"

Separate commands with `;` or a newline. Use `#` for comments. A failed command prints `error: ...`, stops the console and makes the CLI exit with 1.

| Command | What it does |
|---|---|
| `load <file\|url>` | load a `.lua` game or a `.t9` Lua cartridge without blobs and start at frame 0 |
| `run [N]`, `wait N` | run N frames (default 1) without buttons and print `frame N, screen HASH, ink PX` |
| `press <buttons> [N]` | hold buttons joined by `+` for N frames (default 1), then release |
| `screen [full] [x y w h]` | show the screen as ASCII art. Each 4x4 block uses a character from ` .:-=+*%#@`, giving 100x60 characters for 400x240. `full` uses one character per pixel (`#` for ink), so specify a region |
| `shot [file]` | save a PNG of the screen (x2) |
| `peek <lua expr>` | evaluate an expression, e.g. `peek lives, score`. Don't use `;` inside the expression |
| `poke <name> <value>` | assign a value, e.g. `poke player.x 200`. Missing tables cause the assignment to be ignored. Pokes are recorded in the history |
| `save <name>`, `restore <name>` | save or restore the exact state (16 names) by deterministic replay of buttons and pokes from frame 0 |
| `report`, `log` | show the verdict or the engine log |
| `record on`, `record off [name]`, `replay [name\|file]` | record commands and run them again after resetting the game |
| `pack` | get the cartridge, `#cart=` link and base32768 text for the loaded game. The CLI reads the page address from `TINY9_PAGE` |
| `board <id>`, `reset`, `help` | switch boards and reload, restart at frame 0, or list commands |

## Browser console

Opening the page with `?debug=1` adds a command line with history and an output log below the canvas. Pause, Step frame, Save and Restore buttons are available, along with a text screen view and a watch list for Lua expressions evaluated every frame.

Load games from the paste box or with `#cart=`, `?src=` or `?cart=`. The console doesn't control WASM games, carts with blobs or the launcher.

### Running commands from a script

`await window.tiny9.command("run 60; peek x")` returns the same text as the CLI. `window.tiny9.addFile(name, textOrBytes)` makes a file available to `load name`.

A link can contain both a game and commands: `<page>?debug=1&run=<commands>#cart=<base64url cart>`. For a game available at an address, replace the fragment with `?src=<address>`. In the address, `+` means a space and `%3B` means `;`.

Command output appears in `<pre id="tiny9-report">`, followed by `verdict: ...`. The tab title also shows `PASS ...` or `FAIL ...`.

## Tests

Run from the root of the repository:

    python3 cli/tests/test_kit.py [path/to/tiny9]       # check, run, gif, pack, docs
    python3 cli/tests/test_c.py [path/to/tiny9]         # a game in C, tiny9 examples; needs a Python with ziglang
    python3 cli/tests/test_kbd.py [path/to/tiny9]       # system keyboard records and the check's own answers
    PLAYWRIGHT_BROWSERS_PATH=<dir> python3 cli/tests/test_console.py   # the console in the CLI and in the page

The browser tests in `test_console.py` require `web/dist/index.html` (built with `sh web/build.sh`) and headless Chromium. Without Playwright, only the CLI is tested.

## Limits

- `save` and `restore` replay from frame 0. Browser save data persists between runs and can change replay results if the game reads it. Each CLI `load` starts with empty save data. The system menu isn't recorded in the history.
- `peek` and `poke` work only with Lua games. After a restart from the system menu or a switch to another program on the page, use `load` to reattach the console.
- Loading a game in the browser console changes the chip speed setting from "enforce" to "show": the game is no longer slowed to the speed of the chip.
- `pack` needs `TINY9_PAGE` or `--page` for a complete link. Otherwise it returns the `#cart=...` fragment. Links longer than 64000 characters are refused. Use base32768 text for those cartridges.
