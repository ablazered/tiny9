# Building from source

You need `sh`, `git` and Python 3 with `venv` and `pip`. The artwork and tests of some games also need Pillow (`apt install python3-pil` on Debian and Ubuntu).

You don't need to install a C compiler, but the first build needs network access.

```sh
./t9 build            # build the page (web/dist/index.html) and the tiny9 tool (cli/dist/)
./t9 test             # run the engine tests
./t9 setup-browser    # once: install Playwright and Chromium
./t9 page-check       # test the built page in headless Chromium
./t9 programs         # test every platform and game, or just one: ./t9 programs nes
./t9 games            # rebuild the page and repack every game in games/
./t9 firmware BOARD   # build the ESP32 firmware for boards/BOARD.json (needs Docker)
./t9 flash BOARD      # flash the firmware to the board on the port set in T9_PORT (needs esptool)
```

Run `./t9` without arguments to see all the commands and environment variables.

To reuse a Python that already has `ziglang`, set `PY` to its interpreter. To reuse an existing Playwright install, set `T9_BROWSER_PY` to its interpreter.

The emulator games (CHIP-8, ZX Spectrum, Game Boy, NES, Master System, Mega Drive, Neo Geo Pocket, Arduboy, Playdate) are downloaded from their authors' repositories, each at a fixed commit. Offline, the build still works, but they are skipped with a warning for each one.

## Building just the tool

To build only the `tiny9` tool, run `./t9 build` once and then `sh cli/build.sh TARGET` with one of these targets:

- `linux-x86_64`
- `linux-aarch64`
- `macos-aarch64`
- `macos-x86_64`
- `windows-x86_64`

The tool's commands are documented in [`cli/README.md`](../cli/README.md).

## Tests

The engine tests are in `engine/tests/` and cover the C core, the packer and the `tiny9` tool.

For the browser tests in `web/tests/`, build the page and run `./t9 page-check`. Screenshots from the run are in `engine/build/verify/`.

The firmware tests need no board: after `./t9 build`, run `sh firmware/t9/test.sh`.
