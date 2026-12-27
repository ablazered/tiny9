# Sega Master System, Game Gear and SG-1000

An emulator of three machines written as an ordinary Tiny9 program. The code is our own (MIT), written from the hardware documentation listed under Sources.

The emulator is a WASM cart. ROMs are data carts for the `sega` target, or `.sms`, `.gg` and `.sg` files opened directly. See [docs/platforms.md](../../docs/platforms.md) and [docs/play.md](../../docs/play.md) for emulators in general, licenses and file handling. The commands on this page run in the root of the repository.

## Your own ROMs

Pack a ROM with `tiny9 pack MYGAME.sms --for sega`, or run the packing script directly:

```
python3 emulators/sega/tools/pack_rom.py MYGAME.sms [OTHER.gg ...] [--out DIR] [--threshold] [--pal] [--ranged]
```

A ROM is at most 1 MiB. The machine is selected by the file extension, and games run at 60 updates a second (NTSC), or at 50 with `--pal`.

## Buttons

A is button 2 of the pad and B is button 1. START is the PAUSE button of the Master System and the SG-1000, and START on the Game Gear.

## Screen

The picture is drawn at the largest of 2, 1.5 and 1 times its size that fits the display.

| Display | Master System, SG-1000 (256x192) | Game Gear (160x144) |
|---|---|---|
| 400x240 | 256x192 | 240x216 |
| 400x300 | 384x288 | 320x288 |
| 384x168 | 256x168, 24 of the lines are the mean of two | 160x144 |

The smallest display is 256x156.

Tones are 5/8 of the luminance and 3/8 of the strongest of red, green and blue, because red and blue figures on black are lost with luminance alone. A sprite on a background of the same tone gets a one-pixel outline.

On a board that can't keep up, every second frame is skipped, and the sound is lower but has no gaps.

## Battery saves

Battery RAM (32 KB) is saved at most once a second. On a board with less than 33 KB of save area, nothing is saved.

## Cart body

`tools/sega_body.py` writes the body and documents its layout. A file opened directly has no header, and `cart_file(kind)` gets the position of its extension in `sms gg sg`.

## Games

`games.json` lists the games with the URL and SHA-256 of each file and license text. All are MIT.

| Game | Machine | Author |
|---|---|---|
| Planet Sheep | SG-1000 | Daniel Ölschlegel |
| GLUF: Tesla Frog | Game Gear | Toxa |
| Sushi Nights | Game Gear | Zalo, port by Toxa |
| Wickfall | Master System | Haroldo de Oliveira Pinheiro |
| Puck Orbit | Master System | Haroldo de Oliveira Pinheiro |
| Knuckle Meridian | Master System | Haroldo de Oliveira Pinheiro |
| Raposa do Sol | Master System | tibonev |

Knuckle Meridian and Raposa do Sol have `"page": false`: their carts are built but left off the page and out of the full device images.

## Tests

```
PY=<python with ziglang> sh emulators/sega/test.sh [zexall]
```

With `zexall` the test also runs Maxim's port of ZEXALL, which takes about 6 minutes. With `emulators/sega/tools/web_check.py OUTDIR` you can play the games in headless Chromium and get the frame rate (requires playwright). `emulators/sega/build_native.sh` builds `view`, which shows the 1-bit screen of any board.

## Limits

- Emulated chips: 315-5246 (Master System II), 315-5378 (Game Gear), and the TMS9918 modes. Game Gear stereo is mixed to mono.
- Cartridges: the Sega mapper with 32 KB of battery RAM, the Codemasters mapper, and 8 KB of RAM at 0x8000 on the SG-1000.
- No FM sound, light gun, paddle, second pad, 3-D glasses, SC-3000 keyboard, Korean mappers or EEPROM cartridges.
- Changes in the middle of a line are seen from the next line on.
- The mask bits of registers 2, 5 and 6 of the first Master System chip (315-5124) are ignored.
- Access to video memory faster than the chip allows always works.

## Sources

- Charles MacDonald: "Sega Master System VDP documentation" and "Sega Master System technical information" (http://cgfm2.emuviews.com/)
- Maxim: "SN76489 notes" (smspower.org)
- Texas Instruments: TMS9918A data manual. Sean Young: "Undocumented TMS9918A/TMS9928A/TMS9929A behaviour"
- FluBBa: the notes of SMS VDP Test 1.31
- MAME, `sega315_5124.cpp` (BSD-3-Clause, Wilbert Pol and Enik Land): the order of events in a line.
