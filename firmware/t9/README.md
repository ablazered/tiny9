# Firmware (`firmware/t9`)

`firmware/t9` is an ESP-IDF project with the Tiny9 engine core. Board definitions come from `boards/<id>.json` through `boards/tools/board_gen.py`.

Build and flash instructions are in [`docs/device.md`](../../docs/device.md). See [`docs/device-internals.md`](../../docs/device-internals.md) for partitions, saves and device behavior, including the Wi-Fi receiver.

## Build

Run `./t9 firmware BOARD` to build through `firmware/t9/build.sh BOARD [BOARDS_DIR]`. Output goes to `firmware/t9/build/<board>/`:

- `bootloader/bootloader.bin`
- `partition_table/partition-table.bin`
- `t9.bin`

Boards with at least 8 MB of flash and PSRAM also get a receiver image at `build/<board>-rx/t9.bin`.

Building uses the `espressif/idf:v5.5.6` Docker image. Set `DOCKER="sudo docker"` if your user can't run Docker directly. The build stops if `python3 boards/tools/board_gen.py --check` fails.

### Build and flash variables

| Variable | Meaning |
|---|---|
| `T9_BUILD_HOST` | ssh name of another machine to build on |
| `T9_BUILD_DOCKER` | docker command on the build machine (default `docker`) |
| `BOARDS_DIR`, `T9_BOARDS_DIR` | board files folder (second argument of `build.sh`, variable of `./t9`). Must be inside the repository, mounted as `/work` in the container |
| `T9_DEBUG_SHELL=1` | debug image (below). Add `T9_PROF=1` for the `prof` command |
| `T9_RX_DEBUG=1` | receiver serial test commands for a board without a panel or buttons (`main/rxdebug.c`), in both images |
| `T9_PORT`, `T9_ESPTOOL`, `T9_BAUD` | serial port, esptool command and speed (default 460800) for `./t9 flash` |

`./t9 flash` writes the bootloader at 0x0 (0x1000 on a classic ESP32), the partition table at 0x8000 and `t9.bin` at 0x10000. For boards with a receiver, it also writes `rx` and a blank `otadata`. When `full.sh` has made `carts.img` and `user.img`, it writes them too, which replaces the games on the board.

### Build checks

The build fails after linking if:

- Code and read-only data need more 64 KB pages of PSRAM than `xip_psram_kb` allows (1408 KB in `boards/chips/esp32s3.json`).
- Static data in PSRAM (`.ext_ram.bss`) extends past `T9_PSRAM_STATICS_KB` in the board header.
- Static data leaves less than 16 KB (`DRAM_MARGIN_KB`) free in the internal data segment. Use `TC_BIG_BSS` for infrequently used static data that can go in PSRAM.
- A host hook of the firmware is missing in an image (`hooks_check.py`). The linker gives no error for it, because the engine has weak defaults of the hooks. Add a hook that a board does without to `hooks_check.py`, with the reason.

### ESP-IDF configuration

Common settings are in `sdkconfig.defaults`, with chip-specific settings in `sdkconfig.defaults.<chip>`. The engine image uses `sdkconfig.xip.esp32s3`, the receiver uses `sdkconfig.receiver`.

The receiver build requires `T9_RECEIVER_IMAGE=1` in the environment.

With `bootloader_components/xmc_tolerate` the same image also boots on XMC flash chips that are unknown to the start-up check of ESP-IDF.

## Whole-flash image and carts

After `./t9 firmware` and `./t9 build`, run `sh firmware/t9/full.sh BOARD [BOARDS_DIR]` to make an image the size of the board's flash.

`build/<board>/<board>-full.bin` contains the bootloader and partition table, empty `otadata`, `t9.bin`, the receiver and two cart volumes:

- `carts` holds the carts listed in `builtin.txt`. If the partition is too small for all of them, the last ones go to `user`.
- `user` holds every other cart in `engine/build/device-carts.list`.

The carts in `separate.txt` are in no full image. Install them from their files in `engine/build/shelves/`, which is also `tiny9-carts.zip` of a release ([device.md](../../docs/device.md)).

A cart that needs a bigger display than the board has is left out of both, and so are the games of such an emulator. You can see every cart that is left out, and the reason, in the output of `full.sh`.

A board with a small `user` volume can have its own list, `BOARDS_DIR/BOARD.carts`, with one entry a line:

- `KEY` adds a cart to `user`. The carts are added in this order while they fit.
- `builtin KEY` adds a cart to `carts`, after those of `builtin.txt`.
- `reserve KB` is the space to keep free in `user`.

For a board with PSRAM, `full.sh` stops if a WASM program of the `carts` partition has no machine code.

Writing the whole-flash image erases the games and saves on the board ([device.md](../../docs/device.md)). Use `esptool write-flash 0x0 FILE` or set the address to 0 in esptool-js.

### Writing just the carts partition

`python3 firmware/t9/carts.py --partition-table firmware/t9/build/<board>/partition_table/partition-table.bin --port PORT launcher=launcher.t9 game=game.t9` replaces the whole `carts` partition and nothing else. Use `--image-only FILE` to make an image without a board, or `--dry-run` to print the esptool command.

The cart named `launcher` is the shell. A file that isn't a cart becomes a data cart for the program whose `opens` record has that extension. Files without a matching program are rejected.

## Debug image

    T9_DEBUG_SHELL=1 sh firmware/t9/build.sh esp32s3-headless-uart

The serial test commands work without a panel. On `esp32s3-headless-uart`, the console uses UART0. Boards with `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG` use the chip's USB port (`main/dbg_rx.c`).

Send one command per line. Commands run between frames, with `DONE` at the end of each reply. See the comment at the top of `main/debug_shell.c` for commands and output.

For a checked command, append `*` followed by the 8 hex digits of the line's CRC-32. `command(ser, line)` in `shot.py` adds the suffix and resends garbled lines.

### Screenshots

Save the screen as a PNG with `python3 firmware/t9/shot.py PORT OUT.png`. The board is not reset. Other programs may reset it when they open the port.

### Errors

A Lua frame error prints `[tiny9] error in _CALLBACK, frame skipped: MESSAGE`. A fault that ends the program prints `T9ERR prog=KEY frame=N | text`.

### Smoke test

Flash a board with the debug image and the carts in `carts`, install `pyserial` on the computer and run `python3 firmware/t9/smoke.py PORT`.

## Memory

On boards with PSRAM the engine task has a 48 KB stack in PSRAM. Without PSRAM, the engine runs in the main task with a 16 KB stack. The core gets one memory block from the host (`tc_host_arena`, `engine/core/arena.h`). If it cannot be allocated on a board without PSRAM, `STOPPED: ...` is printed on the console and the firmware stops.

On boards with PSRAM the firmware also runs from it (`CONFIG_SPIRAM_XIP_FROM_PSRAM`), so flash is not mapped into memory. Read flash with `esp_partition_read`.

### PSRAM layout

On an 8 MB board, PSRAM is divided in this order:

1. Firmware pages (`xip_psram_kb`).
2. IDF allocations before `app_main` (`psram_boot_kb`).
3. The engine area (`main/t9mem.c`).
4. `T9_PSRAM_RESERVE_KB` for save and settings buffers, the engine stack, cart directory, hibernation sector and picture.

The same total is computed in `boards/tools/board_memory.py` from `boards/chips/esp32s3.json`.

One heap for Lua or WASM (the memory of machine code too) gets the rest of the engine area, 2624 KB on S3 boards. Boot stops in `t9mem_promise` if the largest available heap block is smaller than `heap_kb`.

## Second core

On chips with two cores, `terrain`, `planet` and `gridview` are drawn on both (`main/par_core.c`). The boot log has `column renderers on both cores` or `on one core`.

## Cart machine code

See [`engine/aot/README.md`](../../engine/aot/README.md) for the format. `aot_api.c`, the engine API table, is generated from `engine/tools/api.def`.

The debug shell prints `aot=1` for programs running as machine code.

Boards that include the Game Boy program need `heap_kb` of at least 1280, matching its declared memory.

## Panels, buttons and audio

### Panels

Panel transports are in `firmware/bringup/main/drv_*.c`. ST7567 is the one type that still needs a transport: the firmware runs with a blank screen and logs a message. The steps to add one are in [`docs/boards.md`](../../docs/boards.md#adding-a-display-type).

Check a new board's wiring with the small test image in `firmware/bringup`: run `sh firmware/bringup/build.sh BOARD [BOARDS_DIR]`. It selects the panel variant, draws a test pattern and reports button changes on the console and screen. Boards with I2S pins beep once at startup.

### Buttons

Buttons are GPIO pins or an MCP23017 (`buttons.source`). There is no debouncing: the core detects edges per frame.

### Audio

Every audio call from the core takes a mutex through a linker `--wrap` shim, because the engine task and the audio output task both use the synthesizer.

Run `python3 gen_audio_wrap.py main audio.h` to generate `audio_wrap.c` and `audio_wrap.cmake`. `test.sh` fails if either is out of date.

## Tests

Run `sh firmware/t9/test.sh` on the host, without a board or ESP-IDF.
