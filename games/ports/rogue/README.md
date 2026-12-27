# Rogue

A recreation of Rogue 5.4.4 (Toy, Wichman, Arnold, 1980-2002), the dungeon crawl drawn on an 80x24 grid of characters. Explore the levels, fight monsters, collect items, and bring the Amulet back up.

You need an ESP32-S3 board.

## Controls

| Button | Action |
|---|---|
| D-pad | a step in 8 directions (two arrows together for a diagonal), repeated while held |
| A | take the stairs (down, or up with the Amulet), pick up an item, otherwise search |
| B | the menu with all commands: A selects, B closes |
| X | inventory |
| Y + arrow | run |
| SELECT + arrow | run to the next thing. SELECT alone: repeat the last message |
| START | the repeat count: up/down 1, left/right 10, A confirms, then choose the command |

In prompts, A is yes and B is no or cancel. To choose an item from a list, move with up/down and select with A. Text is typed on the on-screen keyboard of the console.

When you choose "Save game" in the menu, the game is saved and the program ends. At the next start you get the question "restore the saved game?" (A is yes, B is a new game).

## Screens

On a screen of 400x240 or more a character takes 5x10 pixels, and on 384x168 it takes 4x7 with a smaller font, so the whole map still fits.

## What is different

- You choose commands and items from menus instead of typing letters.
- There is one saved game, and the score table is saved with it.
- The debugging commands of the original (wizard mode), the shell command and the options from the command line are left out.
- There is no bell.

## Build

With `sh pack.sh` you join the files in `parts/` and pack the cart. With `sh test.sh` you can compare the game with results recorded from the original.

## Rights

License of the original: BSD, three clauses (`LICENSE-ROGUE.txt`, the text is from `LICENSE.TXT` of the repository github.com/Davidslv/rogue). The source of the original is not in the repository.
