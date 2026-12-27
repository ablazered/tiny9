# Micropolis

A port of Micropolis, the free version of the city building game of 1989 by Will Wright. Build homes, shops and industry, connect them with roads and power lines, set the taxes and watch the city grow. There are 24 pieces of land to start on and eight scenarios with a goal.

In the line at the top of the screen you see what the city needs next, with the tool for it.

*Micropolis is a registered trademark of [Micropolis Corporation (Micropolis GmbH)](https://www.micropolis.com) and is licensed here as a courtesy of the owner.*

## Controls

| Button | Action |
|---|---|
| D-pad | move the cursor |
| A | build. Hold it and move to draw a road, a line or a row of buildings |
| B | the build menu |
| X | bulldozer, and back to the last tool |
| Y | the map, X changes its layer |
| START | city menu: speed, budget, report, disasters, save |

In a black circle on a building you see what it lacks: a bolt means no power, a road means no road. With R, C and I at the bottom you can tell whether people want homes, shops and industry.

The city is saved from the city menu and every January. There is one saved city.

## Screens

You can play in the browser and on ESP32-S3 boards. The screen has to be 240x168 or larger. For a board, there has to be machine code in the cart (`engine/aot/README.md`).

## What is different

- The menus and the drawing are new. The rules and the black and white tiles are those of the original.
- There are 16 tools, as in the game of 1989.
- The system menu has two levels of difficulty: easy starts with $20,000 and hard with $5,000.

## Build

Run `sh pack.sh` to build the C++ source and pack the cart. The simulation is in `sim/`, the menus and the drawing are in `src/`. With `sh test.sh` you can compare the simulation with recorded results of the original.

## Rights

Micropolis is under the GNU General Public License, version 3 or later, with the additional terms of Electronic Arts at the top of every file of `sim/`. The text and the sources are in [LICENSE](LICENSE). This covers all files of this folder except the font `art/Bungee-Regular.ttf` (SIL Open Font License 1.1, `art/OFL-Bungee.txt`). The game is a cart of its own that the engine loads like any other cart, and the rest of the repository stays under its own licenses.

The complete source of the cart is this folder: `sh pack.sh` builds it. The simulation in `sim/` is a changed copy of the C++ core of [MicropolisCore](https://github.com/SimHacker/micropolis), and `tools/port.py` lists every change.

The name Micropolis is used under the [Micropolis Public Name License](MicropolisPublicNameLicense.md). This port is not connected with Micropolis GmbH or Electronic Arts, and neither of them endorses it.
