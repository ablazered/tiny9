# Tiny9: 3D, light and big scenes

This page adds to `ai.md` and `short.md`: what the engine can draw beyond flat shapes and sprites, techniques that work, and finished games to read. What of it fits the game is your decision.

The heavy drawing is done in C inside the engine, so one Lua call can draw a whole scene. The picture has up to 128 grays and is dithered to 1 bit at the end of the frame. A night street race in 3D, a flight from the launch pad to orbit and Doom run on this console.

## What the engine can draw

- **Textured 3D** (`tex3`, `cam3`, `mesh3`, `draw3`): models and buildings made of triangles and quads with gray textures, a free camera, hidden surfaces removed with a depth buffer, transparent texels, glowing faces. Full description below, "Textured 3D".
- **Grayscale** (`gray`, `shade`, `dither`): every drawing function draws in grays into an array of the program, which can be kept, copied and mixed. Full description below, "Grayscale".
- **Light** (`light`, `glow`): up to 16 lamps that light the picture, darkness around them, soft halos. Below, "Grayscale".
- **Wet ground** (`mark`, `reflect`) and **radial blur** (`smear`). Below, "Grayscale".
- **Landscape** (`terrain`, `terrain_top`, `terrain_dist`, `cam_project`): a height map as ground with sun and shade, hills that hide each other, haze, a curved horizon. `planet` draws the same world from space as a globe. Short form in `ai.md`, all camera fields in `ai/ai-advanced.md`, "Column rendering".
- **Rooms** (`gridview`, `gridspr`, `grid_ray`): walls, floors and ceilings of different height, wall pictures, sliding doors, windows, portals, sprites hidden by walls. `ai/ai-advanced.md`, "Grid walls and portals".
- **3D models inside a landscape or a room**: `cam3(cam)` takes the camera of `terrain` or `gridview`. Below, "Textured 3D".
- **Many objects in one call** (`drawlist`, `shapelist`, `sprlist`): points, lines, circles, scaled sprites from an array. `ai/ai-advanced.md`, "Drawing lists".
- **Sprites turned and scaled** (`rspr`, `sspr`), sheets as a second screen to draw into, maps: `ai.md` and `ai/ai-advanced.md`, "Sheets and maps".
- **Noise, smooth motion, particles, screen transitions, shake**: `ai.md`.

`ai.md`, `ai/ai-advanced.md` and `docs/api.md` (the reference of every function) are printed with `tiny9 docs ai`, `advanced` and `api`. On the web they are at https://raw.githubusercontent.com/ablazered/tiny9/main/ followed by the path.

## Techniques

**A mesh built in code.** Fill the vertex and face arrays once in `_init`, then draw the whole mesh with one call. The camera and the vertices can change every frame:

```lua
-- box(x, z, half width, height, gray) adds four walls and a roof to one mesh.
local NB = 40
local V, F, nv, nf = array(NB * 24, "f32"), array(NB * 80, "i16"), 0, 0
local function box(x, z, r, h, g)
  local a = nv // 3
  for i = 0, 7 do V[nv], V[nv + 1], V[nv + 2] = x + ((i & 1) * 2 - 1) * r, (i >> 1 & 1) * h, z + ((i >> 2) * 2 - 1) * r nv += 3 end
  for _, s in ipairs{{2,3,1,0, 0}, {3,7,5,1, -50}, {7,6,4,5, 0}, {6,2,0,4, -50}, {6,7,3,2, 50}} do        -- the corners clockwise from outside, and the light of the side
    for i = 1, 4 do F[nf * 16 + i - 1] = a + s[i] end
    F[nf * 16 + 4], F[nf * 16 + 6] = -1, mid(0, g + s[5], 255)                                         -- no texture, one gray
    nf += 1
  end
end
function _init()
  for i = 0, NB - 1 do box(i % 8 * 3 - 10.5, i // 8 * 4 + 2, 1, 1 + rnd(5), 90 + rndi(100)) end
end
function _draw()
  local a = frame() / 900
  cam3(sin(a) * 22, 9, 10 - cos(a) * 22, a, -0.06)                             -- the camera goes round the middle of the scene
  mesh3(V, F, 0, nf)
  draw3(30, 2)
end
```

**Gray, then sharp.** Paint the still part of the picture once in `_init`, copy it every frame, light it, show it with `gray()`, and draw the player and the text over it in black and white:

```lua
local W, H = width(), height()
local G, B = array(W * H, "u8"), array(W * H, "u8")
function _init()                                                              -- the still part of the picture, drawn once
  gray(B) cls(shade(20))
  for y = 0, H // 2 do line(0, y, W, y, shade(20 + y)) end
  circfill(W * 0.7, 60, 22, 7) glow(W * 0.7, 60, 90, 70, 90)
  gray()
end
function _draw()
  local t = frame()
  gray(G) G:copy(B)
  mark(true) rectfill(0, H // 2, W, H, shade(40)) mark(false)
  reflect(H // 2, 3, t // 4)
  light(mid(60, 256 - t, 256), W * 0.7, 60, 160, 200, t * 2 % W, 170, 70, 260)      -- dusk falls, two lamps stay
  gray()                                                                      -- the gray picture is on the screen
  rectfill(150, 100, 170, 160, 7) rect(149, 99, 171, 161, 0)                   -- black and white over it
end
```

- **3D over a gray sky.** Draw the sky and the light in gray, call `gray()`, then `cam3`, `mesh3` and `draw3(-1)`: the faces cover the sky and the sky stays where there are none.
- **Half size far, full size near.** Draw the world with `draw3(bg, 2)`, then a new `cam3` and `draw3(-1)` for the hero. Big dots in the distance are not noticed, and the hero is sharp.
- **Less detail at speed.** While the picture is smeared or shaken, leave out small things: they are not seen, and the time goes to the blur.
- **Long work in parts.** A new level, shadows of a whole town or a large picture take more than one frame. Do a part of it in each `_update` into a second sheet or array, and show it when it is ready.
- **Layers.** Drawings that move at different speeds and differ in gray give depth without 3D.

**Speed.** The budget is 33.3 ms a frame. A full gray picture with a reflection and two lamps took 7 ms on the chip model, the 40 boxes above 6 ms. Check with `tiny9 check` when you have it. Without it, use `scale` 2, stay under 500 triangles and build all arrays in `_init`.

## A game in C

A Lua game can be enough for everything above, because the drawing itself is already in C. Write in C what Lua is too slow for: a renderer of your own, a physics step over thousands of points, a port of a C program. The whole program is then in C, compiled to WebAssembly: one game cannot mix Lua and C files. The engine calls have the same names, with fixed arguments (`engine/include/tc_api.h` declares them, there is no libc).

You need a shell and the compiler: `pip install tiny9 ziglang`. `tiny9` takes `game.c` wherever it takes `game.lua` and compiles it first. The title and the help are comment lines at the top, as in a Lua game:

```c
// name: My game
// id: mygame
// how: Ride to the right
// controls: right=faster
#include "tc_api.h"
static int x;
TC_EXPORT("init") void init(void) {}
TC_EXPORT("update") void update(void) { x += btn(BTN_RIGHT) ? 3 : 1; }
TC_EXPORT("draw") void draw(void) { cls(0); color(7); rectfill(x % width(), 100, x % width() + 20, 120); }
```

```sh
tiny9 check game.c --out out/
tiny9 pack game.c --out dist/
```

`tc_api.h` is found by itself, and `tiny9 docs c` prints it. Files of your own next to `game.c` are included with `#include "part.h"`. Without `set_fps(30)` in `init` a program in C runs at 60 frames a second, so the budget of a frame is 16.7 ms. `peek`, `poke` and the interactive console are for Lua games: test a program in C with `tiny9 run game.c --keys "0-30 right" --shots 30,60 --out out/`.

The user opens `dist/mygame.t9` on the page with "Choose a file". It runs there at the full speed of the browser. For the same speed on an ESP32-S3, machine code is added to the cart (`engine/aot/README.md` in the repository), and without it the program is interpreted. In `init`, `has("fast")` is 1 when the program runs at full speed.

More: `docs/make-a-game.md` "Games in C", `ai/ai-advanced.md` "Heavy C programs", the commented `examples/c-example/main.c`. Games in C to read: `games/originals/night-shift/src/`, `games/originals/kettle-wars/src/` (water that falls, flows and digs the ground).

## Finished games to read

The repository has finished, tested games. With the `tiny9` tool, `tiny9 examples` prints the list of the examples and the games of `originals/`, and `tiny9 examples NAME --out ref/` writes the source of one. Their code works, so you can use it as an example of the calls and the techniques. On the web the addresses begin with https://raw.githubusercontent.com/ablazered/tiny9/main/

- `examples/api-tour/pages/p_terrain.lua`: a short `terrain` and `planet` with the camera set up, and models on the ground
- `examples/api-tour/pages/p_wolf.lua`: a room in first person with textured walls and a sliding door
- `examples/api-tour/pages/p_scene.lua`, `crate.lua`: a textured crate and a camera that walks round it
- `games/demakes/ksp/src/j_terrain.lua`, `j_fcam.lua`: a flight from the ground to orbit: `terrain` near, `planet` far, one camera for everything, stars, smoke
- `games/originals/night-shift/src/frame.c`, `city.c`: the night race: the city at half size and the car at full size, a wet road, headlights, speed blur. It is in C, the calls have the same names
- `games/originals/gnomon/src/look.lua`: still parts painted once into a sheet, moving shadows over them
- `games/originals/lidslide/src/look.lua`, `draw.lua`: hills in layers drawn with `drawlist`, a sun that sets, snow
- `games/originals/sundial-isles/src/draw.lua`, `land.lua`: an island town, shadows that follow the sun, long work done in parts
- `games/originals/captcha-the-flak/main.lua`: a complete game in one file

You can find more in `games/README.md`. Games in several files are joined by their `pack.sh`, but your answer is one file. The examples and the games in `originals/` are under the MIT license. For the others, read "Rights" in the README of the game before you copy code.

<!-- api: Textured 3D -->
## Textured 3D

Walls, floors, roofs and models made of faces with gray textures, drawn with perspective and dithered to 1 bit. Hidden surfaces are removed with a depth buffer, so the order of the faces does not matter. A scene is one `cam3`, any number of `mesh3` and one `draw3`, all in `_draw`.

| Lua | Returns | Notes |
|---|---|---|
| `tex3(id, w, h, pix)` | none | Texture `id` (0 to 63). `w` and `h` are powers of two from 8 to 256. `pix`: `w * h` gray bytes, 0 black to 255 white, top row first, in a string or a `"u8"` array. The pixels are copied, so call it once in `_init`. |
| `cam3(x, y, z, yaw, [pitch=0], [focal])` | none | Starts a scene. `x` is right, `y` up, `z` ahead, in meters. `yaw` (to the right) and `pitch` (up) are in turns. `focal` is in pixels, 0.55 of the window's width by default. |
| `cam3(cam)` | none | The same with the camera record of this frame's `gridview` or `terrain` (see below). |
| `mesh3(verts, faces, [first=0], [n], [x, y, z, yaw])` | faces that may be seen | Adds `n` faces from number `first` (all by default), turned and moved. |
| `draw3([bg=-1], [scale=1])` | triangles left out | Draws the scene. `bg` 0 to 255 is the gray behind the faces, with -1 the screen stays as it is there. `scale` 2 draws at half the size and doubles the pixels. |

- **Vertices** are an `"f32"` array of `x, y, z`.
- **Faces** are an `"i16"` array of 16 numbers each: `a, b, c, d, tex, flags, light, 0, u0, v0, u1, v1, u2, v2, u3, v3`. `a` to `d` are vertex numbers from 0, clockwise when you look at the face from its front. Back faces are culled. `d = -1` makes a triangle, and the four corners of a quad lie in one plane.
- `u` and `v` are texels. The texture repeats past its edges.
- `light` (-255 to 255) is added to the texture. With `tex = -1` the face is one gray, `light` 0 to 255.
- `flags` add up: `FACE_BOTH` (1) shows the face from both sides, `FACE_KEY` (2) treats texels of 0 as transparent (color key), `FACE_LIGHT` (4) is additive blending of the texture with what is behind it (a glow). Light hides nothing.
- `clip` sets the window and has to come before `cam3`. The camera looks at its middle. `camera`, `fillp`, `drawmode`, `dither` and `sheet` do not change the faces.
- Nothing nearer than 0.25 m is drawn. Depth has 16 bits: 0.15 m apart is enough at 50 m, 0.6 m at 100 m. Put a sign a few centimeters in front of its wall.
- For a turn about all axes (a banking plane) turn the vertices with `xform3` into a second array first.
- Draw the sky before `draw3(-1)` and the text after it.

**Models in a room or on the ground.** Call `gridview` or `terrain`, then `cam3(cam)` with the same camera record, `mesh3` and `draw3(-1)`. The faces get the same view, walls and hills hide them, and they hide what is behind them. Positions are in meters: cell (2.5, 4) with `cam[CAM_CELL]` 3 is `x` 7.5, `z` 12. `terrain` keeps the depth of its picture only with `COL_SOLID` in `cam[CAM_FLAGS]`, which takes `2 * width * height` bytes. Two crates in a room cost about 5 ms on an ESP32-S3, eight crates on the ground about 6 ms with `COL_SOLID`. A model is not seen through a portal, `cam[CAM_R]` (the curve of a planet) does not bend it, and `planet` hides nothing.

Two scenes in one frame give a big model at full size in a world at half the size: `draw3(bg, 2)` for the world, then a new `cam3` and `draw3(-1)`.

```lua
local V, F = array(12, "f32"), array(16, "i16")
function _init()
  local p = array(64 * 64, "u8")
  for i = 0, 4095 do p[i] = (i \ 512 + i % 64 \ 8) % 2 * 150 + 50 end       -- a chessboard
  tex3(0, 64, 64, p)
  for i, v in ipairs{-1,1,0, 1,1,0, 1,-1,0, -1,-1,0} do V[i - 1] = v end
  for i, v in ipairs{0,1,2,3, 0,FACE_BOTH,0,0, 0,0, 64,0, 64,64, 0,64} do F[i - 1] = v end
end
function _draw()
  cam3(0, 0, -3, 0)
  mesh3(V, F, 0, 1, 0, 0, 0, frame() / 200)
  draw3(0, 2)
end
```

**Speed.** Use `scale` 2 and keep a scene under about 1000 visible triangles (`mesh3` returns the visible faces). On an ESP32-S3 at 400x240, a scene of 548 triangles takes 22 ms at full size and 13 ms at `scale` 2, one of 1600 triangles 37 and 23 ms. Many small triangles cost more than large ones: give a distant house a box and a distant character a model of 50 to 100 triangles. A face out of view still costs about 3 us in `mesh3`, so split a large world into parts (`first`, `n`) and pass the parts near the camera.

**Memory.** On a board with PSRAM the first `cam3` takes 262 KB, which holds 3000 triangles. A 64 x 64 texture takes 5.5 KB. A board without PSRAM draws the same scenes with up to 256 triangles, for 26 KB. `draw3` returns the number of triangles that found no room, and `tiny9 check` names it.
<!-- end -->

<!-- api: Grayscale -->
## Grayscale

A program can draw in 128 grays. The picture is dithered to 1 bit at the end of `_draw`, in the mode the player chose (system menu Picture, MENU + LEFT or RIGHT, the same list as for `blit_pal`). The grays are in an array of the program, the grayscale framebuffer. `cls`, `pset`, lines, shapes, sprites, maps and text draw to it. `blit_pal` and `draw3` make their own dots, so call them after `gray()`.

| Lua | Notes |
|---|---|
| `gray(G, [mode=PIC_BAYER], [lo=40], [hi=205], [x, y, w, h, scale])` | From here to the end of `_draw`, or to `gray()`, drawing goes to `G`, an `array(w * h, "u8")` with the row rounded up to a multiple of 4. `mode` is the mode the program prefers (`PIC_TONES`, `PIC_THRESHOLD`, `PIC_BAYER`, `PIC_CONTRAST`, `PIC_ATKINSON`). Grays up to `lo` are plain black, from `hi` on plain white. With `x, y, w, h` the picture is a part of the screen, `scale` 2 makes every pixel 2 x 2 dots (`x` and `w * scale` are multiples of 8). |
| `gray()` | Shows the picture now. What follows is drawn in black and white over it. |
| `shade(v)` | The gray `v`, 0 to 255, as a color for every drawing function and for `color` and `cls`. |
| `glow(x, y, rx, ry, [amount=100])` | Adds light in a soft ellipse, up to `amount` in the middle. Below 0 it takes light away. |
| `light(ambient, [x, y, r, power], ...)` | Multiplies the picture by the light, in 1/256: `ambient` everywhere and up to 16 lamps. |
| `mark([on=true])` | Marks what is drawn from here on. The mark is not visible, `reflect` reads it. |
| `reflect(row, [wet=2], [t=0])` | A wet ground: the picture above `row` runs down the marked pixels below it as streaks. `wet` 1 to 3 is how much comes back, another `t` moves the ripples. |
| `smear(tmp, x, y, amount)` | A radial blur away from the point `x, y`. The area around the point stays sharp. `amount` 0 to 1. `tmp` is a second array as large as `G`, its contents and the marks are lost. |

- **Colors.** In a grayscale picture 0 is black and 7 is white, the other colors have the brightness they have in PICO-8. Outside it 7 is ink and 0 is paper, so a black and white game becomes a negative when `gray` is added.
- **Sheets** are drawn with the pen: `color(7)` gives white ink on black paper, `color(0)` black ink on white paper, as the sheet looks without `gray`. A shape or text with a color argument changes the pen, so set it before the sprites.
- **`dither(a)`** mixes: `dither(0.4)` draws 40 % of the new gray over 60 % of the old one. This is fog, shadow and glass.
- **`pget`** returns a color of `shade`, 256 to 511.
- **Readable pictures.** Neighboring things need grays at least 40 apart. Draw the player and the text last, in 0 or 7, with an outline of the other one.
- **A background that stands still** is drawn once into a second array in `_init`, then `G:copy(B)` starts every frame.

A street in the rain:

```lua
local G = array(width() * height(), "u8")
function _draw()
  local t, W, H = frame(), width(), height()
  gray(G)
  cls(shade(24))
  for i = 0, 9 do rectfill(i * 44 - 10, 60 + i * 37 % 50, i * 44 + 24, 129, shade(60 + i * 23 % 60)) end
  for x = 60, W, 130 do circfill(x, 84, 4, 7) glow(x, 84, 60, 46, 150) end
  mark(true) rectfill(0, 130, W, H, shade(50)) mark(false)
  reflect(130, 3, t // 3)
  srand(4)
  for i = 1, 40 do local x, y = rnd(W), (rnd(H) + t * 9) % H line(x, y, x - 2, y + 7, shade(150)) end
end
```

Fog between the layers of a landscape:

```lua
local G = array(width() * height(), "u8")
function _draw()
  local W, H = width(), height()
  gray(G)
  cls(shade(200))
  for k = 1, 4 do
    for i = -1, 8 do circfill((i * 70 + k * 31 - frame() * k * 0.3) % (W + 80) - 40, 110 + k * 30, 34 + k * 4, shade(120 - k * 24)) end
    if k < 4 then dither(0.4) rectfill(0, 0, W, H, shade(200)) dither() end      -- the farther, the more fog
  end
end
```

A lantern in the dark:

```lua
local G, B = array(width() * height(), "u8"), array(width() * height(), "u8")
function _init()
  gray(B) cls(shade(90))
  for i = 1, 200 do circfill(rndi(width()), rndi(height()), 3 + rndi(9), shade(60 + rndi(120))) end
  gray()                                              -- B is a picture now, drawn once
end
function _draw()
  local x, y = 200 + cos(frame() / 200) * 120, 120 + sin(frame() / 130) * 60
  gray(G) G:copy(B)
  light(14, x, y, 80, 300, 330, 60, 40, 200)          -- the lantern, and a second lamp
  circfill(x, y, 3, 7)                                -- after the light: it stays white
end
```

Speed:

```lua
local G, T = array(width() * height(), "u8"), array(width() * height(), "u8")
function _draw()
  local cx, cy = width() // 2, height() // 2
  gray(G) cls(shade(30))
  for i = 1, 90 do
    local a, r = i * 0.618, (i * 53 + frame() * 5) % 240
    circfill(cx + cos(a) * r, cy + sin(a) * r, 1 + r // 40, shade(min(255, 120 + r)))
  end
  smear(T, cx, cy, 0.7)
  print("WARP", cx - 12, 8, 7)                        -- after the smear: sharp
end
```
<!-- end -->
