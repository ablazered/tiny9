# Running Tiny9 on a board

Tiny9 runs on ESP32, ESP32-S3 and ESP32-C3 boards with a display and a few buttons.

The firmware, the games and the emulators are tested on real ESP32-S3 boards: see [What has been tested](#what-has-been-tested).

## What you need

To run everything (WebAssembly games, larger games, file transfer over Wi-Fi) you need an ESP32-S3 with 8 MB of PSRAM and at least 8 MB of flash. The full release image (see "Flash a release") needs 16 MB. The default is an ESP32-S3 with a 400x240 LS027B7DH01 memory LCD, described in `boards/esp32s3-ls027b7dh01.json`.

A board without PSRAM runs only small Lua games. The 128x64 ESP32-C3 and ESP32 example boards are in this group, and their game menu is written in C.

In [`boards/`](../boards/) there is one JSON file per board with the display setup, button pins and game memory limits. Check the `status` of a file before wiring anything from it:

- `documented` means we wrote the file from the datasheets.
- `unverified` means the file is a starting point: check its pins against your board.

If your wiring is different, write your own board file: see [boards](boards.md).

## Flash a release

Find your board in the release: its file is `tiny9-<board>.bin`. For an ESP32-S3 board it is the complete flash image: firmware, launcher, emulators and most of the games from the web page. For the ESP32 board it is the firmware. For an ESP32-C3, start from `boards/esp32c3-st7567.json` and [build the firmware](#build-it-yourself) for your display.

Doom and the song Absolute XTC are not in the image. You can find them, with all the other games as separate files, in `tiny9-carts.zip` of the release. Unpack it and add the files [over Wi-Fi](#files-over-wi-fi) or from a [microSD card](#microsd-cards). If a game has a folder of its own, add every file in it: Doom has two.

When you flash this image, any games and saves already on your board are erased.

Connect the board to your computer over USB, then run:

```sh
esptool write-flash 0x0 tiny9-esp32s3-ls027b7dh01.bin
```

Or flash it from Chrome or Edge on a computer, without installing anything: open [esptool-js](https://espressif.github.io/esptool-js/) by Espressif, connect to the board, select the file and set the flash address to 0x0.

With some flash chips there are two error lines in the serial log at every start: `XMC flash startup fail` and `Failed to set QIE bit, not enabling QIO mode`. The board works normally, but the flash is read in the slower DIO mode.

## Build it yourself

```sh
./t9 firmware esp32s3-ls027b7dh01
T9_PORT=/dev/ttyACM0 ./t9 flash esp32s3-ls027b7dh01
```

The firmware is built in Docker, and you'll find it in `firmware/t9/build/esp32s3-ls027b7dh01/`. If your user can't run Docker directly, set `DOCKER="sudo docker"`.

If you want the full image used in releases, first run `./t9 build`, then `sh firmware/t9/full.sh esp32s3-ls027b7dh01`.

## Put games on the board

Run `./t9 build` first to make the launcher and the emulators. For the command below you need `esptool`, and everything in the `carts` partition is replaced, so list every cart it has to hold.

```sh
python3 firmware/t9/carts.py --partition-table firmware/t9/build/esp32s3-ls027b7dh01/partition_table/partition-table.bin \
    --port /dev/ttyACM0 launcher=engine/build/web-carts/launcher.t9 game=mygame.t9
```

`launcher` is the game menu shown when the board starts. Add more games as further `name=file` arguments.

ROMs and tapes are added the same way, together with the emulator that opens them (`gameboy=engine/build/web-carts/gameboy.t9` for `.gb`). Each one is stored as data for the emulator that opens it. To write an image file without flashing the board, pass `--image-only FILE`.

### microSD cards

If there is a microSD slot in the board file, you can also load games from a card. Format the card as FAT32. Cards of 64 GB and larger usually come as exFAT, so reformat them first. Copy the game files to the top folder of the card: files in subfolders are not listed.

## Files over Wi-Fi

On a board with PSRAM and at least 8 MB of flash, open the shelf "Add a game" at the end of the game list and choose "Receive over Wi-Fi".

The board starts its own Wi-Fi network, and you'll see the name and password on screen along with a QR code to connect your phone or computer. On the upload page that opens after you connect, you can send games, ROMs and tapes, see what is on the board and delete files.

A game that contains machine code must be confirmed on the board: press A to install it, B to decline.

The radio takes more current than a game. If you are back in the game list instead of on the receive screen, try another USB cable, port or power supply.

When you're done, leave the receive screen. The Wi-Fi network is then shut down and you are back in the game menu, as after a reset.

## Saves and turning off

Writing a save to flash takes about a second. If power is lost during the write, the previous save is kept.

To continue where you stopped the next time you switch the board on, choose "Turn off" in the menu. On boards that support sleep, holding MENU for 1.5 seconds does the same.

If you cut power with a slide switch, your saves are kept and you start the game again from the last one.

How saving works, and other firmware details, are in [`device-internals.md`](device-internals.md).

## What has been tested

- **ESP32-S3.** The firmware, the game list, the games, the emulators, saves, sleep, I2S sound output and file transfer over Wi-Fi run on real boards with 16 MB of flash and 8 MB of PSRAM. In the test runs, buttons are pressed and screenshots are taken over USB.
- **ESP32 and ESP32-C3.** The builds for these chips are tested in the QEMU emulator and on an ESP32-S3 set to their memory limits, clock and number of cores.
- **Displays, buttons, amplifier, ES8311 codec, microphone and battery reading.** The drivers are written from the datasheets and the makers' examples. When you build a board, try them first with the small [bring-up image](boards.md#adding-a-board), and tell us in an [issue](https://github.com/ablazered/tiny9/issues) how it went. ST7567 is the one display that still needs a driver.

If the display stays blank after flashing, open the serial log: errors at startup are printed there.
