# 1-bit art: a direction, helpers, and 18 recipes with code

Reference, opened when the art looks flat (the requirements are in short.md "Look"). Screen 400x240, one bit: ink (color 7) or paper (0). Clarity first, style second. Games that look good copy a technique; they do not invent a style from nothing.

## Choose ONE direction
| Direction | How it is drawn | Fits |
|---|---|---|
| Ink on paper | solid ink sprites, a 1 px paper ring around each, backgrounds as thin line drawings, lots of white | most games |
| Night | `invert(true)` once in `_init`: the screen becomes white on black; light sources and stars are the only bright things | horror, space, stealth, fishing at night |
| Woodcut | 2 px outlines, dark masses drawn as horizontal lines every 2 or 3 px (`hatch` below), never dither | adventure, ships, history, folk tales |
| Sticker | big rounded shapes (`rrect`, `circfill`), a thick ink outline, a paper ring, then a second ink ring, faces with eyes | puzzles, board games, cute games |
| Silhouette | characters and ground as solid ink against a big paper sky with one large shape (a sun disc, a moon, a city line) | runners, platformers, action |
| Line art | 1 px lines only, no fills, vector shapes turned with `poly` | space shooters, Asteroids-like, racing, Tempest-like |
| Chunky | every art pixel drawn as 2x2 (`chunky` below): sprites of 12x12 become 24x24 and read from far away | arcade, demakes of 8-bit games |
| LCD handheld | fixed positions on a grid, characters jump between them, the unused poses drawn once as faint outlines | Game & Watch style games |

Mix two only when one is the world and the other the interface. Sizes: characters 20 to 40 px on the long side, the player too, enemies 12 px or more, pickups 8 or more, shots 8x3 or more, grid tiles 16 to 24, a board or map at least 60 % of the screen height.

## Helpers (used by every recipe)
```lua
function outlined(rows)                  -- a paper ring (o) around the ink (#)
                                         -- in the picture itself, 8 neighbors: sprite_outline() has 4 and draws 5 times per spr
  local w, h, out, N = #rows[1], #rows, {}, {}
  for y = -1, h + 2 do                   -- N[y][x]: 35 ink, 1 next to ink in its row
    local r = rows[y] and "." .. rows[y] .. "." or string.rep(".", w + 2)
    N[y] = {string.byte(r:gsub("[^#]#", "\1#"):gsub("#[^#]", "#\1"), 1, -1)}
  end
  for y = 0, h + 1 do
    local a, n, c = N[y - 1], N[y], N[y + 1]
    local b = {string.byte(rows[y] and "." .. rows[y] .. "." or string.rep(".", w + 2), 1, -1)}
    for x = 1, w + 2 do
      if b[x] == 46 and (n[x] == 1 or a[x] == 35 or a[x] == 1 or c[x] == 35 or c[x] == 1) then b[x] = 111 end
    end
    out[y + 1] = string.char(table.unpack(b))
  end
  return out
end
function chunky(rows)                    -- every art pixel as 2x2 (not rspr at scale 2: outlined() after this keeps a 1 px ring)
  local out = {}
  for r in all(rows) do local s = r:gsub(".", "%0%0") add(out, s) add(out, s) end
  return out
end
function flashed(rows)                   -- ink and paper swap (no call recolors a sprite, so it is a second picture)
  local out = {}
  for r in all(rows) do add(out, (r:gsub("[#o]", {["#"] = "o", o = "#"}))) end
  return out
end
function hmirror(rows) local o = {} for r in all(rows) do add(o, r .. string.reverse(r)) end return o end
function hatch(x0, y0, x1, y1, step) for y = y0, y1, step do line(x0, y, x1, y, 7) end end
```

Build every sprite once, at the top level or in `_init`: `img = sprite(outlined(rows))`, `img_hit = sprite(flashed(outlined(rows)))` (drawn 2 to 4 frames after a hit); never in `_draw` or `_update`. These helpers work on whole rows (`gsub`, `string.byte`): 70 sprites of 34x34 (`outlined(chunky(rows))`) cost 0.89 million instructions, inside the 2 million of one call; do not rewrite them to work pixel by pixel with `sub()`: that costs about 183,000 per sprite, so 11 of them already exceed the 2 million of one call and the file does not load.

**A character is a silhouette plus one detail.** Filled black, player, enemy and pickup must still differ (aspect ratio, a spike, a tail, ears, wings). Round reads friendly, spikes danger. Eyes are `o` pixels; put defining parts outside the body outline. **Animation:** 2 walk frames every 6 frames, an idle bob `y + flr(sin(tick / 40) + 0.5)`, a blink for 4 frames every 90, a squash frame on landing, `flip_x` for facing.

**Dither as little as possible:** only large still areas (24x24 px or more), one kind per screen; never on something that moves (the pattern is fixed to the screen and swims; for a scrolling dark area use `fillp(0x0f0f)` lines). The exception is a small `dither(0.5)` shadow under a mover. Text and sprites over dither or ink get a paper box or ring. Prefer hatching and solid shapes to gray.

**Composition:** half of the play area plain paper; detail around the player and the goal; a ground line at about y = 160; 2 or 3 background layers made once in `_init`, never random per frame; HUD in a 14 px band (`rectfill(0, 0, SCREEN_W - 1, 13, 0)`, `line(0, 14, SCREEN_W - 1, 14, 7)`); panels with a double `rect` border; a 4 px grid and 4 px from the edges. **Type:** titles `text_scaled(s, x, y, 3)` (18x30 per letter) or `font(2)`; a title cut out of a black band: `rectfill(0, 60, SCREEN_W - 1, 110, 7) color(0) text_scaled(s, (SCREEN_W - 18 * #s) // 2, 70, 3) color(7)`; HUD `font(0)`, at most 50 characters per line.

## Gallery: 18 recipes
The sheets `gallery/gallery-1.png`, `gallery-2.png`, `gallery-3.png` (400x240 at 2x) show what each draws; `gallery/gallery.lua` runs all of it (`tiny9 -c "load gallery/gallery.lua; run 5; shot a.png"`; A turns the page). Pick the recipes that fit your look, copy the functions, change the drawing, never the rule. If your screenshot is flatter than the sheet, a recipe is missing.

| The game looks like | Use |
|---|---|
| a blob, or characters vanish into the background | 1 ring, 2 chunky, 4 silhouettes |
| the characters feel dead | 3 four frames, 15 moods |
| the world is empty or noisy | 7 hatching, 9 big shapes, 13 textures, 14 composition |
| a flat gray area | 8 dither band (only that) |
| a night, dungeon or horror game | 10 night |
| a vector shooter or racer | 5 vector |
| the screens look like a test | 11 interface, 12 title band, 16 type |
| a dialog or story game with no faces | 17 portrait |
| a hit, a kill or a crash that just vanishes | 18 explosion |

`tick` is a frame counter your `_update` increases. Sprites and tables are made once at the top of the file, never inside `_draw` (building them there costs 87 ms per frame against a budget of 33 ms).

## The cast (made once)

Every actor is the left half of its picture, mirrored (`hmirror`), then given a paper ring (`outlined`; both are in the helpers above). A character is a silhouette plus one detail: ears, wings, spikes, a facet; `o` pixels are the eyes. More helpers and the cast follow; the sprite variants (hit, blink, squash, chunky, moods) all come from these drawings.

```lua
function silhouette(rows)
  local o = {}
  for r in all(rows) do add(o, (r:gsub("o", "#"))) end
  return o
end
function squashed(rows)                  -- 2 rows lower, 2 px wider
  local o, n = {}, #rows
  for i, r in ipairs(rows) do
    if i ~= flr(n / 2) and i ~= flr(n / 2) + 1 then
      add(o, sub(r, 1, 2) .. sub(r, 2, #r - 1) .. sub(r, #r - 1, #r))
    end
  end
  return o
end
function shape(t)                        -- {x0, y0, x1, y1, ...} as an f32 array, made once
  local a = array(#t, "f32")
  for i = 1, #t do a[i - 1] = t[i] end
  return a
end
local vbuf = array(64, "f32")            -- the turned points of one call, up to 32 points
function vpoly(x, y, a, s, pts, c)       -- the shape `pts` turned by `a` turns, `s` times larger, at x, y
  local n = #pts // 2
  xform(pts, n, a, s, x, y, vbuf)
  poly(vbuf, c or 7, n)
end
```

```lua
-- the cast: each actor is the left half of its picture, mirrored, then given a paper ring
local cat_half = {
  "..#.....", "..##....", "..######", ".#######", ".#######",
  ".##oo###", ".##oo###", ".#######", ".######o", "..######",
  "..######", ".#######", ".#######", ".##..###", ".##..###"}
local bat_half = {
  "##....#.", "####.###", "########", ".#o#####", "..######", "...#####", "....#.##"}
local urchin_half = {
  "....#...", "#...#...", ".#.###..", "..######", "########", "##oo####",
  "########", "..######", ".#.###..", "#...#...", "....#..."}
local gem_half = {
  "...#####", "..######", ".#######", "########", ".#######", "..######", "...#####", "....####", ".....###"}
local cat_rows, bat_rows = hmirror(cat_half), hmirror(bat_half)
local urchin_rows, gem_rows = hmirror(urchin_half), hmirror(gem_half)
cat, bat = sprite(outlined(cat_rows)), sprite(outlined(bat_rows))
urchin, gem = sprite(outlined(urchin_rows)), sprite(outlined(gem_rows))
cat_raw, gem_raw = sprite(cat_rows), sprite(gem_rows)
cat_hit = sprite(flashed(outlined(cat_rows)))             -- 2 to 4 frames after a hit
cat_big = sprite(outlined(chunky(cat_rows)))              -- the same cat as 2x2 pixels
cat_big_raw = sprite(chunky(cat_rows))                    -- and without the ring
local blink = {}
for i, r in ipairs(cat_half) do blink[i] = (i == 6) and ".#######" or r end
cat_blink = sprite(outlined(hmirror(blink)))              -- eyes shut
```

```lua
cat_squash = sprite(outlined(squashed(cat_rows)))        -- 3 frames on landing
local cast_rows = {cat_rows, bat_rows, urchin_rows, gem_rows}
mood_names = {"happy", "angry", "shock", "dead"}
local eyes = {{".#######", ".##oo###", ".##oo###"}, {".#######", ".###o###", ".##oo###"},
              {".##oo###", ".##oo###", ".##oo###"}, {".##o#o##", ".###o###", ".##o#o##"}}
cat_moods = {}
for m = 1, 4 do
  local half = {}
  for i, r in ipairs(cat_half) do half[i] = r end
  half[5], half[6], half[7] = eyes[m][1], eyes[m][2], eyes[m][3]
  if m == 3 then half[9] = ".#####oo" end                -- open mouth
  cat_moods[m] = sprite(outlined(chunky(hmirror(half))))
end
cast_sil, cast_art = {}, {}
for i, rows in ipairs(cast_rows) do
  cast_sil[i] = sprite(silhouette(rows))
  cast_art[i] = sprite(outlined(rows))
end
```

## 1 Paper ring: readable on anything

An `outlined` sprite carries a one-pixel ring of paper, so it stands out on stripes, on hatching, on ink. Use it for every actor and pickup. The test is a background of bold ink: a bare sprite sinks into it, a ringed one is cut out of it.

```lua
function gal_ring()                      -- a paper ring keeps a sprite readable on any background
  for x = 0, 199, 8 do rectfill(x, 0, x + 3, 68, 7) end      -- bold ink stripes behind both cats
  spr(cat_big_raw, 34, 14)               -- no ring: the cat dissolves into the stripes
  spr(cat_big, 130, 13)                  -- ring: a paper halo cuts it out
  rectfill(30, 50, 76, 62, 0) rect(30, 50, 76, 62, 7) print("bare", 42, 52, 7)
  rectfill(126, 50, 172, 62, 0) rect(126, 50, 172, 62, 7) print("ring", 138, 52, 7)
end
```

## 2 Chunky: the same art at 2x2

Sprites of 8 to 16 pixels turn into 16 to 32 pixels that read from across the room. The natural choice for demakes of 8-bit games.

```lua
function gal_chunky()                    -- every art pixel as 2x2: reads from across the room
  spr(cat, 24, 22)
  spr(cat_big, 70, 8)
  spr(bat, 130, 14) spr(urchin, 160, 12)
  print("1x", 26, 48, 7) print("2x", 76, 52, 7) print("bat, urchin", 124, 36, 7)
end
```

## 3 Four frames from one drawing

Idle, blink (change one row of eyes), squash (drop two rows, widen by two columns, for 3 frames on landing) and hit (`flashed`: ink and paper swap, for 2 to 4 frames). Swap them with `tick`, never every frame.

```lua
function gal_frames()                    -- idle, blink, squash, flash: four frames from one drawing
  local frames = {cat, cat_blink, cat_squash, cat_hit}
  for i = 1, 4 do spr(frames[i], 12 + (i - 1) * 48, 22 + (i == 3 and 2 or 0)) end
  print("idle", 12, 50, 7) print("blink", 56, 50, 7) print("squash", 104, 50, 7) print("hit", 164, 50, 7)
end
```

## 4 Silhouettes: the five-second test

Fill every actor black. If two cannot be told apart, change the outline: ears, wings, spikes, a different aspect ratio. Pickups differ from enemies by shape, never by dither.

```lua
function gal_sil()                       -- fill it black: can you still tell them apart?
  for i = 1, 4 do
    spr(cast_sil[i], 18 + (i - 1) * 46, 6)
    spr(cast_art[i], 18 + (i - 1) * 46, 38)
  end
end
```

## 5 Vector line art

Shapes as f32 arrays of points, made once and turned with `xform`: `poly` draws the outline, `polyfill` fills. A flame is a second small polygon whose length changes with `tick`; shots are short dashes; an explosion is lines running out from one point.

```lua
local ship, flame = shape{14, 0, -9, -8, -5, 0, -9, 8}, shape{-7, -3, -14, 0, -7, 3}
local rock, stone = shape{0, -12, 10, -4, 6, 10, -4, 11, -11, 2}, shape{0, -9, 8, -3, 8, 6, -2, 9, -9, 3}
function gal_vector()                    -- line art: shapes made of polygons, turned with xform
  vpoly(26, 36, 0, 1, ship)
  flame[2] = -14 - tick % 3 * 2          -- the tip of the flame
  vpoly(26, 36, 0, 1, flame)
  vpoly(88, 22, 0.1, 1.3, ship)
  vpoly(140, 24, 0, 1.2, rock)
  vpoly(168, 52, 0.3, 1, stone)
  for i = 0, 2 do line(48 + i * 12, 36, 52 + i * 12, 36, 7) end     -- shots
  for i = 0, 5 do line(110 + cos(i / 6) * 3, 52 + sin(i / 6) * 3, 110 + cos(i / 6) * 9, 52 + sin(i / 6) * 9, 7) end
end
```

## 6 A shadow that follows height, and `rspr`

`dither(0.5)` before a shape draws half of its pixels, which is a gray shadow: use it for shadows and fades of small things. The shadow is wide when the object is low and narrow when it is high. `rspr(img, x, y, turns, scale)` turns and scales a sprite about its center (x, y is the center): a tilt of 0.05 to 0.1 turn is a hit reaction, a full turn per second is a pickup spin. It turns cleanly when the shape is big and round or solid (a saw blade, a wheel, a coin, a ship of 20 px or more); a small or thin sprite turns roughly, so draw those by hand or scale them up first.

```lua
local gear_rows = {}                  -- a saw blade of 25x25, built once: eight teeth, a hole in the middle
for y = -12, 12 do
  local row = ""
  for x = -12, 12 do
    local r, reach = sqrt(x * x + y * y), 9.5 + (sin(atan2(x, y) * 8) > 0 and 2.5 or 0)
    row = row .. (r < 3.5 and "o" or r <= reach and "#" or ".")
  end
  add(gear_rows, row)
end
gear = sprite(outlined(gear_rows))
function gal_shadow()                    -- a dithered shadow shrinks as the thing rises; rspr turns a big round shape
  line(0, 57, 99, 57, 7)
  for i = 0, 2 do
    local x, h = 6 + i * 32, 3 + i * 12  -- height above the ground, in pixels
    local w = 13 - i * 4                 -- half width of the shadow: wide when low
    dither(0.5) ovalfill(x + 8 - w, 54, x + 8 + w, 60, 7) dither()
    spr(gem, x, 55 - h - 11)
  end
  for i = 0, 2 do                        -- the same blade turned by 0, 0.03 and 0.06 of a turn
    rspr(gear, 122 + i * 32, 27, i * 0.03, 1)
  end
  print("shadow", 6, 3, 7) print("0", 120, 50, 7) print(".03", 148, 50, 7) print(".06", 180, 50, 7)
end
```

## 7 Hatching: mass without dither

Horizontal lines, denser where it is darker, make a ball or a wall look solid and still read as drawing. Hatching is steady when it moves, dither is not.

```lua
function gal_hatch()                     -- mass without dither: horizontal lines, denser where it is darker
  local cx, cy, r = 52, 34, 26
  for dy = -r, r do
    local w = flr(sqrt(r * r - dy * dy))
    local k = (dy + r) / (2 * r)         -- 0 at the top, 1 at the bottom
    local step = k > 0.78 and 1 or k > 0.55 and 2 or k > 0.35 and 4 or 0
    if step > 0 and dy % step == 0 then line(cx - w, cy + dy, cx + w, cy + dy, 7) end
  end
  circ(cx, cy, r, 7)
  hatch(86, 40, 150, 62, 2) rect(86, 40, 150, 62, 7)     -- a wall in the shade
  line(86, 40, 100, 28, 7) line(150, 40, 164, 28, 7) line(100, 28, 164, 28, 7) line(164, 28, 164, 50, 7) line(150, 62, 164, 50, 7)
end
```

## 8 A dither band, the one allowed use

A large still area (a sky) can be a gradient made of `dither(level)` bands behind solid shapes. Nothing dithered moves, no text sits on it.

```lua
function gal_dither()                    -- dither only for a big still area: a gradient sky behind a solid skyline
  for i = 0, 7 do dither(1 - i / 8) rectfill(0, i * 5, 199, i * 5 + 4, 7) end
  dither()
  circfill(150, 30, 10, 0)
  rectfill(0, 42, 199, 68, 7)
  for x = 0, 190, 20 do rectfill(x + 2, 36 - (x * 7) % 11, x + 15, 42, 7) end
  for x = 6, 190, 10 do for y = 46, 64, 6 do if (x * y) % 3 == 0 then rectfill(x, y, x + 2, y + 2, 0) end end end
end
```

## 9 Big shapes, one ground, mostly paper

One enormous simple shape (a sun with stripes cut out, a moon), a far hill as a thin outline, one solid ground with grass ticks, a few poles. Over half of the screen stays paper.

```lua
function gal_world()                     -- silhouette: a huge simple shape, one ground, nearly all paper
  circfill(140, 30, 20, 7)
  for i = 0, 4 do rectfill(120, 32 + i * 4, 160, 33 + i * 4, 0) end
  for x = 0, 198, 2 do line(x, 52 - sin(x / 190) * 10, x + 2, 52 - sin((x + 2) / 190) * 10, 7) end
  rectfill(0, 58, 199, 68, 7) line(0, 57, 199, 57, 0)
  for x = 0, 199, 4 do line(x, 58, x + 1, 56, 7) end
  for x = 40, 199, 80 do line(x, 40, x, 57, 7) line(x - 5, 44, x + 5, 44, 7) end
  spr(cat, 60, 40)
end
```

## 10 Night

Fill with ink and draw the light in paper. A cone is a `polyfill` with `dither`, stars are single pixels, the moon is one disc cut by another. In a game, call `invert(true)` once and draw as usual (paper becomes the dark color).

```lua
function gal_night()                     -- night: ink everywhere, draw the light in paper (in a game: invert(true) once)
  rectfill(0, 0, 199, 68, 7)
  for i = 1, 30 do pset((i * 53) % 200, (i * 29) % 40, 0) end
  circfill(170, 16, 9, 0) circfill(174, 13, 8, 7)
  dither(0.5) polyfill({100, 8, 60, 68, 140, 68}, 0) dither()
  spr(cat, 91, 46)
  circfill(100, 8, 3, 0)
end
```

## 11 Interface

A band at the top (a line under it), the score on the left, lives on the right, a box with a double border for words, `textbox` to wrap them, one blinking `▼` for "more". Never a list of buttons: the console shows `-- controls:` itself.

```lua
function gal_ui()                        -- interface: a band, a double-bordered box, one prompt that moves
  line(0, 13, 199, 13, 7)
  print("SCORE 01250", 4, 2, 7) print("♥♥♥", 170, 2, 7)
  rect(10, 22, 189, 64, 7) rect(13, 25, 186, 61, 7)
  textbox("The gate key is in the cave. Take the lamp.", 20, 31, 160, "left", 7)
  if tick % 30 < 20 then print("▼", 176, 50 + (tick % 20 < 10 and 1 or 0), 7) end
end
```

## 12 Title band

The name cut out of a black band in paper (`color(0)`, then `color(7)` again), a subtitle with `text_outline`, the best score, a prompt that blinks 20 frames on and 10 off, and the hero moving on the idle bob.

```lua
function gal_title()                     -- a title cut out of a black band, a moving hero, a blinking prompt
  rectfill(0, 3, 199, 36, 7)
  color(0) text_scaled("LAMP", 14, 6, 3) color(7)
  text_outline("a night shift", 14, 41, 7)
  spr(cat, 150, 40 + flr(sin(tick / 40) + 0.5))
  print("BEST 1250", 14, 56, 7)
  if tick % 30 < 20 then print("Ⓐ start", 100, 56, 7) end
end
```

## 13 Textures from lines

A tile is 64x32 pixels of a few lines. Each loop below steps by a period that divides 64 and 32, so a texture fills any area and repeats with no seam. No dither. Top row: brick, wood, grass. Bottom row: stone, water, floor.

```lua
function tex_brick(x, y)                 -- courses 8 high, bricks 16 wide, every second course shifted by 8
  for k = 0, 3 do
    local yy = y + k * 8
    line(x, yy + 7, x + 63, yy + 7, 7)
    for j = 0, 3 do local xx = x + j * 16 + (k % 2) * 8 line(xx, yy, xx, yy + 6, 7) end
  end
end
function tex_wood(x, y)                  -- planks 8 high, a joint in each plank, grain dashes and a knot
  for k = 0, 3 do
    local yy = y + k * 8
    line(x, yy + 7, x + 63, yy + 7, 7)
    line(x + (k * 37 + 11) % 64, yy, x + (k * 37 + 11) % 64, yy + 6, 7)
    local g = (k * 23) % 40
    line(x + g, yy + 2, x + g + 22, yy + 2, 7) line(x + g + 6, yy + 4, x + g + 14, yy + 4, 7)
  end
  oval(x + 40, y + 10, x + 46, y + 13, 7)
  oval(x + 12, y + 26, x + 18, y + 29, 7)
end
function tex_grass(x, y)                 -- tufts of three blades on an 8 px grid, odd rows shifted by 4
  for k = 0, 3 do
    for j = 0, 7 do
      local xx, yy = x + j * 8 + 2 + (k % 2) * 4, y + k * 8 + 7
      line(xx, yy, xx - 2, yy - 5, 7) line(xx, yy, xx + 2, yy - 5, 7) line(xx, yy, xx, yy - 3, 7)
    end
  end
end
local stone_w = {{20, 12, 16, 16}, {10, 22, 14, 18}, {16, 16, 12, 20}, {24, 8, 18, 14}}   -- each row adds up to 64
function tex_stone(x, y)                 -- rounded blocks of different widths, a speck in some
  for k = 1, 4 do
    local xx = x
    for j = 1, 4 do
      local w = stone_w[k][j]
      rrect(xx, y + (k - 1) * 8, w - 2, 6, 2, 7)
      if (j + k) % 3 == 0 then pset(xx + 3, y + (k - 1) * 8 + 3, 7) end
      xx += w
    end
  end
end
function tex_water(x, y)                 -- dashes in rows, every second row shifted by half a period
  for k = 0, 3 do
    for j = 0, 3 do
      local xx, yy = x + j * 16 + (k % 2) * 8, y + k * 8 + 3
      line(xx, yy, xx + 7, yy, 7) line(xx + 2, yy + 2, xx + 5, yy + 2, 7)
    end
  end
end
function tex_floor(x, y)                 -- 16 px tiles, every second one hatched
  for k = 0, 1 do
    for j = 0, 3 do
      local xx, yy = x + j * 16, y + k * 16
      rect(xx, yy, xx + 14, yy + 14, 7)
      if (j + k) % 2 == 0 then for i = 3, 12, 3 do line(xx + 2, yy + i, xx + 12, yy + i, 7) end end
    end
  end
end
function gal_tiles()                     -- six textures, each 64x32 and seamless
  tex_brick(2, 2) tex_wood(68, 2) tex_grass(134, 2)
  tex_stone(2, 35) tex_water(68, 35) tex_floor(134, 35)
end
```

## 14 Composition

All together: far hill line, a moon outline, one ground, one platform bar, a ring on every actor, and over half of the area empty. Detail sits around the player and the goal.

```lua
function gal_scene()                     -- all rules together: half paper, one ground, a ring on every actor
  for x = 0, 198, 3 do line(x, 40 - sin(x / 160) * 8, x + 3, 40 - sin((x + 3) / 160) * 8, 7) end
  circ(24, 14, 7, 7)
  rectfill(0, 57, 199, 68, 7)
  for x = 0, 199, 12 do line(x, 57, x, 60, 0) end
  rectfill(84, 40, 140, 43, 7) line(84, 44, 140, 44, 0)
  spr(cat, 30, 39) spr(gem, 104, 14 + flr(sin(tick / 30) * 2)) spr(bat, 150, 14 + flr(sin(tick / 20) * 3))
  spr(urchin, 100, 27)
end
```

## 15 Four moods

Change four to eight eye pixels and the same cat is happy, angry, shocked or dead. Do it for the player (hurt, win) and for enemies (they notice you).

```lua
function gal_faces()                     -- one cat, four moods: change the eye pixels only (sprites built once, see The cast)
  for m = 1, 4 do
    spr(cat_moods[m], 6 + (m - 1) * 48, 10)
    print(mood_names[m], 8 + (m - 1) * 48, 52, 7)
  end
end
```

## 16 Type

`font(2)` for titles, `text_scaled` for big numbers, font 0 for everything else, button icons in the text (`Ⓐ`), at most 50 characters per line. Words over a picture get `text_outline`: ink letters with a paper halo read on solid ink and on paper alike, and across the edge between them. Keep the picture behind them to big shapes or a loose grid; a fine pattern (a line every 2 px) still swallows the letters.

```lua
function gal_type()                      -- type: a big face for titles, 6x10 for the rest, an outline over ink
  font(2) print("TITLE 8x16", 6, 3, 7) font(0)
  text_scaled("12500", 116, 3, 2)
  print("small text 6x10, 66 per line", 6, 24, 7)
  rectfill(0, 36, 96, 45, 7)                               -- words that cross from ink to paper
  for x = 104, 196, 6 do for y = 36, 54, 6 do pset(x, y, 7) end end   -- and over a loose grid of dots
  text_outline("outline on ink", 8, 41, 7)
  text_outline("on a grid", 118, 41, 7)
  print("Ⓐ jump   Ⓑ shoot   ♥ ★ ▲ ▼ ◄ ►", 6, 58, 7)
end
```

## 17 Portrait for dialog

A face of 48x56 pixels in a frame, a name plate cut out of an ink band, a box with a double border, `textbox` for the words, the mouth opening and closing while text is shown. Paper face, ink hat and beard (hatched, not dithered), two dots for eyes: five shapes are a person. Change the hat and the beard for the next character, keep the layout.

```lua
function portrait(x, y, talk)            -- 48x56: hat, face, eyes, nose, beard; talk = 0 or 1 opens the mouth
  rectfill(x, y, x + 47, y + 55, 0) hatch(x + 1, y + 1, x + 46, y + 54, 4)
  ovalfill(x + 8, y + 12, x + 39, y + 46, 0) oval(x + 8, y + 12, x + 39, y + 46, 7)
  rectfill(x + 7, y + 6, x + 40, y + 17, 7) rectfill(x + 3, y + 17, x + 44, y + 20, 7)       -- cap and brim
  rectfill(x + 15, y + 25, x + 18, y + 28, 7) rectfill(x + 29, y + 25, x + 32, y + 28, 7)    -- eyes
  line(x + 13, y + 22, x + 20, y + 23, 7) line(x + 27, y + 23, x + 34, y + 22, 7)            -- brows
  line(x + 24, y + 27, x + 22, y + 34, 7) line(x + 22, y + 34, x + 26, y + 34, 7)           -- nose
  polyfill({x + 10, y + 34, x + 37, y + 34, x + 33, y + 55, x + 14, y + 55}, 7)               -- beard
  rectfill(x + 19, y + 40, x + 28, y + 41 + talk * 4, 0)                                      -- mouth
end
function gal_portrait()                  -- a dialog: face, name plate, wrapped words, a prompt that bobs
  rect(2, 2, 55, 62, 7) portrait(5, 5, flr(tick / 8) % 2)
  rectfill(62, 4, 196, 17, 7) color(0) print("OLD KEEPER", 68, 6, 0) color(7)
  rect(62, 21, 196, 63, 7) rect(65, 24, 193, 60, 7)
  textbox("The lamp died at midnight. Go up and light it.", 70, 28, 118, "left", 7)
  if tick % 30 < 20 then print("▼", 182, 50 + (tick % 20 < 10 and 1 or 0), 7) end
end
```

## 18 Explosion in six frames

Never let a kill just vanish. One function draws frame 1 to 6: a flash, a star, a fireball with a hole, a ring with debris, smoke made of a small dither (the one moving dither allowed, it is short), a few last sparks. Call it with `flr(age / 4) + 1` while `age` counts up; add `shake(4, 8)`, `flash(3)` and `sfx("explosion")` for a big one, `emit("sparks", x, y, 12)` for the small stuff. When the blast needs no picture of its own, `emit("explosion", x, y)` is enough and this function is not needed.

```lua
function boom(x, y, k, s)                -- frame k = 1..6 of an explosion centered on x, y, s = size
  s = s or 1
  if k == 1 then
    circfill(x, y, 4 * s, 7)
  elseif k == 2 then
    local p = {}
    for i = 0, 15 do local r = (i % 2 == 0 and 15 or 6) * s add(p, x + cos(i / 16) * r) add(p, y + sin(i / 16) * r) end
    polyfill(p, 7) circfill(x, y, 3 * s, 0)
  elseif k == 3 then
    circfill(x, y, 13 * s, 7) circfill(x, y, 6 * s, 0)
    for i = 0, 7 do rectfill(x + cos(i / 8) * 19 * s, y + sin(i / 8) * 19 * s, x + cos(i / 8) * 19 * s + 1, y + sin(i / 8) * 19 * s + 1, 7) end
  elseif k == 4 then
    circ(x, y, 15 * s, 7) circ(x, y, 14 * s, 7)
    for i = 0, 7 do line(x + cos(i / 8 + 0.06) * 18 * s, y + sin(i / 8 + 0.06) * 18 * s, x + cos(i / 8 + 0.06) * 23 * s, y + sin(i / 8 + 0.06) * 23 * s, 7) end
    dither(0.5) circfill(x, y, 9 * s, 7) dither()
  elseif k == 5 then
    dither(0.5) circfill(x, y, 14 * s, 7) dither(0.25) circfill(x + 3 * s, y - 4 * s, 9 * s, 7) dither()
    for i = 0, 5 do pset(x + cos(i / 6 + 0.1) * 21 * s, y + sin(i / 6 + 0.1) * 21 * s, 7) end
  elseif k == 6 then
    dither(0.25) circfill(x, y - 3 * s, 11 * s, 7) dither()
    for i = 0, 3 do pset(x + cos(i / 4 + 0.2) * 24 * s, y + sin(i / 4 + 0.2) * 24 * s, 7) end
  end
end
function gal_boom()                      -- the six frames in a row, and one that loops with a counter
  for k = 1, 6 do boom(17 + (k - 1) * 33, 22, k, 0.65) print(k, 14 + (k - 1) * 33, 1, 7) end
  boom(34, 50, flr(tick % 24 / 4) + 1, 0.8)
  print("boom(x, y, k, size)", 62, 40, 7) print("k = flr(age / 4) + 1", 62, 50, 7) print("+ shake(4,8) flash(3)", 62, 60, 7)
end
```
