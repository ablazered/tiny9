# FreeCell

FreeCell patience with the numbered deals of Microsoft FreeCell: deals 1 to 32000 are the same. Bring all 52 cards to the four homes, each suit from the ace up to the king. Build the columns down in alternating colors. Each of the four free cells holds one card. Hollow suits are the red ones.

The King between the cells and the homes looks at the side where you play, and the number under him is the number of the deal. When no move is left or the deal cannot be won any more, he says so.

## Controls

| Button | Action |
|---|---|
| D-pad | move the cursor. With a card in the hand: go through the places where it fits. Up and down over an empty column: how many cards to take |
| A | lift a card or a run, A again puts it down at the place it hangs over |
| B | put it back |
| X | a hint: a move of a solution, found while you think. When the deal cannot be won from here, it shows how many times to press Y |
| Y | undo, back to the first move |
| START | menu: continue, new deal, the same deal again, a deal by its number |

You can move a run of cards at once when there are enough free places for it: free cells plus one, times two for each empty column. Safe cards go home by themselves.

The game in progress is saved with all its moves, so undo works after a restart too.

## Screens

The game needs a screen of 240x168 or more. On a low screen there is no King, only the number.

## Build

The game is in `src/`. `sh build.sh` joins the files into `main.lua`, and with `sh pack.sh` you also get the packed cart. Run the tests with `sh test.sh`.

## Rights

FreeCell is a traditional kind of patience. The code, the solver included, and the pictures are written for Tiny9 and are under the MIT license of the repository, except these parts:

- The order of the cards of a deal follows the code that Jim Horne, the author of Microsoft FreeCell, gave out for everyone to use ([licenses/mshuffle.txt](licenses/mshuffle.txt)), with the random numbers as in Freecell Solver by Shlomi Fish ([MIT license](licenses/fc-solve-COPYING.txt)).
- The ranks 12 to 18 pixels high are drawn from the font Roboto Condensed ([SIL Open Font License 1.1](licenses/OFL-RobotoCondensed.txt)), which is in `art/`.
