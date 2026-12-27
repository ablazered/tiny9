# Rogue Legacy

A short black and white version of Rogue Legacy (Cellar Door Games, 2013): the first five castle rooms, the knight, three castle enemies, death, the choice of heirs and one manor upgrade. When the knight dies, the gold he carried goes to the manor, and one of three heirs takes his place, each with traits such as gigantism or dwarfism.

## Controls

| Button | Action |
|---|---|
| LEFT / RIGHT | move |
| B | jump (hold for a higher jump) |
| Y | attack |
| DOWN + Y in the air | down strike, which bounces off enemies |
| A | cast the spell (the axe, costs mana) |

On the title, the death screen, the heir choice and the manor screens, UP / DOWN choose and A confirms. In the manor, A buys Health Up and B goes back to the castle.

## Build

With `sh pack.sh` you join the files in `src/` with the rooms in `data/rooms.lua` and pack the cart. You need the `tiny9` tool in `cli/dist/`.

## Rights

This software is copyright of Cellar Door Games and based on the Rogue Legacy 1 source code.

The code of this demake is a port of parts of the Rogue Legacy 1 source code (https://github.com/flibitijibibo/RogueLegacy1), and the rooms are converted from the map of RogueCastleEditor (https://github.com/flibitijibibo/RogueCastleEditor). Both are under the Rogue Legacy Source Code License v1.0 of Cellar Door Games, copied in full in `LICENSE-ROGUE-LEGACY.md`. Under the license, altered versions are allowed for non-commercial use only, and the acknowledgment above must be in the product. It is on the title screen of the game. None of the original game's art, graphics or music is used. The sprites, the music and the heir names are made for this demake.
