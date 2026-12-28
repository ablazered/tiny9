# Writing a game

A Tiny9 game can be a single Lua file. Define `_update` and `_draw`, and the engine calls them 30 times a second.

This is a complete game:

<p align="center"><img src="img/catch.png" width="404" alt="The smallest Lua game: a dot falls toward a paddle"></p>

```lua
-- name: Smallest Lua game
-- id: smallest-lua-game
-- how: Catch the falling dots
-- controls: left/right=move
x, score, d = 200, 0, {x = 100, y = 0}
function _update()
  x = mid(12, x + (btn(1) and 4 or 0) - (btn(0) and 4 or 0), SCREEN_W - 12)
  d.y += 3
  if d.y > SCREEN_H - 16 then
    if abs(d.x - x) < 16 then score += 1 sfx("coin") end
    d = {x = rnd(SCREEN_W), y = 0}
  end
end
function _draw()
  cls(0) circfill(d.x, d.y, 6, 7) rectfill(x - 12, SCREEN_H - 16, x + 12, SCREEN_H - 8, 7)
  print("score " .. score, 4, 4, 7)
end
```

Paste that code into the box "Paste Lua code or a game link" on the Tiny9 page and press "Run". The same game is in [`examples/smallest-lua-game.lua`](../examples/smallest-lua-game.lua).

Keep the comments at the top in your own version. They set the name in the game list and the text under "How to play".

Color 0 is paper and 7 is ink. Function names are the same as in PICO-8, and `+=` is supported.

## Run and check your game

Install the `tiny9` command-line tool with `pip install tiny9`, and save the code above as `smallest-lua-game.lua`. Without Python, download the tool from the [releases page](https://github.com/ablazered/tiny9/releases) and put it on your `PATH` as `tiny9`. `./t9 build` makes it too, as `cli/dist/tiny9-<os>-<arch>`.

```sh
tiny9 check smallest-lua-game.lua    # play 1600 frames with random input, save PNG screenshots, print a verdict
tiny9 run smallest-lua-game.lua --frames 300 --keys "0-23 left; 75-86 right" --shots 190    # hold left in frames 0-23 and right in 75-86, save a screenshot at frame 190
tiny9 pack smallest-lua-game.lua     # write smallest-lua-game.t9 (the cartridge file), a share link and the cartridge as text
```

Run `check` after every change to find Lua errors, buttons that do nothing and frames too slow for an ESP32-S3, then open the screenshots and look at what the player sees.

If the game is meant for several boards, run `tiny9 check smallest-lua-game.lua --sizes` to try several screen sizes and find drawing that goes off the screen. This finds off-screen drawing in Lua games only. For a C game, look at the screenshots of each size.

To try a particular sequence of presses, run `tiny9 -c "load smallest-lua-game.lua; press right 30; screen; report"`. With `screen` you get the display as ASCII art. The same commands work in the text console under the screen when you open the Tiny9 page with `?debug=1`.

## A full game to copy

Copy [`examples/lua-example/main.lua`](../examples/lua-example/main.lua) as a starting point. It's a complete game in 247 lines, with a title screen and a saved best score.

To see one engine feature at a time, run [`examples/api-tour/`](../examples/api-tour/), which has one screen per feature. It is also in the Examples section of the Tiny9 page.

There are larger finished games to read too:

- `games/classics/air-hockey/main.lua` is a complete game in one file of about 400 lines.
- `games/ports/rogue/` is a port of the original Rogue 5.4.4, done one function at a time. Comments name the C functions the ported code comes from.

## Pictures, music and data

To turn a picture into a 1-bit sprite sheet, run `tiny9 image hero.png -o hero.sheet`. You can do the same in the browser with the [image converter](https://ablazered.github.io/tiny9/#picture). The picture is saved in that browser, so run the game on the same page.

For music, write MML (Music Macro Language) or a tracker grid (tracker patterns in plain text), or use a MOD, XM or S3M module. The syntax is in [`api.md`](api.md).

You can put data files in the cartridge with `--blob-dir`. See [`api.md`](api.md) for reading them and [`cart.md`](cart.md) for the file layout.

## Games in C

A C game is compiled to WebAssembly, and the commented [`examples/c-example/main.c`](../examples/c-example/main.c) is the place to start. In it you'll find the exports `init`, `update` and `draw`, which are called by the engine.

The engine functions are declared in [`engine/include/tc_api.h`](../engine/include/tc_api.h), and there is no libc.

```sh
pip install tiny9 ziglang
tiny9 check game.c --out out/
tiny9 pack game.c --out dist/
```

With `tiny9` you can use `game.c` wherever you use `game.lua`. The title and the help are taken from `// name:`, `// id:`, `// how:` and `// controls:` lines at the top of the file.

A module can be up to 512 KB, and its memory while running is limited by the board's Lua heap size, which is set in the board file.

For a program that waits inside its own game loop (most Arduboy games are like this) you need a different setup. Export `run` and process the module with `wasm-opt --asyncify`. The steps are in [`platforms.md`](platforms.md).

## Share your game

Run `tiny9 pack` to get a link with the whole game in it, which anyone can open on the Tiny9 page.

You can also send the `.t9` file, to be opened on the Tiny9 page or copied to a board along with the other games. Board steps are in [`device.md`](device.md).

To make the game with a language model, start with [`ai/README.md`](../ai/README.md).
