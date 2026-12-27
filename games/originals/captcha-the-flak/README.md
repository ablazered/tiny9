# Captcha the Flak

Prove that you are not a bomber. Each wave is a picture test with a time limit: tick every square that fits the rule and press VERIFY. After three mistakes the game ends and you get the verdict, for example "74% human and 26% bomber". A game takes one to three minutes, and the best score is saved.

## How to play

- **Select all the flak, the planes, or everything without flak.** The squares change while you look, and the moment of each change is marked on the time bar with a small burst or plane, which blinks for a second before it. The square at your cursor does not change, and nothing changes in the last two seconds.
- **Squares with any flak.** One big picture lies over 16 squares. A square with 30% of a burst or more must be ticked. A smaller edge is never a mistake: tick it for bonus points, more for a smaller edge, and get all of them for a double bonus.
- **Repeat the barrage.** Bursts go off one by one. Press their squares in the same order. Each square has its own note, and B plays the bursts again while the time goes on.
- **The crooked word.** Press the letters of the word in the header in order. Press B to get another word.
- **Click until no flak is left.** You get a new picture in each square you press.
- **Pick the flak or just skip.** Sometimes there is no flak, only flowers. Press B with nothing ticked.

When the time runs out, your ticks are sent as they are. Clean waves in a row multiply the points up to five times.

## Controls

| Button | Action |
|---|---|
| d-pad | move between the squares, and right from the last column to the button on the screen |
| A | tick a square or take the tick back, press the button on the screen |
| B | VERIFY, SKIP, REPLAY or RELOAD, as the button on the screen shows |

## Screens

The whole game needs a 384x168 screen. A smaller version for the 128x64 boards has the flak, planes, without flak and skip rules, and no sound.

## Build

Run `sh pack.sh` to pack both versions: `engine/build/carts/captcha-the-flak.t9` for the page and the large screens, and `engine/build/carts-128x64/captcha-the-flak.t9` for a 128x64 board. Run the tests with `python3 test.py`.

## Rights

Captcha the Flak is an original game. Code, music and art were made for this repository and are under the MIT license of the repository (`../../../LICENSE`), the same as the engine. The letters of the title are drawn with the font Black Ops One (SIL Open Font License 1.1).
