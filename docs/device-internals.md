# Firmware internals

`firmware/t9` runs the Tiny9 engine core on ESP-IDF. Board-specific code and configuration are generated from the board file (see [`boards.md`](boards.md)).

Device instructions are in [`device.md`](device.md). For builds on another machine, the serial debug image and flash offsets, see [`firmware/t9/README.md`](../firmware/t9/README.md).

## Partitions

Use `firmware/t9/partitions-16mb.csv`, `-8mb.csv` or `-4mb.csv` to match the board's flash size.

| Flash | factory | rx | saves | carts | user | hib |
|---|---|---|---|---|---|---|
| 16 MB | 2 MB | 2.25 MB | 1 MB | 768 KB | 7.4 MB | 2.5 MB |
| 8 MB | 1.75 MB | 2.25 MB | 0.5 MB | 640 KB | 1 MB | 1.75 MB |
| 4 MB | 2.1 MB | none | 128 KB | 1.7 MB | none | none |

![Flash partitions of 16, 8 and 4 MB, drawn to scale](img/memory-flash.svg)

Changing the partition table requires rewriting the whole flash, erasing everything in `user`.

The launcher, the shared instruments of the songs and the emulators listed in `firmware/t9/builtin.txt` are in `carts`, a partition that is read-only on the device. `carts.py` writes it from outside the device.

Games included in a full image share `user` with uploaded files and can be deleted.

## The user volume

`user` is a raw partition with its own file format (see `firmware/t9/main/uvol.c`). Files start on 4 KB sector boundaries with a 128-byte header containing the name, length and CRC.

Each file is stored contiguously. The volume is never defragmented, so after many deletions the longest free run can be shorter than the free space. If an upload does not fit, you get the longest free run and the space required in the error, and can delete a file to make a longer run.

Files left unfinished by a power cut are discarded at startup.

Uploaded ROMs, tapes and similar files are stored as data carts for the program whose `opens` record lists the extension. See "User files" in [`cart.md`](cart.md).

## The memory card

On boards with an `sd` section, insert the microSD card before starting the device. Card detection happens only at startup. The card is mounted as a second FAT volume. FAT12, FAT16 and FAT32 work, exFAT does not.

Card files appear after files on the user volume, with keys of the form `s/<name>`. They support the same operations as files on `user`: starting, deleting and reading byte ranges.

Uploads always go to `user`. Saves are keyed by program and kept in the `saves` partition, so removing the card doesn't lose your progress.

## Two images and Wi-Fi

Two applications are built from the same sources. All Wi-Fi code is in the receiver image (`rx`, `build/<board>-rx/t9.bin`). The engine image (`factory`) has none.

For boards with PSRAM and at least 8 MB of flash, `boards/tools/board_gen.py` writes `#define T9_RECEIVER 1`, enabling "Receive over Wi-Fi" on the launcher's shelf "Add a game".

Selecting this entry restarts the board into `rx`. The next boot runs `factory`, including after a power cut on the receiver screen.

Each receiver session starts a WPA2 soft-AP with a new 8-character password. The password is not stored.

The receiver is a captive portal: every DNS query returns its address. Its single web page uses these calls:

| Call | What it does |
|---|---|
| `PUT /put?n=NAME` | uploads a file |
| `GET /api/storage` | lists files, saves and volume usage |
| `GET /get?k=KEY` | downloads an item as stored (a ROM as the ROM). Saves and the hibernation snapshot are not served |
| `POST /api/delete?k=KEY&saves=0\|1` | deletes an item, and its saves with `saves=1` |

The page sends the phone's time with every request (`t`, milliseconds since 1970). This sets the device clock. Until then, `clock()` returns 0.

Time survives the restart into `factory` and hibernation if the RTC keeps running through wake-up. After a power cut it is set again by the next request of the page. An RTC chip that keeps time with the board powered off is not supported.

Game sound and the radio never run together. Hibernation and machine code execution are unavailable in the receiver, though carts containing machine code can be uploaded there and run in `factory`.

## Memory

ESP32-S3 boards with 8 MB of PSRAM have a 2624 KB Lua heap (`heap_kb`) and a 768 KB code pool (`pool_kb`). Cart files are limited to 448 KB (`file_max_kb`).

The records of `gridview`, the rows of `planet`, the particle pool and the music count against `heap_kb`. A song takes 12 bytes per event (plus 5 bytes per cell while a tracker grid is compiled), and a MOD, XM or S3M file takes 1.7 to 6 times its size. The scratch window (`body_kb`) is only for unpacking cart data: installs, `data` and `data_read`.

The ESP32-C3 example allows a 130 KB heap and a 16 KB pool. The ESP32 example allows 122 KB and 16 KB respectively. On these boards the saves and the cartridge directory use the same internal heap. The column renderers run on one core on a heap under 1 MB.

![SRAM and PSRAM of an ESP32-S3 board and of the boards without PSRAM, drawn to scale](img/memory-ram.svg)

### Running from PSRAM

On boards with PSRAM, the engine image is copied there at startup and executed in place (XIP from PSRAM). `build.sh` checks that it fits in the 1408 KB reserved for `xip_psram_kb` in `boards/chips/esp32s3.json`.

Without PSRAM, the engine's memory block comes from the heap at startup. Allocation failure stops the image with `STOPPED: ...` on the serial console.

Hosts with their own loop should call `tc_idle()` while waiting for the next frame. It runs Lua garbage collection in the remaining frame time.

### WASM and machine code

On boards with PSRAM, WASM programs run using the machine code included in the cart (see [`engine/aot/README.md`](../engine/aot/README.md)). Carts without machine code for the chip run through wasm3.

Built-in carts run without asking. For carts you install yourself, the engine asks before running machine code. See "Machine code in a cart" in [`cart.md`](cart.md).

## Saves and settings

Saving happens during play. A second after a program changes its save, the core asks the host to write it to flash. Opening the menu or exiting the program triggers an immediate write.

### Records on flash

A save takes as many 4 KB sectors as it needs: a small save takes one, a 64 KB save takes 17. Trailing zero bytes of a save are not stored. Writes are atomic: a power cut during a write leaves the previous version in place.

The save of one program is never overwritten to make room for another. When there is no room, the new save is refused, the older version stays, and a message is shown on the screen. Deleting a save or a game with its saves on the launcher's Storage screen makes room, and the refused save is then written. Room for a second version of the largest save is always kept free, so a program that has a save can save again.

| Flash | Saves partition | Small saves (up to 3968 bytes) | Saves of the largest size |
|---|---|---|---|
| 4 MB | 128 KB | 31 | 15 of 4 KB |
| 8 MB | 512 KB | 127 | 6 of 64 KB |
| 16 MB | 1 MB | 255 | 14 of 64 KB |

### Settings

System settings (volume, brightness and so on) are in the `settings` partition. Changes are written immediately.

## Power and hibernation

If your board has a switch that cuts the power, the saves made during play keep your progress: at most the last second is lost, and the next start opens the launcher.

To turn the device off and resume the game later, select "Turn off" in the menu or hold MENU alone for 1.5 s on a board that supports it. The board writes a snapshot before sleeping. Snapshots range from 0.3 to 2.5 MB.

Writing a 1.85 MB snapshot takes 8.6 s on an ESP32-S3 with 80 MHz flash, and waking takes about 2 s. Turning off within about 10 s of a wake can add up to 9 s.

The last 68 KB of `hib` is unavailable for the snapshot. Pages that are all zero are not written and the rest are compressed. If the snapshot still exceeds the space, "Not turned off: too big to save" appears and the game keeps running.

## Battery, brightness and volume

### Battery

The battery pin is read through the board's voltage divider. The icon level scales linearly from `empty_mv` to `full_mv`.

Set `low_mv` using the battery voltage at rest. The reading drops under load, and the icon blinks at or below this threshold.

On USB, the pin follows the charger voltage. A bolt replaces the battery level at or above `charging_mv`.

### Brightness

Panels with a backlight pin (`bl`) use PWM at `bl_hz`. The Brightness menu row or MENU+Y selects one of 6 steps from `bl_min` percent to 100 %. The selection is saved in settings.

After 30 s without a button press, the screen dims to the lowest step. The next press only restores brightness and isn't passed to the game or menu.

### Volume

System volume 10 corresponds to the board's `audio.max_db`. Lower steps scale proportionally.

A low battery reduces output by another 3 dB.

## The MENU button

A short MENU press opens the system menu on release. Holding MENU and pressing another button invokes a shortcut, with a short caption over the picture. These presses don't open the menu or reach the game.

| Shortcut | Action |
|---|---|
| MENU+UP, MENU+DOWN | volume, repeats while held |
| MENU+LEFT, MENU+RIGHT | Picture mode (how a program's gray or color picture is reduced to 1 bit) |
| MENU+B | mute, and again to unmute |
| MENU+X | invert the screen |
| MENU+Y | next backlight step, wrapping round |
| MENU alone for 1.5 s | turn off (on a board that can hibernate) |

Without a MENU button, hold START+SELECT for 1 s to open the menu. Shortcuts are unavailable on these boards. In the browser, Esc is MENU. The launcher's menu has a "Shortcuts" screen with the ones that work on the device.

## Sound and the microphone

Boards with an `audio` section play the core's mixer output over I2S. The mixer produces 22050 Hz mono audio. For amplifiers such as the MAX98357A that don't accept this rate, it is resampled to `audio.rate` (44100 or 48000).

There are two choices for `audio.device`:

- `max98357a` (default) is a plain I2S amplifier.
- `es8311` is a codec requiring a master clock on `audio.mclk`. Its registers are set over I2C at `audio.codec_addr`.

`audio.amp` accepts a GPIO or an expander pin and switches the amplifier off after 2 s of silence.

Setting `audio.din` enables microphone input while the launcher's "receive by sound" screen is open. Input can come from the ES8311's ADC or an I2S microphone such as the INMP441 in `audio.mic_slot`.

## Tests without a board

```sh
sh firmware/t9/test.sh
```
