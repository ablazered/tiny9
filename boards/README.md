# Board files

To add a board, copy one of the files in this directory to `boards/<id>.json` and follow [`docs/boards.md`](../docs/boards.md).

Run the commands from the root of the repository. After editing a board file, run `python3 boards/tools/board_gen.py` to check all boards and regenerate `boards/generated/`, which is committed. Tests: `python3 boards/tools/test_board_gen.py`.

Generator options:

- `--check`: an error if the generated files are out of date.
- `--boards DIR`: board files from another directory. Output goes in `DIR/generated` unless `--out` is given.
- `--variants BOARD.json`: print the catalog JSON for that board file. Load it in the web page with the file picker or `?board=<address>`. On the command line, use `tiny9 check game.lua --board FILE`.

## Top-level keys

Along with `limits`, `chip` and `hardware`, a board file has these keys:

| Key | Meaning |
|---|---|
| `id` | File name without `.json` |
| `name` | One-line display name |
| `status` | `verified` (wired and tested), `documented` (written from the datasheets) or `unverified` (a starting point whose pins you check against your board) |
| `note` | Free text |
| `default` | Set to `true` in at most one file to choose the host's default board. Otherwise the first file in name order wins |
| `emulates` | Optional id of a chip without PSRAM (a file in [`boards/chips/`](chips/)), for testing on a board without PSRAM. The firmware is built for `chip` and runs with the memory limits of the emulated chip. Its speed is not reproduced |

## `limits`

Builds for several boards use the largest value of each limit. All sizes must be integers of at least 1.

| Key | Meaning |
|---|---|
| `heap_kb` | Lua heap size and upper limit on WASM memory (`memory.grow`). Music, gridview records, `planet()` rows and the particle pool are taken from it |
| `pool_kb` | Space for one program's code. Allow about 1.1 to 1.3 KB per KB of source. Compiled arrays share the pool with the source during compilation |
| `file_max_kb` | Largest cart file (size of the file window) |
| `body_kb` | Largest unpacked body. The scratch window (for unpacking cart data) and the data window are each this size |
| `store_kb` | Flash space for carts. The only size limit for a ranged data cart |
| `save_kb` | Save size per program |
| `wasm`, `modem` | Set to `true` to enable WASM programs and the sound modem, respectively |

## `chip`

Set `chip` to the id of a file in [`boards/chips/`](chips/). Chip files contain:

| Key | Meaning |
|---|---|
| `id`, `idf_target`, `cores`, `cpu_mhz`, `ram_kb` | Chip id, IDF target, core count, CPU frequency and the internal SRAM that holds data (`ram_kb`): 328 KB on ESP32, 512 KB on ESP32-S3, 400 KB on ESP32-C3 |
| `free_kb` | Internal heap free when `app_main` starts on a board without PSRAM |
| `xip_psram_kb`, `psram_boot_kb`, `psram_after_kb` | PSRAM used by firmware pages, IDF before `app_main` and the image after the engine area, respectively. Only for chips with PSRAM |
| `ns[9]` | Cost coefficients for the timing model (`engine/core/board.h`) |
| `flash` | `mode`, `mhz` |
| `gpio` | `valid`, `input_only`, `strapping`, `usb`, `uart0`, `rtc`, `octal_psram` |

## `hardware`

| Key | Meaning |
|---|---|
| `flash_mb` | Flash size, written to `sdkconfig.board` |
| `psram` | `{mode: octal or quad, mhz, mb}` or `null`, written to `sdkconfig.board` |
| `panels[]` | Display variants, described below |
| `panel_select` | `{gpio, pull: up or none, low, high}`, required for 2 variants. The pin is read at boot. Set `low` and `high` to the `variant` id for each level |
| `buttons` | Button wiring, described below |
| `wake` | Optional deep-sleep wake pin: `{gpio, level: low or high}`. Use an RTC GPIO (`rtc` in the chip file). For a button use its pressed level, for the expander `int` pin use `low`. Generated as `T9_WAKE_GPIO` and `T9_WAKE_LEVEL` |
| `audio` | I2S output and microphone, described below |
| `power` | Battery measurement, described below |
| `i2c` | `{sda, scl, hz?, devices?}`. Separate from the button expander bus. `hz` ranges from 10 kHz to 1 MHz (default 400 kHz). In `devices`, map each other chip's name to its 7-bit address. Duplicate addresses are rejected |
| `expander` | `{chip: tca9554, addr, pins?}`, an 8-bit output expander on `i2c`. Use `pins` to describe wiring for `EXIO0` to `EXIO7`. Leave out the panel reset and `pmic.irq` |
| `pmic` | `{chip: axp2101, addr, irq?}` on `i2c`. `irq` is an expander pin. Set `power.source` to `axp2101` for cell voltage and charging status. "Turn off" cuts power after the hibernation snapshot. Use the power key to start the board |
| `sd` | MicroSD slot on a separate SPI bus: `{host, miso, mosi, sclk, cs, khz?}`. Choose the `host` not used by the panel, 1 (SPI2) or 2 (SPI3). `cs` is `{"gpio": N}` or `{"expander": "EXIOn"}`. `khz` ranges from 400 to 40000 (default 20000). The card is mounted as a second FAT volume |
| `reserved` | `{"GPIO": "reason"}` for pins already used by the module or board. Assigning these pins is an error |
| `allow_strapping` | `{"GPIO": "reason"}` for intentional use of strapping pins. Listed pins produce warnings, unlisted ones are rejected |
| `sdkconfig[]` | Extra lines for the sdkconfig fragment |

### `panels[]`

Each entry needs a `name` and a unique `variant` id, also used as the profile id. Choose a `panel` type from `panels.json` and add a `bus` with pins listed by role. QSPI data pins are `d0` to `d3`.

Entries can override `w`, `h`, `ink` and `paper`. Color panels require `ink` darker than `paper` and a contrast ratio of at least 4:1.

| Key | Meaning |
|---|---|
| `host` | IDF controller host. For SPI panels, `SPI2_HOST` is 1 and `SPI3_HOST` is 2. For I2C use the port number |
| `hz` | Bus clock, 1 kHz to 80 MHz |
| `max_refresh_hz` | Panel refresh limit in pictures per second, up to 1000. Set to 0 or omit for no cap |
| `mode`, `addr`, `cs_active` | SPI mode, I2C address and chip select polarity (`low` or `high`), respectively |
| `rotate` | Rotate the picture by 1 or 3 quarter turns for a portrait panel |
| `init` | Controller init table to use |
| `bl_hz`, `bl_min` | Backlight PWM frequency (100 to 40000, default 5000) and dimmest step in percent (1 to 100, default 10). Set `bl` to the PWM pin for 6 brightness steps from `bl_min` to 100 %. Without `bl` there's no brightness setting |
| `reset` | A GPIO, `GPA0` to `GPB7` on the button expander, or `EXIO0` to `EXIO7` on the TCA9554 (generated as `reset_x`) |

Panel types and defaults are in `boards/panels.json`. The `bus` is `spi`, `qspi`, `i2c` or `none`. In `pins`, each role maps to a direction. Settings listed in `optional` and `defaults` can be omitted.

Color panels have `color` set to `true`, with default dimensions and colors in `w`, `h`, `ink` and `paper`. The `encoder` is the file in `engine/panels/` that produces the panel's bytes, or `none`.

### `buttons`

Assign at least 6 buttons in `map`, using the names `up down left right a b x y start select menu`. Order in `T9_BTN_LIST` doesn't matter. The host looks up `TC_BTN_*` by name.

With the default `source` of `gpio`, `map` takes GPIO numbers directly. Set `active` to `low` or `high`. Only `internal` is supported for `pull`. Input-only pins need a pull resistor on the board and their GPIO numbers in the list `external_pull`.

For an I2C button expander, set `source` to `mcp23017` and `active` to `low`. Use `GPA0` to `GPB7` in `map`. `GPA7` and `GPB7` cannot be used for buttons.

| Key | Meaning |
|---|---|
| `addr` | 0x20 to 0x27, written as a number (32 to 39) |
| `sda`, `scl` | The chip's GPIOs |
| `hz` | 100 kHz to 1.7 MHz, default 400 kHz |
| `int` | INT line, open drain and active low |
| `int_shared_with` | Other role sharing the `int` pin, for example `audio.dout` |

### `audio`

I2S output needs `i2s` (port 0 or 1), `bclk`, `ws`, `dout` and `rate` (8000 to 192000 Hz). Core audio is resampled to `rate`.

For a microphone, add its data pin as `din`. Set `mic_slot` to `left` (default) or `right`.

The default `device` is `max98357a`, a plain I2S amplifier. It does not accept `mclk` or `codec_addr`.

An `es8311` requires `hardware.i2c` and a master clock pin (`mclk`) running at 256 x `rate`, with `rate` limited to 8000 to 48000 Hz. Set `codec_addr` to 24 (default, chip CE low) or 25.

An amplifier enable pin goes in `amp` as `{"gpio": N}` or `{"expander": "EXIOn"}`.

Use `max_db` to limit output for the amplifier or speaker. It accepts -40 to 0 dB relative to full scale (default 0). System volume 10 uses this level, with lower steps scaled proportionally.

### `power`

Battery settings are optional. For a battery indicator, set `battery_adc` or choose `axp2101` as the `source`.

| Key | Meaning |
|---|---|
| `source` | `adc` (default) or `axp2101` |
| `battery_adc` | ADC pin |
| `divider` | Voltage divider factor, at least 1 (2.0 for 100k/100k) |
| `atten_db` | ADC attenuation: 0, 2.5, 6 or 12 (default) |
| `full_mv`, `empty_mv`, `low_mv` | Cell voltages in millivolts, required with `battery_adc` or `axp2101`. Set `empty_mv < low_mv < full_mv`. The level varies linearly from `empty_mv` (0 %) to `full_mv` (100 %), with a low-battery warning at `low_mv` |
| `charging_mv` | Set above `low_mv` if the battery pin follows charger voltage on USB. At or above this value, the indicator shows a bolt. A full cell can give the same reading, so the bolt can mean "charging" or "full" |

With `axp2101`, the three cell voltages are still required. Charging status comes from the chip. `charging_mv` and the pin settings are rejected.

## What the generator rejects

If a check fails, you get the reason and no files are written. Warnings for `allow_strapping` pins go to stderr.

### Memory limits

The limits must fit in the board's PSRAM, or in `free_kb` without PSRAM, together with what the engine and firmware take. Memory errors include an allocation breakdown from `boards/tools/board_memory.py`.

### Board files and wiring

Repeated or unknown JSON keys, `NaN` and `Infinity` are rejected. The chip must support the selected PSRAM mode. LS027B7DH01 panels are limited to 255 rows, SSD1306-layout panels to 256x256.

Wiring checks:

- Assign all required panel pins and at least 6 buttons.
- Each GPIO must be available on the chip and used only once per variant. Pins in `reserved` and pins used for octal PSRAM or USB are unavailable.
- UART0 pins require `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` in `sdkconfig`. List intentional strapping pin use in `allow_strapping`.
- Input-only GPIOs cannot be used for output or I2C. Buttons on these pins need an `external_pull` entry.
- Expander pins cannot be assigned twice. An expander cannot provide the panel reset when buttons are wired to GPIOs.
- Expander buttons must be active low. With `int_shared_with`, the named role must use the `int` GPIO.
- The `wake` pin must be an RTC GPIO wired to a button or the expander `int` line.

## Generated files

Each board's files go in `<boards directory>/generated/<id>/`:

- `t9_board.h`: a `tc_board` struct per variant with display settings and limits.
- `t9_pins.h`: pin assignments.
- `sdkconfig.board`: target, flash, PSRAM and CPU settings, plus lines from `sdkconfig[]`.

`t9_catalog.h` has every board variant, for the web page, CLI and tests. The JSON version is `catalog.json`.

## Colors

Panel types with `"color": true` have a Colors row in the system menu. The first choice uses the board's `ink` and `paper`. Other choices come from `boards/colors.json`.

Pictures remain 1 bit.

Each preset needs a name in all nine menu languages, `ink` and `paper` values, and the device it imitates. Include the source of the values and a grade:

- A: The emulator's or vendor's own table.
- B: A community palette, a calculation or a replica.

Ink must be darker than paper, with a WCAG contrast ratio of at least 4:1.
