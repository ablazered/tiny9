# Lidslide

A hooded crow rides the lid of a mayonnaise jar down endless snowy hills until sunset. Hold A to dive into the snow, release it to fly: the crow gets faster if you land on a downslope and slower if you land on an upslope. Three good landings in a row give a tailwind. You get more daylight at each village on the way, and the ride ends when the sun sets behind the mountains.

## How to play

- Hold A (or B) on a downslope to dive and gain speed, release it before the crest to fly off it.
- In the air the crow glides with its wings spread. Hold again to fall faster onto the next downslope.
- Land on a downslope, along it: the crow gets faster and the streak grows. Every third good landing starts a tailwind.
- Wires with flags hang between some crests: come down onto one and the crow slides along it.
- Over a river or the big jumps, keep the wings spread: a fall puts the crow on the far bank, slower.
- The land changes with the distance: meadow, fir wood, roofs, frozen river, high pass and night ridge.

You go up a level by reaching its three goals, which are on the title screen and under Goals in the system menu. After three rides at a level, two goals are enough. Some levels give you another lid that rides differently, others something for the crow to wear, which changes only the look.

## Controls

| Button | Action |
|---|---|
| A, B | hold to dive, release to fly. A starts a ride and goes on after the end of the day |
| MENU | Goals: the goals of the level. End ride (in a ride): end the ride now. Reset progress (on the title): erase all progress and records, after a question |
| left, right | choose the lid on the title screen |
| up, down | choose what the crow wears on the title screen |

## Build

The source is in `src/`. To build and pack the cart, run `sh pack.sh`.

## Rights

Lidslide is an original game. The generator of the hills (`src/terrain.lua`) is based on the code of the Tiny Wings remake by Sergey Tikhonov (https://github.com/haqu/tiny-wings, `Terrain.mm`), which is under the MIT license in [LICENSE-TINY-WINGS.txt](LICENSE-TINY-WINGS.txt).

The rest of the code, the music and the art were made for this repository and are under its MIT license (`../../../LICENSE`). The crow of the title picture (`src/cover.lua`) was generated with an image model (Stable Image Ultra). The outlines of the mountains (`src/ranges.lua`) are traced from three CC0 photos on Wikimedia Commons, listed with their authors at the top of that file.
