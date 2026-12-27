# Doom

A port of Doom (id Software, 1993) with the free game data of Freedoom: Phase 1. The set has one level, E1M1: shoot the zombiemen, open doors, find the switch at the exit. After it you are back at the title. The title, the menus, the status bar and saves work as in the original.

Needs an ESP32-S3 board with 16 MB of flash (or 8 MB and a memory card) and the data cart Freedoom: Phase 1 (`freedoom1.t9`).

## Controls

| Button | Action |
|---|---|
| UP / DOWN | move forward / back |
| LEFT / RIGHT | turn |
| X held + LEFT / RIGHT | strafe |
| A | fire |
| B held | run |
| Y | use: open a door, press a switch |
| SELECT | next weapon |
| Y held + SELECT | pause |
| Y held + START | automap, Y held + UP / DOWN zooms it |
| X held + SELECT | gamma (five levels, as F11 of the original) |
| START | menu |

Menus: UP / DOWN move the skull, A or START choose, B goes back and closes the main menu. In yes or no questions A is Y and B is N.

## What is different

- Only E1M1 is included. The other episodes answer with the message of the shareware version.
- There are no cheats and no number keys for the weapons. SELECT goes through the weapons.
- The brightness starts at level 4 of 5, because the original level is too dark in black and white.
- The sound is mono.
- The volume of the music is in Doom's own Sound menu. It is not changed by the Music volume of the console.

## Build

When you run `sh pack.sh`, the source of doomgeneric and the Freedoom data are downloaded at pinned versions, `patches/` are applied, the program is built and two carts are packed, `doom.t9` and `freedoom1.t9`. The versions and what each patch changes are in `core.json`, and the code for Tiny9 is in `port/`. With `sh test.sh` you can compare the picture and the state of the game with the same Doom built for a PC.

## Rights

The game is built from doomgeneric (https://github.com/ozkl/doomgeneric), a branch of Chocolate Doom and id Software's Doom source release, under the GNU General Public License version 2 or later (`LICENSE`). The port's own files in this folder are under the same license. The complete source of the program, with the patches applied, is `doom-source.tar.gz` in [`licenses-and-sources.zip`](https://github.com/ablazered/tiny9/releases/latest/download/licenses-and-sources.zip) of every Tiny9 release. The game data is Freedoom: Phase 1 (https://freedoom.github.io), © 2001-2024 the contributors to the Freedoom project, under the BSD license in `COPYING.freedoom`.
