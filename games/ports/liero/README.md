# Liero

A recreation of Liero (Joosa Riekkinen, DOS, 1998): a duel with a computer worm in a level of dirt and stone. Dig, jump, swing on a rope and fire any of 40 weapons. There are four modes: Kill'em all, Game of Tag, Hold a Zone and Scales of Justice.

## Controls

| Button | Action |
|---|---|
| LEFT / RIGHT | walk, turn |
| UP / DOWN | tilt the aim |
| A | fire, and "Press fire to go..." after death |
| B | jump, release the rope |
| SELECT | dig, once per press. The worm stands still while you hold SELECT |
| START, short press | next weapon |
| START held, with LEFT / RIGHT | previous / next weapon |
| START held, with B | throw the rope |
| START held, with UP / DOWN | shorter / longer |
| START + SELECT for 1 s | the system menu (also MENU, and Esc in the browser) |

In the menu, UP / DOWN and LEFT / RIGHT change a value or a weapon, and A or START press "PLAY", "Randomize" and "DONE!". On the web page SELECT and START are Shift and Enter.

## What is different

- One player against the computer, in one view. The original has a split screen for two.
- The picture is black and white, and blood leaves no marks on the ground.
- The sounds are made by the synthesizer of the engine.
- There are no worm names, saved levels, replays, statistics or "level of the day".

## Build

With `sh pack.sh` you join the files in `parts/` and pack the cart. The weapons, the sprites and the texts come from `data/tc`: after a change there, run `gen_data.py` and `gen_gfx.py`. Run the tests with `sh test.sh`.

## Rights

The rules are a Lua port of OpenLiero (BSD-2-Clause, LICENSE-OPENLIERO.txt). The game data in `data/tc` is the `TC/openliero` of the same project (https://github.com/gliptic/liero, commit `a2ed03c`), under the WTFPL.
