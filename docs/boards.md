# Boards

Board files in `boards/` are shared by the engine, web page, `tiny9` tool and firmware. A board file is one JSON file with the chip, the engine memory limits and the wiring.

Start with an example below when adding a board. [`boards/README.md`](../boards/README.md) lists all keys, types and allowed ranges.

| File | What it is |
|---|---|
| `boards/<id>.json` | One board: `limits`, `chip`, `hardware` |
| `boards/panels.json` | Display types, bus, default size and colors, encoder and required pins |
| `boards/chips/<id>.json` | IDF target, cores, clock, RAM, usable GPIOs and cost model coefficients |
| `boards/tools/board_gen.py` | Checks the files and writes `boards/generated/` |
| `boards/generated/` | C headers and an sdkconfig fragment per board. Committed to the repository. `--check` fails when they are out of date. |

## Example boards

| Id | Chip | Display | Notes |
|---|---|---|---|
| `esp32s3-ls027b7dh01` | ESP32-S3, 16 MB flash, 8 MB PSRAM | LS027B7DH01 2.7" memory LCD, 400x240 | Default for the web page and `tiny9` |
| `esp32s3-st7305` | ESP32-S3 | ST7305 2.9" reflective LCD, 384x168 | `documented`, init table from https://github.com/ziustc/u8g2_st7305_168x384_f_4w_hw_spi |
| `esp32s3-st7305-42` | ESP32-S3 | ST7305 4.2" reflective LCD, 400x300 | `documented`, init table from the Waveshare 4.2" example |
| `esp32c3-st7567` | ESP32-C3 | ST7567, 128x64 | No WASM, small Lua heap, a simple game list, no display driver |
| `esp32-ssd1306` | ESP32 without PSRAM | SSD1306 OLED, 128x64 | No WASM |
| `esp32s3-axs15231b-480x320` | ESP32-S3, 16 MB flash, 8 MB PSRAM | AXS15231B color LCD 480x320 over QSPI | Colors row in the system menu, panel reset on a TCA9554 expander |
| `esp32s3-headless` | ESP32-S3 | none | For checks without a display |
| `esp32s3-headless-uart` | ESP32-S3 | none | Keeps the console on UART0 for the debug image |

Check `status` before using an example: `verified` means wired and tested, `documented` means written from the datasheets, so check the wiring first with the small image of step 5 below, and `unverified` means a starting point whose pins you check against your board. `esp32c3-st7567` and `esp32-ssd1306` are `unverified`, the others are `documented`.

## What's in a board file?

`chip` names the chip description in `boards/chips/`. The `limits` section sets the Lua heap and code pool sizes, cart and save limits, and whether WASM and the sound modem are available to games.

On an ESP32-S3 board a WASM program runs from its machine code (`docs/cart.md`, "Machine code") when its image fits `pool_kb` (768 KB on the ESP32-S3 example boards). The program's memory counts against `heap_kb` (2624 KB). The machine code does not count against `file_max_kb`.

Doom does not fit in the flash of an 8 MB board. The program with its machine code and the data cart Freedoom: Phase 1 (`freedoom1.t9`) take 3.2 MB, and the partition for carts and saves (`user`) of such a board has 1 MB. Put both carts on a memory card.

Most wiring goes under `hardware`: display variants and pins, buttons, audio and so on. Flash and PSRAM are specified here too.

At least 6 buttons are required. Choose from `up down left right a b x y start select menu`. Order doesn't matter.

## Adding a board

1. Copy the closest example from `boards/` to `boards/<id>.json`. Set `id` to match the file name.
2. Adjust `limits`, pins and the panel variant. List pins already used by the module under `reserved`.
3. Run `python3 boards/tools/board_gen.py` and fix any reported errors. Commit the files in `boards/generated/`.
4. Test without hardware using `tiny9 check game.lua --board boards/mine.json`. The tool reads the board file directly. The web page needs a catalog entry: run `python3 boards/tools/board_gen.py --variants boards/mine.json > mine.json`, then select "Load a board file" and open `mine.json`, or open the page with `?board=<address of mine.json>`.
5. For wiring tests, build the small image with `sh firmware/bringup/build.sh <id>` (needs Docker). Build the full firmware with `./t9 firmware <id>` (see [`device.md`](device.md)).

Board files can be outside `boards/`, but their folder must be inside the repository. Select it with `--boards DIR` or `T9_BOARDS_DIR`.

## Board generator

    python3 boards/tools/board_gen.py                 # check every file, write boards/generated/
    python3 boards/tools/board_gen.py --check         # exit 1 when boards/generated/ is stale
    python3 boards/tools/board_gen.py --boards DIR    # board files of another folder (output in DIR/generated)
    python3 boards/tools/board_gen.py --variants boards/mine.json > mine.json    # the catalog entry of one board file
    python3 boards/tools/test_board_gen.py            # the tests of the generator

### What the generator checks

If a check fails, generation stops and no files are written.

- Memory: The firmware copy, engine block, `heap_kb`, save buffers and engine reserve must fit in PSRAM, or in `free_kb` on boards without PSRAM together with the saves, the cartridge directory, the column worker and a reserve. See `boards/tools/board_memory.py` for the calculation.
- JSON: Unknown or repeated keys, wrong types and out-of-range values are errors.
- GPIOs: Pins must be available on the chip and not reserved. Each pin can be assigned once per variant. Input-only pins cannot be outputs. List strapping pins in `allow_strapping`.
- PSRAM: The chip must support the selected mode.
- Display: All required panel pins must be assigned. Two variants also require a `panel_select` pin.
- Buttons: At least 6 are required.
- I2C and expanders: I2C pins must be free of other assignments. Expander addresses must be in 0x20..0x27, with each expander pin assigned once. GPA7 and GPB7 cannot be used for buttons.
- Wake: `wake` must be an RTC GPIO shared with a button or an `int` pin.
- Console: UART0 console pins must be free of other assignments.

## Adding a display type

An encoder converts the 1-bit frame to the display's byte format. A separate driver (the transport) sends those bytes to the display.

1. Add an entry to `boards/panels.json` with the `bus` (`spi`, `i2c` or `none`), default dimensions (`w`, `h`) and colors (`ink`, `paper`). Set `encoder` to a file name in `engine/panels/` or `none`. Under `pins`, give each pin a role and direction. List the `optional` pins and bus `defaults`.
2. Write any required encoder in plain C in `engine/panels/`, with a test alongside it. Encoders work with byte buffers. SPI, I2C, DMA and pin handling belong in the driver. Dimensions come from the board, and `tc_screen()` provides the frame (1 bit per pixel, most significant bit first, ink = 1). See `engine/panels/panels.h` and the existing encoders: `panel_ls027b7dh01.c`, `panel_st7305.c`, `panel_ssd1306.c` and `panel_rgb565.c`.
3. Implement `init`, `present` and `tick` in a `bu_driver` in `firmware/bringup/main/`. Examples are in `drv_ls027b7dh01.c`, `drv_st7305.c` and `drv_oled.c`. Name the driver after the panel type.
4. Declare the driver in `bu.h`, add it to `driver_for` in `firmware/t9/main/main.c` and include it in `firmware/t9/main/CMakeLists.txt`.
5. Set the display type in the board file and run the generator.

ST7567 is the one display type that still needs a driver. Until you add one, a board with it runs the firmware with a blank screen and a line about the driver in the log.

## Color panels

The only color panel is `axs15231b-35` (480x320, RGB565 over QSPI). Setting `"color": true` for a panel type in `boards/panels.json` enables conversion from the 1-bit frame, with one color for ink and another for paper.

Use the Colors row in the system menu to select the board's own pair or a preset from `boards/colors.json`. Presets have a contrast ratio of at least 4:1.

Set `max_refresh_hz` to the maximum rate the bus can send whole frames. A 480x320 RGB565 frame takes 15.4 ms over QSPI at 40 MHz, giving a limit of 60 frames a second.
