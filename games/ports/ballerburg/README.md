# Ballerburg

A port of Ballerburg (Eckhard Kruse, Atari ST, 1987, the version of 1989), a cult classic in Germany. Two castles stand on both sides of a mountain. Take turns, set the angle and the powder of a gun, watch the wind, and hit the enemy King. Play against one of the seven computer players of the original or against a second person with the same buttons.

## How to play

- The match ends when a King is hit, gives up or has no people left. After 50 rounds the richer side wins.
- A hit on the powder room destroys all the powder, a hit on the gold room costs gold.
- Buy stones, mines, guns, a weather vane, powder and balls at the market. You get gold from mines every round, and from high taxes too, but those drive people away.
- Each gun keeps its last angle and powder, and the track of the last shot stays in the picture.

The match is saved at the start of every turn and after the market.

## Controls

| Button | Before the match | Your turn | Market |
|---|---|---|---|
| UP / DOWN | choose the castle | angle | choose a row |
| LEFT / RIGHT | choose the side | powder | taxes |
| A | start | fire | buy |
| B | | ask the King | back |
| X | a person or a computer player | market | back |
| Y | | next gun | |

How well the computer aims is the difficulty in the system menu: easy, normal, hard or expert.

## Screens

The game needs a screen of 240x168 or more. On a screen narrower than 384 the view follows the ball.

## What is different

- You set the angle, the powder and the gun with the d-pad. The original has a window with buttons for the mouse.
- The castles are a little taller, so that you can make out the rooms on a small screen. Some guns need a slightly higher angle to clear their own castle.

## Build

With `sh pack.sh` you join the files in `src/` and pack the cart. Run the tests with `sh test.sh`.

## Rights

The original is by [Eckhard Kruse](https://www.eckhardkruse.net), who released it as public domain and offers its source code on [its page](https://www.eckhardkruse.net/atari_st/baller.html). This port is shared with his permission. His exact words, those of the program's information window included, are in [LICENSE](LICENSE). The castles, the rules, the prices, the computer players, the words of the King and the victory music come from his source code and data. The code, the pictures and the sound effects of this port are new and are under the MIT license of the repository.
