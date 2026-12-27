# Gnomon

An old stone court with round plates in the floor. Turn the sun and stack a few blocks until every plate is in the shade and every plate with a sun is in the light. There are 21 short levels, and each can be solved with exactly the blocks you get.

## How to play

- A shadow falls toward you, and the number of rows it covers depends on the height of the stone, while how far it goes to the side depends on the sun.
- A plate with a dial must be in the shade. It has a tick when all of it is, and a half black center when only a part is.
- A plate with a sun must stay in the light. It is crossed out while a shadow touches it.
- The stripes under the frame are the shadow that the next block would have. A thin tick or a thin cross on a plate is what that block would do to it.
- Blocks can stand on each other and on the stones of the court, up to four units high. A higher stack has a longer shadow.
- Light passes under a beam that stands on two posts.
- Nothing can be built on gravel or on a plate.

When you are stuck, press SELECT. The first hint is the place of the sun, the second is the place of one block and the third is the whole solution.

The levels are the hours of the sundial on the title screen. A solved hour has a dot, or a ring if you used a hint. Three levels past the furthest solved one are open, so you can leave a level for later. Solved levels are saved.

## Controls

| Button | Action |
|---|---|
| Y, X | turn the sun left or right |
| d-pad | choose a cell of the court. On the title screen, left and right choose a level |
| A | place a block. On the title screen, start the level |
| B | take back the block under the frame, or the last one placed |
| SELECT | show a hint, then the next one |
| MENU | the system menu, with three rows of the game: Show a hint (the same as SELECT), Clear the blocks (start the level again), Choose a level (back to the sundial) |

## Build

The source is in `src/`. To build and pack the cart, run `sh pack.sh`.

## Rights

Gnomon is an original game. Code, music and art were made for this repository and are under the MIT license of the repository (`../../../LICENSE`), the same as the engine.
