# Vlak

A port of Vlak ("The Train", Miroslav Němeček, MS-DOS, 1993), a Czech puzzle game. Drive the engine over the field and collect all the things. Each one becomes a car, so the train gets longer. The gate opens when you collect the last thing, and the run ends if you hit a wall or your own cars.

All 50 levels of version 2.20 are here, and every level is open from the start.

## Controls

| Button | Action |
|---|---|
| D-pad | start the train and steer it |
| A | whistle, after a crash: the level again |
| B | after a crash: 5 cells back, as often as you like |
| X | before the start: watch the author's solution |
| Y | the level again |
| START | the list of levels: a black number is a solved level |

A level still counts as solved when you took cells back in it. It does not count when you only watched the solution.

## Screens

The game needs a screen of 240x168 or more.

## What is different

- The pictures are drawn again for one bit. Each of the 19 things becomes a car of its own.
- The train moves smoothly between the cells. In the original it jumps from cell to cell.
- After a crash you can take cells back. The original starts the level again.
- There are no passwords and no score. You see the number of things left instead.

## Build

Pack the cart with `sh pack.sh` and run the tests with `sh test.sh`.

## Rights

The original is by Miroslav Němeček (https://www.breatharian.eu/sw/vlak/index.html). He writes there that the game is fully freeware and open source and that its graphics, sounds and source code may be used freely for any purpose, commercial use included. His words and the addresses of the sources are in [LICENSE](LICENSE). The levels, the solutions and the rules come from his source files, which are in `orig/`. The pictures and sounds of this port are new and are under the MIT license of the repository.
