# Kettle Wars

Two kettles spit boiling water at each other. The water does not hurt a kettle: you win when your rival drowns or topples over. Every drop stays in the picture, where it digs into the earth, turns it to mud, runs downhill and fills the valley.

## How to play

- Hold A to boil the water and release it to spit. The longer you hold, the farther the jet goes. If you hold too long, the kettle boils over and pours the water on its own hill.
- On dry earth a jet only rocks a kettle and fills it up. Dig out the slope first. When the kettle stares with wide eyes, it can be pushed.
- An empty kettle is light. The best moment for a push is right after your rival has spat.

There are six places: hills, a dam, islands, a bridge, peaks and a swamp. The first kettle to win three cups wins the match, and the next of five rivals comes. Your place in the row of rivals is saved.

## Controls

| Action | One player | Two players: black kettle | Two players: white kettle |
|---|---|---|---|
| boil | A | left or right | A or Y |
| aim | up, down | up, down | X, B |

On the title press A for one player or B for two. After a round press A to go on or B for the title.

## Screens

The game needs a screen of 384x168 or more.

## Build

Run `sh pack.sh` to build the C source in `src/` and pack `engine/build/carts/kettle-wars.t9`. Run the tests with `sh test.sh`. For a board, there has to be machine code in the cart, and it is added by `./t9 build` (`engine/aot/README.md`).

## Rights

Kettle Wars is an original game. Code, art and sound were made for this repository and are under the MIT license of the repository (`../../../LICENSE`), the same as the engine. The letters of the title are drawn with the font Bungee (SIL Open Font License 1.1).
