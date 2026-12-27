# Classics

Air Hockey, Crazy Eights and Reversi against the computer, Minesweeper, Klondike and FreeCell for one player. FreeCell has [a page of its own](freecell/README.md). Air Hockey, Reversi, Minesweeper and Klondike run on every board. Crazy Eights (a 384x168 screen and 160 KB of memory) and FreeCell (a 240x168 screen) need an ESP32-S3 board.

## Air Hockey (`air-hockey/`)

Hit the puck into the computer's goal and block its shots with your paddle: the first to 7 goals wins, and the puck speeds up with each hit.

| Button | Action |
|---|---|
| D-pad | move the paddle |
| A | start a game, back to the title |

The music is in the data cart `air-hockey-music.t9`. On the 128x64 boards the game has no music.

## Crazy Eights (`crazy-eights/`)

Crazy Eights against the computer, with a deck of 52 cards. Play a card that matches the suit or the rank of the top card. An 8 is wild: whoever plays it picks the suit, and the chosen suit is shown in a box on the table. With no card to play, B draws a card, and a drawn card that fits can be played or passed. The first to 100 points wins.

| Button | Action |
|---|---|
| LEFT / RIGHT | pick a card |
| A | play it, choose the suit |
| B | draw, pass |

## Reversi (`reversi/`)

Reversi (Othello) on an 8x8 board against the computer. Place a disc so that it closes a line of the computer's discs, and they flip to your color. The player with the most discs when the board is full wins.

| Button | Action |
|---|---|
| D-pad | move the cursor |
| A | place a disc |
| B | pass |

The music is in the data cart `reversi-music.t9`, and there is none on the 128x64 boards.

## Minesweeper (`minesweeper/`)

Minesweeper on a 16x10 field with three levels: Easy (16 mines), Medium (28) and Hard (40). The first move is always safe, and the field opens in a wave from the first cell.

| Button | Action |
|---|---|
| D-pad | move the cursor, on the result screen: look at the field |
| A | open a cell, on a number with all its flags placed: open its neighbors |
| B | set a flag |

## Klondike (`klondike/`)

Klondike patience with a deck of 52 cards. Build the columns down in alternating colors, move a face-up run as a whole, and fill an empty column only with a king. The foundations take each suit from the ace up to the king. The stock is dealt one or three cards at a time, as you choose in the menu, with no limit on passes. Hollow suits are the red ones. The score follows the standard scoring of Windows Solitaire with time: 2 points less every 10 seconds, and a bonus of 700,000 divided by the seconds at the end of a game of 30 seconds or longer. An undo also takes back the points of the move. The game in progress and the best score are saved.

| Button | Action |
|---|---|
| D-pad | move the cursor. Up and down in a column: choose how many cards to take |
| A | take cards (they move with the cursor), put them down. On the stock: deal. Twice quickly: the top card of the pile to a foundation (when it fits none, the foundation of its suit blinks, or an empty one) |
| B | put the taken cards back |
| X | a card to a foundation: the one at the cursor, else any that fits |
| Y | undo |
| START | menu: continue, new deal drawing 1 or 3 |

## Build

Run `sh pack.sh` in the folder of a game. The source is minified to fit the 4 KB limit of the 128x64 boards, so look for errors with `tiny9 check main.lua`. Run the tests with `python3 test.py` (FreeCell: `sh test.sh`).

## Rights

All six are traditional games. The code, the pictures and the music are written for Tiny9 and are under the license of this repository. FreeCell has two parts by others, named in [its README](freecell/README.md#rights).
