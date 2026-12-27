# Mega Man 2

A black and white demake of Mega Man 2 (Capcom, NES, 1988). Defeat the eight Robot Masters, take their weapons and fight through the Wily stages. The stages, enemies, weapons and music are ported from the original.

## Controls

| Button | Action |
|---|---|
| Left / Right | move |
| Up / Down | climb a ladder, or choose in the weapon menu |
| A | jump |
| B | fire the selected weapon |
| START | open and close the weapon menu |

You can choose the difficulty, Normal or Difficult, in the system menu.

## Screens

On a screen lower than 240 rows the view follows Mega Man up and down.

## Build

With `sh pack.sh` you join the Lua files in `src/` and `parts/` and pack the cart with the graphics and the music from `blobs/`.

## Rights

This is an unofficial, non-commercial fan demake based on Capcom's Mega Man 2. It is free, has no advertising and no monetization, and is not affiliated with, endorsed by or sponsored by Capcom. Mega Man, Mega Man 2 and the characters, music, graphics and stages of the original belong to Capcom. The name on the title screen is in letters drawn for this demake. Commercial use is not allowed, and Capcom may require at any time that the use of its property is discontinued.

The stage maps, sprites, screens, enemy and boss tables and sound data are converted from the original game's data through the annotated disassembly by plasticsmoke (https://github.com/plasticsmoke/megaman2-disassembly-ca65, MIT license), and the game logic is a Lua port of that disassembly.

The source code of this folder is under the repository's MIT license (`../../../LICENSE`). That license does not cover Capcom's material.
