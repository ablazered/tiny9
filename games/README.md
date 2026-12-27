# Games

- `classics/`: traditional games: Air Hockey, Crazy Eights, FreeCell, Klondike, Minesweeper and Reversi.
- `demakes/`: black and white versions of commercial games. You can find whose material a game uses in its README.
- `originals/`: original games.
- `ports/`: recreations of old games, made from the original source or by reverse engineering: Ballerburg, Doom, Liero, Micropolis, Offline Dino, Rogue, Vlak and Wheel of Fortune (in Russian).

To build a game, run `sh pack.sh` in its folder. You'll find the cart in `engine/build/carts/<id>.t9`. To play it, rebuild the page with `./t9 build` and open it with `?cart=<id>`.
