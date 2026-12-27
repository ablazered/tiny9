# Tiny9 console: advanced (sheets, maps, data())

For big ports and tile games. The core rules are in ai.md; the same API names apply. Examples to copy: `examples/lua-example/main.lua` (a complete game in one Lua file), `examples/c-example/main.c` (the same shape in C, with a data cart for a user's file: for C authors and for emulator and layer authors), `examples/api-tour` (many engine features, each on its own page, with the code that draws it printed under it).

**Sheets and maps** (tile graphics, big pictures in C memory; PICO-8 names). A sheet is a 1-bit picture: pixel value 0 clear (transparent), 1 opaque paper, 7 ink (`sget(x, y)` returns it; `sset(x, y, c)`: 0 clear, 1 paper, any other color ink). Default sheet 0 is 128 x 128 with 8 x 8 tiles; tile n is at column `n % 16`, row `n // 16`. `spr(n, x, y, [w, h], [flip_x], [flip_y])` (w, h in tiles), `sspr(sx, sy, sw, sh, x, y, [dw, dh], [flip_x], [flip_y])` (stretched, nearest pixel), `map(cx, cy, x, y, [cw, ch], [layer])` (default size: the rest of the map; cell 0 is not drawn; `layer` is a flag mask: only tiles whose flags include all its bits), `mget(x, y)`, `mset(x, y, n)` (n up to 65535, the map is 128 x 32 cells, `map_size(w, h)` changes it and clears it), `fget(n, [bit])`, `fset(n, bit, on)` or `fset(n, byte)`, `palt(c, on)` (0 is transparent by default; `palt()` resets; `palt(bits)` as in PICO-8), `tline(x0, y0, x1, y1, mx, my, [mdx, mdy], [layers])` (a textured line sampled from the map, positions in tiles, default step 0.125; `tline(16)` switches to pixels). Camera and clip apply to all of them.
Extras: `sheet(i, [w, h], [tw, th])` selects sheet i (0..3) or makes it blank with that size and tile size, `sheet(i, bytes, w, h, [tw, th])` loads it from a string, `array` or `data()` blob (1 bit per pixel, rows padded to bytes, left pixel in the top bit; optionally followed by a second plane of the same size: the mask, 1 = opaque); `mapsel(i)` selects map 0..3, `mapload(i, bytes, w, h)` loads 16-bit little-endian cells; `animtile(n, m)` makes `map` draw tile n as tile m (`animtile(n)` undoes it); `sheetop(op, sx, sy, w, h, dx, dy, [src_sheet])` combines a rectangle into the current sheet (`"and" "or" "andnot" "xor" "copy"`, like a BitBlt), `scount(x, y, w, h)` counts the ink pixels of a rectangle. A sheet is at most 4096 x 4096 and 1,048,576 pixels, a map at most 524,288 cells, at most 65,536 tiles per sheet. Prefer one `map` or `sspr` call to a loop of `spr` or `pset`.
**Many scaled sprites at once**: `sprlist(list, n)` draws the first n records of an `array(11 * count, "f32")` in order, back to front, each as an `sspr` (dither, `fillp`, `drawmode`, `palt`, camera and `clip` apply). A record is 11 numbers, field k of record j is `list[11 * j + k]`: 0 sheet (negative: the current one), 1 flags (1 flip x, 2 flip y, 4 cut below clip_y, 8 cut above it), 2 sx, 3 sy, 4 sw, 5 sh (the source, rounded to the nearest pixel, sw and sh at least 1; a fractional sh is a source cut short), 6 dx, 7 dy, 8 dw, 9 dh (the destination box in world pixels, floats: the pixels whose centers lie in the box are drawn), 10 clip_y (used with flag 4 or 8: the part of the box below, or above, that world row is cut off together with the same share of the source rows, and a box wholly cut is skipped: sprites behind a hill crest). Fill the array in `_update` or `_draw` with plain stores (`a[b + 6] = x`); a field you never write stays 0, so constant fields (flags) can be set once at the start. Use it for roadside sprites, enemy and bullet pools, particles from a sheet: 1000 records cost far less than 1000 `sspr` calls (a Lua call with ten arguments each).
More sheet functions: `sheetop("fill", x, y, w, h, [v])` fills a rectangle with `v` (0 clear, 1 paper, anything else ink; ink by default); `sheetpack([x, y, w, h])` returns a rectangle (all of the sheet by default) as the string `sheet(i, bytes, w, h)` loads (ink plane, then mask plane); `sheetedge(v)` makes `sget` outside the current sheet give `v` (a level that is solid outside); `fsetr(first, last, byte)` sets the flags of a range of tiles, `fset(n, bytes, [offset], [count])` sets the flags of tiles n, n+1, ... from a string (not a number), `array()` or `data()` blob; the loaders take a byte offset into a blob that holds several things: `sheet(i, src, w, h, [tw, th], [offset])`, `mapload(i, src, w, h, [offset])`, `array(n, kind, src, [offset])`. `mapmask(m)` makes `map` draw tile `cell & m` (flags in the high bits of the 16-bit cell; `mget` still gives the whole cell; `mapmask()` all bits), `mapwrap(x, [y])` makes the current map a ring in x (and y) for `map`, `mget`, `mset`, `mapmove` (a map that scrolls sideways for ever).
`mapmove(x, y, w, h, dx, dy, [bit], [oneway])` moves the box x, y, w, h by dx, dy (fractions are kept) against the map cells whose tile has flag `bit` (0..7, as `fget(n, bit)`; default 0) and returns `x, y, hx, hy`: the new position and the direction that stopped it on each axis (-1, 0, 1). x moves first, then y; `hy == 1` means it is standing on something (move down every update, as gravity does). A cell outside a map that is not a ring is not solid. Map pixels are `cell * tile size`; it uses the current sheet's tile size and the current map.
**Drawing into a sheet**: `target(i)` sends everything drawn (shapes, text, `spr`, `map`, `rspr`) into sheet i (it must exist: `sheet(i, w, h)`) until `target()`; camera and clip start fresh on the sheet and `width()`, `height()` give its size. What is drawn is opaque (paper too: color 0 on a target sheet leaves paper, `drawmode("paper")` too); `cls(0)` there clears to transparent, `cls(7)` makes it all ink. Do not draw a sheet into itself. A target left on at the end of `_draw` ends there. `grab(i, dx, dy, sx, sy, w, h)` copies the screen rectangle (or the target's) at sx, sy into sheet i at dx, dy, all opaque: a background drawn once and shown by one `spr`/`sspr` call (`cls`, draw, `grab`, then `cls` and draw the scene), minimaps, fog layers.
**Letters and timers**: `print(s, x, y, c, "center")` or `"right"` places every line of `s` around or before `x`: do not write a helper for it. `texticons()` draws `Ⓐ Ⓑ Ⓧ Ⓨ` and arrows inside any text as the wide button icons. `textstep(px)` is the advance of every glyph in px, up to 32 (the glyph itself keeps its size: a 6 px letter at step 5 touches the next one); `text_width`, `print`, `textbox` follow it. `textbox` counts a letter as `text_width` of one letter and breaks only at spaces, `\n` and, when a word is wider than the box, between letters; spaces at a break are dropped. `timer_start(frames, [repeat])`, `timer_next()`, `timer_cancel(h)`, `timer_clear()` are the counting that `after`/`every` are built on: `timer_next()` returns the handle of a timer that ran out (0 when none; once for each run-out); a program that uses `after`/`every` must not poll `timer_next` itself. `rspr` works on `sprite{}` images and sheet tiles (palt applies); the angle is in turns as `sin`/`cos`, the rotation about the center pixel of an odd size or the corner point of four pixels of an even one, so that angle 0 and scale 1 draw exactly what `spr(img, x - w // 2, y - h // 2)` draws.

**Your own font, programs of several files, timers, integer wrapping**
- `font_sheet(i, first)` makes the glyphs of sheet i the font: character code `cp` is tile `cp - first` of the sheet (tiles count row by row), its ink pixels are the glyph, the tile size is the cell (at most 8 wide and 32 high; `sheet(i, w, h, tw, th)` sets it). It selects the font: `font()` is 3 until `font(0..2)`; `font(3)` selects it again. Codes outside the tiles draw blank. `print`, `text_width`, `textbox`, `textstep` follow it. The engine ships no game fonts: the sheet comes from your `sheet(i, bytes, w, h, tw, th)` data. Example: a 96-tile sheet of 6x8 tiles drawn from ASCII 32 is `font_sheet(1, 32)`.
- `transition_cover(kind, frames, [f])` covers the screen in `frames` updates and keeps it covered (`transitioning()` stays true; `f()` runs once, in the update where it is covered); `transition_uncover(kind, frames)` starts covered and uncovers. Use them for fade out, a loading screen or a text on black, fade in. `transition(...)` is both halves in one call.
- `every(p, f)` with `p` below 1 or not a whole number counts p as a fraction of an update, so a period in time works: `every(60 / 100, f)` calls f 100 times a second at 60 updates a second, `every(0.6, f)` 5 times in 3 updates; it calls f 0 to 4 times per update, once per p updates on average (no drift; more than 4 passes behind are dropped). The handle it returns works with `cancel(h)`. A whole number counts exact updates.
- `u8(x)`, `u16(x)`, `i8(x)`, `i16(x)` wrap a whole number (a fraction is floored) to 8 or 16 bits, unsigned or two's complement signed: `u8(x + 1)` is `(x + 1) & 255`, `i8(200)` is -56. Use them after every store into a byte or word you simulate (registers, counters from a C game). `&`, `|`, `~`, `<<`, `>>` work on whole numbers: `x & 255`, `x & 0xFFFF`; Lua integers do not wrap by themselves.
- `btnp(i, delay, rate)` is true on the update the button goes down, then after `delay` updates while it is held, then every `rate` updates (`rate` under 1 counts as 1): menus and cursors (`btnp(BTN_DOWN, 12, 3)`). `btnp(i)` is the same with 15 and 4 at 30 fps (twice as many frames at 60). A `delay` of 0 or less (write -1) means the press alone, with no repeat; the second argument is the delay, not a PICO-8 player number. `btnr(i)` is true on the update the button is released. In a WASM program `btnp(i, delay, rate)` always takes all three.
- Files of one program (carts packed by `engine/tools/pack.py --module NAME=FILE`, or `--module-dir DIR`): `require("name")` runs the part `name` once and returns what it returns (true if nothing); a part may require other parts; a name the cart does not have returns an empty table with a note. Nothing outside the cart is read. Parts are stored in the cart as blobs `name.lua`, outside the Lua heap until run; the main file is the cart's code. `tiny9 run` takes one file, so write a new game as one file.
- When a program defines a global with the name of an engine function (`function clamp()`, `lerp = ...`, `count`, `rect`), the engine notes it once ("the program replaced X(), which is a Tiny9 function; its own version runs"). Nothing breaks: your version is used. Rename it if that was not intended.
- A sound with a frequency above 11 000 Hz (just under the Nyquist limit of the 22 050 Hz output) is played at 11 000 Hz: no aliasing, the pitch stops there. `freq` and `hz` fields follow the same rule.

**A character grid (terminal, roguelike, text game) without a grid API.** There is no cell-grid text mode; the recipe is about 20 lines. Keep each row as a string, change rows with `sub`, never `cls()`; the screen is not cleared for you (ai.md), so redraw only the rows that differ from what was drawn:
```lua
local COLS, ROWS, CW, CH = 66, 24, 6, 10        -- 400x240 with the 6x10 font
local rows, shown = {}, {}
for y = 1, ROWS do rows[y] = string.rep(" ", COLS) shown[y] = "" end
function put(x, y, s)                           -- s into row y at column x (ASCII; use a table of cells for Cyrillic)
  local r = rows[y]
  rows[y] = sub(r, 1, x - 1) .. s .. sub(r, x + #s)
end
function _draw()
  for y = 1, ROWS do
    if rows[y] ~= shown[y] then                 -- one comparison per row, then one clear and one print per changed row
      rectfill(0, (y - 1) * CH, COLS * CW - 1, y * CH - 1, 0)
      if rows[y] ~= string.rep(" ", COLS) then print(rows[y], 0, (y - 1) * CH, 7) end   -- an empty row costs no print
      shown[y] = rows[y]
    end
  end
end
```
A game that changes a few cells per frame redraws a few rows: 24 rows of 66 letters cost nothing when nothing changed. Count non-empty cells per row (`rows[y]:gsub(" ", "")`) only if you need the number; the comparison above is cheaper.

**What text costs on the chip** (ESP32-S3, board numbers): `print` takes 7.8 us a call and 3.1 us for a 6x10 letter (3.8 us for 8x16). Turning a number into text is the slow part of a HUD: an integer costs 4.8 us a digit (`tostring(1234)`, `"v" .. n`), a float 17 to 36 us (`"v" .. 12.25`), and `string.format` 12 us a call plus 10 us for each `%d` and 43 us for each `%f`, `%g` or `%e` (software doubles). A HUD that formats 40 numbers every frame spends 1 to 2 ms on it: keep the text of a value that did not change.

**Column rendering: `terrain`, `planet`, `sprite_outline`** (engine/core/gfx_cols.c; the short form is in ai.md). One world, one camera, one sun, two renderers: `terrain` for the ground near the craft (exact geometry of a grid of cells, curvature drop, the horizon at `sqrt(2*R*height)`), `planet` for the whole body from far (a ray per pixel against the sphere). Both read one `cam = array(CAM_FIELDS, "f32")` (41 floats; fields you do not set stay 0). **Every field has one name, a global constant that is its index** (`cam[CAM_FOCAL] = 250`; WASM: the enum of `tc_api.h`), in the order below from 0; the one unused float is the last. **The camera record is how this API grows:** a record shorter than 41 floats reads as zeros, a longer one is cut, and a field added later is a new float at the end whose 0 selects the default behavior, so no call changes its arguments. (The arrays of gridview guard themselves the same way: a panel record has a flags float that must be 0 and a portal record a format float that must be 18, so a record of another format is refused, not misread.) Index: name: meaning.
- `CAM_EX`, `CAM_EZ`: camera in cells (east, north) in the grid; `CAM_CELL`: meters per cell; `CAM_H`: camera height above the datum, m (absolute: not above the floor of the camera's cell); `CAM_YAW_S`, `CAM_YAW_C`: sine and cosine of the heading, clockwise from north (forward = east `CAM_YAW_S`, north `CAM_YAW_C`); `CAM_TILT_S`, `CAM_TILT_C`: sine and cosine of the downward tilt (for a level camera `CAM_TILT_C` is 1); `CAM_FOCAL` (px), `CAM_CX`, `CAM_CY`: pinhole, in absolute screen pixels; `CAM_R`: body radius, m (0 = flat; the ground drops `d*d/(2R)`); `CAM_T0`: first distance, m; `CAM_STEP`: shortest step, m; `CAM_REL`: longest step as a share of the distance; `CAM_SUN_E`, `CAM_SUN_N`, `CAM_SUN_U`: direction to the sun in the grid frame; `CAM_TMAX`: maximum distance, m; `CAM_CW`: column width, px (1 = every column; 4 draws a quarter of the work, blocky); `CAM_DTEX`: meters per detail texel, `CAM_DAMP`: detail strength in shades; `CAM_NIGHT`: a 4x4 pattern for what the sun does not light (terrain) or a ray cannot show (gridview); negative: off; `CAM_FLAGS`: `COL_RIDGE` 1 ridge line, `COL_HAZE` 2 haze, `COL_NEAREST` 4 nearest cell instead of bilinear, `COL_REFINE` 8 planet height refinement, `COL_EDGES` 16 gridview edge lines, `COL_FLAT` 32 gridview flat floors and ceilings, `COL_SOLID` 64 the ground of `terrain` hides `draw3` models; `CAM_HAZE0`, `CAM_HAZEN`: haze starts at that distance and the ink is gone `CAM_HAZEN` meters later; `CAM_LAT`, `CAM_LON`, `CAM_AZ`: planet: latitude and longitude of the point under the camera and the angle of the grid's north from true north (clockwise), all three in radians (the only angles in radians in the API, every other angle is in turns); `CAM_BLOCK`: planet: pixels per ray; `CAM_HSCALE`, `CAM_HOFF`: planet: meters = `CAM_HOFF + CAM_HSCALE * level`; `CAM_GW`, `CAM_GH`: planet: size of the global grids; `CAM_YSTEP`: the march steps so that samples lie that many screen rows apart (1 = exact, 2 = half the work; 0 = steps of `CAM_STEP` and `CAM_REL` only); `CAM_RECURSE`: gridview: how many portals a ray may pass in a row, 0..8; `CAM_TEXMAT`, `CAM_TEXW`, `CAM_TEXH`, `CAM_TEXS`: gridview: wall bitmaps (below).
- **What a 0 does, call by call** (every field you leave out is 0; some zeros differ between the calls). `CAM_TMAX`: terrain: the horizon when `CAM_R` > 0, else 1.5 grid widths; gridview: 10 000 m. `CAM_T0`: gridview: 0.05 m (a smaller value is raised to it). `CAM_CW`: terrain and gridview: the call chooses (gridview with a `seen` array: 1). `CAM_DTEX`: terrain: no detail texture; gridview: 0.25 m. `CAM_NIGHT`: 0 is the pattern `0x0000`, all ink, in both calls; negative switches it off, and off differs: terrain then uses the material's darkest shade where the sun does not light, gridview paints paper where a ray cannot show anything (recursion limit, the end of the grid, `CAM_TMAX`). `CAM_TILT_C`: gridview refuses 0 (it needs more than 0.05). `CAM_RECURSE`: 0: a portal is drawn as the fill pattern. `CAM_TEXMAT`: 0: no bitmaps; `CAM_TEXS`: 0: `CAM_CELL / CAM_TEXW`. `CAM_FOCAL` and `CAM_CELL` must be above 0 in every call.
- `terrain(h, p, n, pats, cam, [detail, m])`: for each screen column (inside `clip`, camera ignored) the vertical plane of that column is marched front to back from `CAM_T0` with steps that move the picture by `ystep` rows (at least `step` m, at most `rel * t` m); a sample above the highest row drawn so far fills the rows down to it with the pattern of its material and shade, and every row takes the nearest sample. Heights are bilinear. `h` is `array(n*n, "f32")` in m, row = north, column = east (cell 0, 0 south-west), `p` is `array(n*n, "u8")` with material ids 1..k (0 counts as 1), `pats` is `array(4*k, "u16")`, material j owns entries `4*(j-1)..4*(j-1)+3`, shade 0 (lit) to 3, `fillp` meaning (a 1 bit leaves paper). Shade = `floor((1 - lit) * 4 + bias)` where lit is the sun against the surface normal (cell slope minus the curvature tilt) and bias comes from the optional `detail` `array(m*m, "u8")` sampled at the world hit point, `((texel/255 - 0.5) * 2 * damp)`: the texture stays on the ground when the camera moves, which a screen pattern cannot do. The ground ends at the edge of the grid; a column takes at most 4096 samples and a step is never shorter than 5 cm. The light is one value a cell (the bilinear height's gradient at the cell center against the sun, less the curvature tilt there), so a cell is one shade except for the detail texture. `CAM_CW` 0 lets the call choose the width (1..8) so that the call stays within 36 ms of the chip model (two cores of the S3 give finer columns for the same time; the choice widens at once, narrows only with a quarter of the budget to spare, and is forgotten after a frame without a call); a width written in `CAM_CW` is used as it is. A column's top row and depth are kept for `terrain_top(x)` (row, 32767 = none) and `terrain_dist(x)` (m, -1 = none); they last until the next `cls`. A sprite behind a hill: `top = terrain_top(x_center)`, and when `terrain_dist(x_center)` is nearer than the sprite's depth, `sprlist` flag 4 with `clip_y = top`.
- Cost on the chip model (units of 4 ns, measured on an ESP32-S3 N16R8 board, `engine/core/gfx_cost.h`): 2350 units per column, 580 per sample of the march (shared by the `CAM_CW` columns of a block), 13 per row drawn and 8 rows more per vertical run. 400 columns of 64 samples over a 256 x 256 height map take 84, 45 and 24 ms on one core at `CAM_CW` 1, 2 and 4 (48, 26 and 14 ms on the two cores of the S3, measured on the board, the same figures as in the costs of the grid section); `cam[CAM_CW]` 0 takes the narrowest width that fits 36 ms. `ystep` 2 halves the sample count and moves a slice edge by up to one row more. A distant ridge needs `CAM_REL` of 0.02 or less to keep its top row within 3 px between frames.
- `planet(heights, surface, pats, cam)`: for every pixel (or `CAM_BLOCK` x `CAM_BLOCK` square) the ray through the camera against the sphere of radius `R` whose center lies `R + camh` below the camera along the local up; flag 8 repeats the hit on the radius `R + height` of the first hit (mountains at the limb). The hit's latitude and longitude come from the local frame (`CAM_LAT`, `CAM_LON`, `CAM_AZ`), `heights` and `surface` are `array(gw*gh, "u8")` with rows from the south pole (`lat = -90 + 180 * (row + 0.5) / gh` degrees) and columns from longitude -180, cell lookup is the nearest cell. Light, shade and pattern are the same functions as `terrain`'s, so the two pictures of one world agree: at 3000 m and 2000 m above a 60 km body they differ in 0.4 to 0.6 % of the pixels (engine/tests/test_planet.c). Pixels at or below the top of the ground `terrain` drew in this frame are left alone, so call `terrain` first and `planet` second for the part of the sphere beyond the grid; call only `planet` from high up. On the board the full disc costs 316 ms at 1 px per ray, 82 ms at 2 px, 22 ms at 4 px on one core (178, 47 and 12.6 ms on two) (a ray costs about 3.3 us plus the block write): `CAM_BLOCK` 0 lets the call choose 1, 2, 4 or 8 so that the call stays within 23 ms of the chip model (same hysteresis as `terrain`'s `CAM_CW`), a still can ask for 1. The light is `(g . sun) * f - c` with `f` and `c` per cell (slopes at the cell center).
- `cam_project(cam, gx, gz, h)` returns `sx, sy, depth` of a ground point (cells, cells, meters above the datum; `nil` behind the camera): the same projection the renderers use, so craft, buildings and runway lights scale and sit with the ground.
- `screen(w, h, [border])`: a logical screen smaller than the display, centered at the largest whole scale. It returns 0, or fails when the size does not fit the display (an error in Lua, -1 in WASM, nothing changes), so read `width()` and `height()` first. `border` (optional) fills the margin around a screen smaller than the display: a color 0..15 (mapped to ink or paper by brightness, as a fill takes it) or a 16-bit `fillp` pattern 16..65535 (a 1 bit is paper); default 0, paper. The core paints the margin when it presents the frame, so it is in screenshots and the hibernation picture, no drawing call touches it and it does not count in the program's frame cost; a new `screen` call resets it, a value outside 0..65535 returns -1 (an error in Lua). `tiny9 check --sizes` judges empty bands and cut text only inside the logical screen, never in the margin.
- `sprite_outline([on])`: the call runs `spr`, `sspr`, `rspr`, `sprlist` and `blit` four times first, shifted one pixel left, right, up, down, in `drawmode("paper")`, then normally: a ring of paper exactly on the 4 neighbors of the ink. Only in ink mode; the camera, `clip` and `dither` apply; cost is 5 times the pixels. `screen()` turns it off. Not for `map`: a tile map has no outline.
- **What sprites cost** (`spr`, `map`, `blit`, measured on an ESP32-S3): 0.16 us a row and 0.32 us for each screen byte (8 pixels, from a multiple of 8) that the row reaches. A full screen of 16x16 tiles is 5.7 ms with x at a multiple of 8 and 7.6 ms elsewhere, 8x8 tiles 8.8 and 12.6 ms. `drawmode("paper")`, `"xor"`, `dither` and a `target` sheet make it about 1.5 times as much, a picture mirrored left to right (`flip_x`) up to 2 times, and `blit` with a rotation takes 0.3 us a pixel. For a whole screen of white on black do not draw the map in `"paper"`: turn the bits of the sheet over once, when it is loaded (ink and paper swapped, all pixels opaque), and draw it in ink.
- `blit_pal`: the part in the clip costs the `blit` price plus the conversion of the mode in force: tones 70 ns, threshold 50, Bayer 66, Atkinson 210 a pixel (measured on an ESP32-S3), so a 160 x 144 picture takes 1.5 ms in tones and 6 ms in Atkinson, a 320 x 200 one 4 and 16 ms. The engine keeps the luminance of each entry of the last palette and finds it again by a hash of the palette's bytes, so a palette that does not change costs one pass over its bytes a call. `sprite_outline` does not apply to it. Atkinson diffuses the error over the part inside the clip, rows from the top, so it changes when the picture moves.
- Walls on a grid: see "Grid walls and portals" below (`gridview`).

**Grid walls and portals: `gridview`, `gridspr`, `grid_ray`, `portal_transform`, `grid_project`** (engine/core/gfx_grid*.c, grid.c). Rooms on a cell grid seen through the same `cam` as `terrain` (field names as above; used here: `CAM_EX`, `CAM_EZ`, `CAM_CELL`, `CAM_H`, yaw, `CAM_FOCAL`, `CAM_CX`, `CAM_CY`, `CAM_CW` (a width written there is used as it is; 0 lets the call choose 1, 2, 4 or 8 from the last frame's whole chip cost, including your own Lua, sprites and masks: it widens at once when the frame was over 60 % of its period (as predicted from the last frame) and narrows only when the narrower width is predicted to stay under 45 %; the first frame, and the first after a frame without a call, use 4; with a `seen` array the call always draws at 1; the two margins (60 % and 45 %) are fixed numbers, and the prediction assumes the call's cost scales with 1 / width, which fixed per-column and per-cell parts do not), sun `CAM_SUN_E`, `CAM_SUN_N`, `CAM_SUN_U`, `CAM_T0` near distance, `CAM_TMAX`, `CAM_DTEX` m per texel of the world-anchored pattern (default 0.25), `CAM_NIGHT` = the 4x4 fill pattern for what a ray cannot show (recursion limit, leaving the grid; negative = paper), `CAM_RECURSE` = how many portals a ray may pass, 0..8; wall bitmaps and the plain fill: `CAM_TEXMAT`, `CAM_TEXW`, `CAM_TEXH`, `CAM_TEXS` and `COL_FLAT` below). gridview writes ink and paper straight into the screen: `camera()` does not move it, `CAM_CX` and `CAM_CY` are absolute pixels, `clip()` applies, and `drawmode`, `dither` and `fillp` do not (a HUD drawn afterwards is drawn as usual).
- **Conventions** (one list for every grid call). The row index is north: cell (x, z) is `cells[z * w + x]`, row 0 is the south edge, and a level written as text lines top to bottom is flipped (`z = h - 1 - line`; in a 64 x 64 level the tile (x, y) of the text is cell (x, 63 - y)). A cell spans `[c, c + 1)` in both axes: a camera at 2.5 is in cell 2, the middle of cell (2, 4) is (2.5, 4.5), and a position of exactly 3.0 is in cell 3. The heading `(CAM_YAW_S, CAM_YAW_C)` = (sin, cos) of an angle clockwise from north, forward = (east, north); `rspr` turns counter-clockwise, so an angle taken from a sprite's rotation has the opposite sign here (a heading `a` in turns, counter-clockwise from north, with the engine's `sin` and `cos`, which take turns and have the sign of PICO-8's `sin`: `cam[CAM_YAW_S] = sin(a)`, `cam[CAM_YAW_C] = cos(a)`. With the usual radian sine the same heading is `-math.sin(r)` and `math.cos(r)`). `cam[CAM_H]` is the eye's absolute height above the datum, not above the floor under it. `dx`, `dz` of `grid_ray` are cells per unit of the ray's parameter, `dh` meters per unit: with 1 m cells they are the same unit, with `CAM_CELL` = K meters a ray that rises at 45 degrees has `dh = K * sqrt(dx*dx + dz*dz)`; `maxs` is in the same parameter. The shade of a pattern wall, floor and ceiling is the sun against the face; a wall drawn from a bitmap ignores the sun (give a face another bitmap to darken it). A panel's `axis` is the axis of its normal.
- **Pitch is a shear** (`CAM_TILT_S`/`CAM_TILT_C`): the horizon moves to `CAM_CY - CAM_FOCAL*tan(tilt)`, walls stay vertical in every column. Exact for a level camera and a lens shift for a tilted one (below 2 px from a true tilt up to 15 degrees at focal 220); no roll. `grid_project` uses the same shear. A tilt of 87 degrees or more is refused.
- Data: `cells` `array(w*h*2,"f32")` floor and ceiling in m per cell (ceiling <= floor: solid; row = north, column = east, the grid's cell (0,0) is south-west like `terrain`; the height is `h = #cells // (2 * w)`, so the array must hold exactly `w*h*2` floats and `mats` exactly `w*h*6` bytes, else the call is refused; at most 1024 x 1024), `mats` `array(w*h*6,"u8")` material 1..k per face in the order E(+x) N(+z) W S floor ceiling, `pats` as `terrain` (4 shades per material). A wall seen from cell A into B has B's face material (the face that points at A); steps, ledges, pits, platforms and windows are just neighboring heights. Per column the ray walks the cells (DDA) and paints bottom plane, top plane, lower wall, upper wall front to back; every pixel is painted once. Wall pixels take the texel `(u, height)` and floors and ceilings `(x, z)` in world meters, so the textures stay on the world. The shade is the sun against the face normal.
- **Wall bitmaps, panels, flat floors, the cells seen** (a Wolfenstein-style view): `gridview(cells, mats, w, pats, portals, cam, [tex], [panels], [seen])`, the three last arrays optional (nil; WASM: a valid pointer with length 0), and the camera fields `CAM_TEXMAT`, `CAM_TEXW`, `CAM_TEXH`, `CAM_TEXS` and the flag `COL_FLAT` (in `cam[CAM_FLAGS]`).
  - **Bitmaps.** `tex` `array(n,"u8")`: bitmaps of `CAM_TEXW` x `CAM_TEXH` texels (1..256), one after the other; a bitmap is `CAM_TEXW` columns of `ceil(CAM_TEXH / 8)` bytes, the top row the most significant bit of the column's first byte, 1 = ink (the layout of a column-major wall page; a Lua program with a sheet makes it with `sheetcols(tex, byte_offset, sx, sy, w, h)`, which writes one rectangle of the current sheet). A wall whose material id `m` (from `mats`) is `>= CAM_TEXMAT` draws bitmap `m - CAM_TEXMAT` (a bigger id: the last bitmap; `CAM_TEXMAT` 0 = no bitmaps; the `pats` of such a material are not read, and floors and ceilings always use `pats`). The bitmap repeats and is fixed to the world: column `floor(u / texs) mod CAM_TEXW`, row `floor(h / texs) mod CAM_TEXH` counted from the top of its period, `u` the meters along the face from the world's origin and `h` the height in meters; `texs` = `CAM_TEXS`, or `CAM_CELL / CAM_TEXW` when 0 (a bitmap one cell wide: 64 x 64 bitmaps on 1 m cells are 1/64). The faces N and W are mirrored so that a picture reads the same from every side. Shade a face by giving it another bitmap (a darker copy): `mats` has one id a face. A wall seen through a wall <-> floor/ceiling pair is drawn with the pattern of its material (`pats` clamps), not the bitmap. A wall drawn from a bitmap ignores the sun.
  - **Panels.** `panels` `array(8*n,"f32")`, at most 512, one a cell, a record `[cx, cz, axis, offset, slide, mat_lo, mat_hi, flags]` (`flags` is 0: any other value is refused, so a later version can give it a meaning without changing a record's length): a wall as thin as a line in the open cell (cx, cz), from its floor to its ceiling. `axis` is the axis of the panel's normal: 0: the plane `x = cx + offset` (rays going east or west meet it), 1: the plane `z = cz + offset`; `offset` 0..1 across the cell (0.5 = a door in the middle of its cell). The panel covers the cell's width along its plane from `slide` to `1 + slide` (`slide` -1..1): 0 closed, 0.5 half open, 1 gone, negative slides the other way; its picture slides with it, so a door's bitmap moves aside as it opens. `mat_lo` is the material (ids as in `mats`, bitmap or pattern) of the face rays traveling toward higher x (axis 0) or z (axis 1) meet, `mat_hi` of the other. A push wall is the same record: the cell is open, the panel stands at `offset` 1/64, 2/64 ... as the block moves (a block that has moved into the next cell is a panel there). A panel stops the column (`terrain_dist`, `terrain_top` and sprites cut by `gridspr` see it) and a `grid_ray` that is given the same `panels` stops at it: it returns the face the ray meets (`GRID_W` or `GRID_S` for a ray going toward higher x or z, `GRID_E`, `GRID_N` otherwise), the panel's cell as `cx, cz`, `u` in cells from the panel's own start (the picture's column: it slides with `slide`), and the distance to the plane; a ray that passes the uncovered part of the cell goes on. Without `panels` (nil) the ray does not see them. Whether a door is open enough to walk through is still the game's state (`slide`): the ray only reports the geometry it was given.
  - **COL_FLAT** (`cam[CAM_FLAGS]` + `COL_FLAT`, 32): floors and ceilings are the 4x4 pattern of their material fixed to the screen (pixel x, y reads texel `x & 3, y & 3`), a byte write a row, no world texture and no division a row: a floor row of a block costs 21 units instead of 200 plus 34 a pixel. Wall <-> floor/ceiling pair regions keep the world's pattern.
  - **seen** `array(w*h,"u8")`: set to 1 in every cell a column ray entered: the camera's cell, the cells passed (also through portals) and the cell of the wall or panel that stopped the ray. The call never clears it (`seen:fill(0)` before). One ray a block of `CAM_CW` columns, so use `CAM_CW` 1 when enemies wake by it (with `seen` given, `CAM_CW` 0 draws at 1 too: the cells are exact and the picture is the width-1 picture, not the call's own choice); rays that a wall <-> floor/ceiling pair casts a pixel at a time do not mark. An enemy is in view when `seen[its cell] ~= 0`.
  - Example (106 bitmaps of 64 x 64 texels, 64 x 64 cells of 1 m, a ceiling at 1 m, eye 0.5 m, each "page" is one wall bitmap, numbered from 0, a wall's material id is its page + 1, `DOORPAGE` is the door's page, the doors as panels):
```
tex   = array(106 * 512, "u8", table.concat(pages))          -- pages[i] = 64 columns x 8 bytes, row 0 = the most significant bit
cam[CAM_TEXMAT], cam[CAM_TEXW], cam[CAM_TEXH] = 1, 64, 64    -- texmat 1: every wall id is a page; texw, texh; texs 0 = 1/64 m
cam[CAM_FLAGS] = COL_FLAT                                     -- flat floor and ceiling (pats[floor id] and pats[ceiling id] are their screen patterns)
panels[i*8 + 0], panels[i*8 + 1] = doorx, doorz               -- door i: the cell, axis 0 for a door in an east-west corridor
panels[i*8 + 2], panels[i*8 + 3], panels[i*8 + 4] = 0, 0.5, slide   -- axis, offset, slide (0 closed, 1 gone)
panels[i*8 + 5], panels[i*8 + 6] = DOORPAGE + 1, DOORPAGE + 1
seen:fill(0); gridview(cells, mats, 64, pats, nil, cam, tex, panels, seen)
```
- **Portals** `portals` `array(18*pairs,"f32")` (at most 32), a pair `[0 ax, 1 az, 2 faceA, 3 bx, 4 bz, 5 faceB, 6 rot, 7 format (always 18, the length of the record: a record of another length or format has something else there and is refused; a panel record has a flags float for the same purpose), 8 cell, 9 oval, 10..13 a0 a1 b0 b1 of end A, 14..17 the same of end B]`: faces 0..3 (E N W S) name the *solid* cell and the face that points at the open cell, 4 = floor and 5 = ceiling name an open cell; `rot` = quarter turns for floor/ceiling pairs; `cell` = meters per cell, needed (and must equal `CAM_CELL`) only for a wall <-> floor/ceiling pair, else 0. Pairs: wall-wall (the walker turns by the difference of the faces), floor-ceiling (a fall that goes on), floor-floor and ceiling-ceiling (the view turns upside down).
  - **The opening of an end** is a box in the face's own coordinates, optionally the ellipse inscribed in it (`oval` 1, both ends). `a` runs across the face (cells from its middle, along `r = u x n`), `b` up a wall (meters, absolute height) or along `u` on a floor or ceiling (cells from the middle of the cell; `u` is east for end A and the image of east for end B of a floor/ceiling pair, and for a wall <-> floor/ceiling pair the azimuth `rot` quarter turns of the floor/ceiling end, 0 = east, 1 = north). Rows (and, on a floor, pixels) outside the opening draw as the wall or floor they are, rays and `grid_ray` hit it there. `a0 = a1` or `b0 = b1` means no limit on that axis (the whole face, -0.5..0.5; a wall end of a mixed pair: the open cell's floor up to `cell` m above it). Example (cell 1 m): an oval one cell wide and 1.75 cells tall on a wall: `-0.5, 0.5, f + 0.3, f + 2.05` (`f` = the open cell's floor) and `oval` 1; the same on a floor, bumped 0.375 cell along `u`: `-0.5, 0.5, -0.5, 1.25` (the part outside the cell is cut by the cell). A box must have `a0 <= a1`, `b0 <= b1`, and an oval wall-wall end needs `b0 < b1`.
  - **The centers of the two openings meet** (the box's middle; a wall end's height center is the middle of `b`): an offset opening such as a bumped floor portal is a box not centered in its cell. For a wall-wall pair the height offset of the motion comes from the same boxes: when both ends give a height range (`b0 < b1`) their height centers meet (the openings need not sit at the same height above their floors), without ranges the floors do (`floor(B) - floor(A)`). One source: there is no separate height field. `portal_transform`, `grid_project`, `grid_ray` and the picture use one transform.
  - **Wall to floor/ceiling pairs** (flings and drops) are a 3D rotation, drawn by a ray per pixel for the screen rows of the opening only (columns elsewhere): the frames of the two ends are `n` (out of the face into the open cell), `u` (up for a wall; the azimuth above for a floor or ceiling), `r = u x n`, and `v' = -(v.nA) nB - (v.rA) rB + (v.uA) uB` about the opening centers. Exact against a per-pixel cast of the moved camera (within 0.05 % of the pixels). The ray goes on through any further portals up to `CAM_RECURSE`; the cost is a per-pixel ray, about 7.6 us on the chip model (1900 units, not measured on a board). **Sprites** (`gridspr`) are drawn through these pairs too: the pixel's ray is cast again for each sprite pixel that would be drawn, and the sprite shows where the ray passes the pair in front of it and meets nothing before it (the sprite's `key` is the frame the ray enters, or the one it ends in after further portals; billboards only make sense for a pair whose image of the sprite is still upright). `gridspr` reads the arrays given to `gridview` (it keeps pointers into them, not copies): they must stay alive until the frame's last `gridspr`, and in WASM the module's memory must not grow between the `gridview` call and the last `gridspr` of the frame (a growth moves the memory and the pointers dangle); change `cells`, `mats`, `panels` and the rest only after it. Both ends are portals; a ray that hits an end continues from the other with its direction turned. The side numbers `2*pair` (A to B) and `2*pair+1` (B to A) name a crossing. The view through a portal equals the direct view from the camera moved through the pair (pixel for pixel), portals seen through portals are exact up to `CAM_RECURSE`, the part beyond is the fill pattern. Cells next to a wall-wall portal should have equal floors (the pair maps floor to floor), unless both ends give a height range (`b0 < b1`).
- `gridspr(list, n, cam)`: `list` `array(14*n,"f32")`, a record `[bits, key, sheet, sx, sy, sw, sh, x, z, h0, width, height, ux, uz]`: bits 1 = oriented quad (else a billboard that faces the camera), 2 flip x, 4 flip y, 8 = also drawn through every portal side (one level: one more copy a side, moved by the inverse of that side and drawn with its key; the record's own `key` is for the base copy; a billboard through a wall <-> floor/ceiling pair is placed there but not turned); `sheet` -1 = current; source rect in the sheet; base center `x z` cells and `h0` m, `width`/`height` in m (negative height: the picture hangs down and is upside down), `ux uz` the width direction of a quad. The sprite is cut by exactly the rows nearer walls and floors leave open at its depth (a sprite behind a low ledge is cut at the ledge's top edge), `palt` and `sprite_outline` apply. `key` 0 = the camera's own frame.
- `grid_ray(cells, mats, w, portals, x, z, h, dx, dz, dh, maxs, [out], [panels])` -> `face+1` (0 none; the face is `GRID_E`, `GRID_N`, `GRID_W`, `GRID_S`, `GRID_FLOOR` or `GRID_CEIL`, 0..5), distance, `cx`, `cz` (the surface's cell: a panel's own cell for a panel), hit `x`, `z`, `h`, portals crossed, key, `u` along the face (cells; for a panel from its own start); the ray is `(x,z) + s*(dx,dz)`, `h + s*dh` (heights in m, positions in cells); with `out` `array(16,"f32")` also the position and direction after the last portal (10..15). No hit: `out[1]` is `maxs` and `out[4..6]` the end point (after the portals it crossed): a walk is `grid_ray(..., speed*dt, out)` and `pos = out[4], out[5], out[6]`, `dir = out[13], out[14]`.
- `portal_transform(cells, mats, w, portals, chain, inverse, kind, x, z, h)` -> `x, z, h, key, hs`: `chain` a side number, a table of them or an `array`; `kind` 0 point, 1 vector (a velocity: speed kept, the vertical part flips with `hs` = -1 for floor-floor); `inverse` true: the thing seen through the chain, moved into the camera's own world, which is how to draw it with `gridspr` (`key` for the record, `height * hs`). `grid_project(cells, mats, w, portals, cam, chain, x, z, h)` -> `sx, sy, depth, key` (nil: behind) puts a world point on the screen as seen through the chain.
- **Edge lines**: camera flag `COL_EDGES` (16, in `cam[CAM_FLAGS]`): 1-pixel ink lines along the boundaries of visible surfaces (wall-floor, wall-ceiling, vertical corners between faces of different orientation, ledge tops and step edges, silhouettes, portal rims; not between cells of one plane), so white panels with black edges read in 1 bit. The lines follow the surface's own pixel grid (corridor edges within 1.1 px of the projected world line), steady from frame to frame (no flicker in a walk), cost 3 % on a chamber. Mixed-pair pixels draw them too.
- Costs: on the ESP32-S3 (measured, 4 ns a unit; the firmware runs the columns on both cores, which is 1.7 to 1.8 times faster than one, and the chip model counts it that way) a chamber of 400 columns 1 px wide costs 47 ms on one core and 26 ms on two at recursion 0 (about 87 ms and 47 ms with portals on screen): floors and ceilings cost a division a row, so use `CAM_CW` 2 to 4 for a 30 fps game; per cell step 1280, per portal 300, a column of a block 60, a wall pixel 9 (per column of the block), a run of one texel row 220 (bitmap or pattern alike), a floor or ceiling row of a block 200 plus 34 a pixel written, a flat floor or ceiling row 21, a mixed-pair pixel 1900, an edge piece 200. A bitmap wall adds 64 a column, a panel 216 a cell with one (27 a cell step of a call that has panels, 72 a record), `seen` 4 a cell step (too small to measure on a board). Such a frame (bitmap walls, 400 x 240, 64 x 64 cells, 106 bitmaps, doors, `COL_FLAT`, a walk of 48 views) takes on the board, on one core / on two: 42.8 / 24.1 ms at `CAM_CW` 1, 22.6 / 12.9 ms at `CAM_CW` 2, 12.7 / 7.4 ms at `CAM_CW` 4 (medians; the model 43.5 / 25.3, 22.4 / 13.1, 11.9 / 7.0), so 30 fps fits at `CAM_CW` 1 with 9 ms left and 60 fps at `CAM_CW` 2 with 3.8 ms left; the same walls as 4 x 4 patterns with the world's floors take 90 ms / 50 ms. A terrain frame (400 columns x 64 samples over a 256 x 256 height map) takes 84 / 48 ms at `CAM_CW` 1, 45 / 26 ms at `CAM_CW` 2, 24 / 14 ms at `CAM_CW` 4; the planet disc 316 / 178 ms at 1 px, 82 / 47 ms at 2 px, 22 / 12.6 ms at 4 px (the model within 7 % of all of these on two cores).
- Example (walk and draw; a game keeps `px pz` and the heading `fx fz`):
```
gridview(cells, mats, N, pats, portals, cam)          -- cam[CAM_EX], cam[CAM_EZ], cam[CAM_YAW_S] = fx, cam[CAM_YAW_C] = fz set before
if grid_ray(cells, mats, N, portals, px, pz, 1.5, fx, fz, 0, 0.08, out) == 0 then px, pz, fx, fz = out[4], out[5], out[13], out[14] end
local x, z, h, key, hs = portal_transform(cells, mats, N, portals, 0, true, 0, ox, oz, 0)   -- a thing in the other room, seen through side 0
rec[0], rec[1], rec[2], rec[3], rec[4], rec[5], rec[6] = 0, key, -1, 0, 0, 16, 16; rec[7], rec[8], rec[9], rec[10], rec[11], rec[12], rec[13] = x, z, h, 0.7, 0.7 * hs, 1, 0
gridspr(rec, 1, cam)
```
WASM: the same names are imports, except `gridspr` (its pictures come from a sheet, and WASM has no sheets); numbers travel in small f32 buffers (`grid_ray(cells, mats, w, portals, panels, args, out)` with `panels` a pointer and a length (length 0: none), `args = x z h dx dz dh maxs`, `portal_transform(.., chain, args, out)` with `args = inverse kind x z h`, `grid_project(.., cam, chain, args, out)` with `args = x z h`); see engine/tools/api.def.

**Textured 3D: `tex3`, `cam3`, `mesh3`, `draw3`** (engine/core/scene3.c). Walls, roofs, vehicles and characters made of faces with gray textures, drawn with perspective and dithered to 1 bit. The order of the faces does not matter: hidden surfaces are removed with a depth buffer. A scene is one `cam3`, any number of `mesh3` and one `draw3`, all in `_draw`. For rooms on a grid `gridview` is cheaper, for hills `terrain`, and models can stand in both.
- `tex3(id, w, h, pix)` in `_init`: texture `id` (0 to 63), `w` and `h` powers of two from 8 to 256, `pix` `w * h` gray bytes (0 black, 255 white, top row first) in a string or a `"u8"` array. The engine keeps its own copy.
- `cam3(x, y, z, yaw, [pitch=0], [focal])` starts a scene: `x` right, `y` up, `z` ahead in meters, `yaw` (to the right) and `pitch` (up) in turns, `focal` in pixels (0.55 of the window's width by default). A step forward is `x -= sin(yaw) * v`, `z += cos(yaw) * v` (the engine's `sin` is inverted).
- `mesh3(verts, faces, [first=0], [n], [x, y, z, yaw])` adds `n` faces from number `first` (all by default), turned and moved, and returns how many may be seen. `verts` is an `"f32"` array of `x, y, z`. `faces` is an `"i16"` array of 16 numbers a face: `a, b, c, d, tex, flags, light, 0, u0, v0, u1, v1, u2, v2, u3, v3`. `a` to `d` are vertex numbers from 0, **clockwise when you look at the face from its front** (the back is not drawn, so a missing wall usually has the wrong order), `d = -1` makes a triangle, and the four corners of a quad lie in one plane. `u`, `v` are texels, and the texture repeats past its edges. `light` (-255 to 255) is added to the texture. With `tex = -1` the face is one gray, `light` 0 to 255.
- `flags` add up: `FACE_BOTH` (1) shows the face from both sides, `FACE_KEY` (2) leaves out texels of 0, `FACE_LIGHT` (4) adds the texture to what is behind it (a glow).
- `draw3([bg=-1], [scale=1])` draws the scene and returns how many triangles found no room. `bg` 0 to 255 is the gray behind the faces, with -1 the screen stays as it is there (draw the sky first). `scale` 2 draws at half the size and doubles the pixels. Draw the text after it.
- `clip` before `cam3` sets the window. `camera`, `fillp`, `drawmode`, `dither` and `sheet` do not change the faces. Nothing nearer than 0.25 m is drawn. Put a sign a few centimeters in front of its wall. For a turn about all axes turn the vertices with `xform3` into a second array first.
- **Models in a room or on the ground:** call `gridview` or `terrain`, then `cam3(cam)` with the same camera record, `mesh3` and `draw3(-1)`. Walls and hills hide the models. Positions are in meters (cell 2.5 with `cam[CAM_CELL]` 3 is 7.5). `terrain` needs `COL_SOLID` (64) in `cam[CAM_FLAGS]` for it. A model is not seen through a portal.
- **Cost** (ESP32-S3, 400x240, `cam3` to `draw3`): a yard of 550 visible triangles 22 ms, 13 ms with `scale` 2, a street of 1600 triangles 37 and 23 ms. Use `scale` 2 and stay under about 1000 visible triangles (the room is 3000, or 256 on a board without PSRAM). A face out of view still costs 3 us, so split a large world into parts and pass the near ones with `first` and `n`. The first `cam3` takes 262 KB of memory, a 64x64 texture 5.5 KB.
```lua
local V, F, nv, nf = array(3 * 64, "f32"), array(16 * 64, "i16"), 0, 0
function quad(tex, light, p, w, h)                    -- p: 4 corners {x, y, z}, clockwise from the front, from the top left; w, h: texels
  for i = 1, 4 do for k = 1, 3 do V[(nv + i - 1) * 3 + k - 1] = p[i][k] end end
  for i, v in ipairs{nv, nv + 1, nv + 2, nv + 3, tex, 0, light, 0, 0, 0, w, 0, w, h, 0, h} do F[nf * 16 + i - 1] = v end
  nv += 4  nf += 1
end
function box(x0, y0, z0, x1, y1, z1, tex)             -- the four sides and the top
  local s = 32                                        -- texels a meter
  local w, h, d = (x1 - x0) * s, (y1 - y0) * s, (z1 - z0) * s
  quad(tex, 0, {{x0, y1, z0}, {x1, y1, z0}, {x1, y0, z0}, {x0, y0, z0}}, w, h)       -- south, toward a camera at a smaller z
  quad(tex, -40, {{x1, y1, z0}, {x1, y1, z1}, {x1, y0, z1}, {x1, y0, z0}}, d, h)     -- east
  quad(tex, -60, {{x1, y1, z1}, {x0, y1, z1}, {x0, y0, z1}, {x1, y0, z1}}, w, h)     -- north
  quad(tex, -20, {{x0, y1, z1}, {x0, y1, z0}, {x0, y0, z0}, {x0, y0, z1}}, d, h)     -- west
  quad(tex, 40, {{x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}}, w, d)      -- top
end
function _init()
  local p = array(64 * 64, "u8")
  for i = 0, 4095 do p[i] = (i % 32 < 2 or i \ 64 % 16 < 2) and 40 or 170 end        -- bricks
  tex3(0, 64, 64, p)
  box(-1, 0, -1, 1, 2, 1, 0)
end
function _draw()
  cls(0)
  local a = time() / 10                               -- the camera goes round the box and looks at it
  cam3(sin(a) * 5, 1.5, -cos(a) * 5, a)
  mesh3(V, F, 0, nf)
  draw3(-1, 2)
end
```
In WASM the arrays are pointers with lengths in bytes, and the numbers of `cam3` and the place of `mesh3` are f32 buffers (`engine/include/tc_api.h`).

**Algorithms in C** (one call instead of a loop over cells; the same result on every device). A grid is an `array` and its width `w`: cell (x, y) is `a[y * w + x]`, counted from 0; a nonzero cell is alive, a wall, opaque. Out-of-range cells and coordinates are not errors: they are dead, blocked, or give 0 / nil.
- `life(src, dst, w, [rule="B3/S23"], [wrap])` one generation from array src into another array dst, returns the number of live cells (swap the two arrays each frame). `rule` is Golly notation: `"B36/S23"` HighLife, `"B2/S"` Seeds. `wrap` makes the grid a torus. On sheets: `life(src_sheet, dst_sheet, [rule], [wrap])`, ink is live.
- `noise(x, [y], [z])` smooth noise 0..1 as in p5.js / Processing; `noise_seed(n)`; `noise_detail(octaves, falloff)` (default 4 and 0.5). Use `noise(x * 0.1, y * 0.1)` for terrain and clouds.
- `a:flood(w, x, y, v, [diag])` sets the connected cells that equal cell (x, y) to v (a paint bucket, scikit-image `flood_fill`), returns how many; `diag` = 8 neighbors.
- `astar(grid, w, sx, sy, gx, gy, [diag], [cost])` returns `{{x, y}, ...}` from the start to the goal, both included (so `path[2]` is the next step), or nil. A wall (nonzero) blocks; `diag` allows 8 directions without cutting corners; `cost` is an array of step costs (1 and more) for entering each cell.
- `d:distmap(grid, w, tx, ty, [diag], [cost])` writes into d (make it `array(n, "i16")`) how many steps every cell is from (tx, ty), -1 = unreachable, returns the cells reached. For many enemies: each steps to its neighbor with the lowest value.
- `raycast(grid, w, x, y, dx, dy, [maxd])` walks the grid line by line from the fractional cell position (x, y) and returns `dist, cx, cy, side, u` for the first nonzero cell (dist in cells, side 0 = a vertical face, 1 = horizontal, u 0..1 along the face), or nil. Line of sight = a raycast towards the target whose dist is not less than the distance to it.
- `fov(opaque, w, x, y, radius, out)` fills the u8 array `out` with 1 for every cell visible from (x, y) within the radius (at most 64), 0 elsewhere; returns the count. Symmetric shadowcasting (libtcod): walls next to open cells are visible, and of two open cells either both see each other or neither does.
- `overlaps(list)` returns every overlapping pair `{{i, j}, ...}` (i < j) of boxes `{x=, y=, w=, h=}` (or `{x, y, w, h}`) in one call, `overlaps(listA, listB)` the pairs `{a, b}` between two lists (bullets and enemies). Touching edges do not overlap. With many boxes keep them in four arrays and call `overlaps(xs, ys, ws, hs)` (or `overlaps(xs, ys, ws, hs, xs2, ys2, ws2, hs2)`): the pairs of these array forms are indices from 0, so `xs[pair[1]]` is the first box, while the table forms give positions from 1. At most 4096 pairs.
- **Bodies as arrays** (many bullets, ships, particles): keep one record of 4 floats per body in one `array(n * 4, "f32")`: `x, y, vx, vy`. `r:add(r, 1, 0, n, 4, 2, 4)` is `x += vx` and `r:add(r, 1, 1, n, 4, 3, 4)` is `y += vy` for all `n` bodies in two calls (the full signature is `a:add(b, [k=1], [i=0], [n], [step=1], [bi=i], [bstep=step])`: `step` and `bstep` are the record sizes of `a` and `b`, `bi` is where `b` starts, and a `step` below 1 is an error). A Lua loop doing the same is about 20 times slower. `a:mul(k)`, `a:clamp(lo, hi)`, `a:wrap(lo, hi)` (angles, a world that wraps), `a:lerp(b, t)` do the rest, and `vec_step(px, py, vx, vy, n, drag, maxspeed)` moves bodies kept as four arrays with drag and a speed limit in one call. A dead body is removed by `r:copy(r, 4 * last, 4 * k, 4)` (the last record into the hole) and `n = n - 1`. Keep what is not a number (the weapon, the owner) in a Lua table `info[k + 1]` of the same order.
- `segs_circles(segs, ns, circles, nc, out, mode)` finds which of `ns` segments meet which of `nc` circles. With `mode` 2 a record `x, y, vx, vy` is the path of a body in one step, so bullets and ships need no list of segments. `out` is an f32 array of 3 numbers a hit (`segment, circle, t`, 0-based; `t` = 0..1 along the path); `mode` bit 1 gives every hit, not only the nearest of each segment. Only the hits come back to Lua, so the loop over them is short. Example, bullets `R` (records of 4, `n` of them) against ships (circles `C`, records of 3, `m` of them, `ships[c + 1]` is the table of circle `c`):

  ```lua
  R:add(R, 1, 0, n, 4, 2, 4) R:add(R, 1, 1, n, 4, 3, 4)       -- every bullet moves
  local hits = segs_circles(R, n, C, m, OUT, 2)                 -- mode 2: x, y, vx, vy
  for h = 0, hits - 1 do
    local bullet, ship, t = OUT[3 * h], ships[OUT[3 * h + 1] + 1], OUT[3 * h + 2]
    hurt(ship, bullet, t)
  end
  ```
- `a:sum([i, n])`, `a:count(v, [i, n])`, `a:find(v, [from])` (index or nil), `a:equal(other, [si], [di], [n])` (true when the values are equal; arrays of any kind, or a `data()` blob).
- `serialize(v)` makes a string of numbers, strings, booleans and tables (shared tables and cycles stay shared) for `save_put`; `deserialize(s)` gives the value back, or nil and a message. `shuffle(t)` shuffles a list in place with `rnd`; `wrap(s, cols)` returns the lines of a text broken at spaces (long words are cut).

**Boxes, cell grids and bodies** (engine/core/algo_box.c, engine/core/algo_cell.c). `boxes_move(boxes, n, i, gx, gy, [out], [mask], [stride])` moves box `i` of an f32 array of boxes toward the goal `gx, gy` and returns `x, y, hits`. It stops at solid boxes, slides along them, and writes what it hit to `out`. `gridmove(grid, w, x, y, bw, bh, dx, dy, [cell=8], [mask=-1], [oneway], [outside])` does the same against the cells of a u8 array (a cell is solid when `grid[c] & mask ~= 0`, the default -1 is "not 0", and `outside` true makes the cells outside the grid solid). Both are cheap enough to call for every actor every frame: on the chip model one `boxes_move` costs about 5 us and 0.6 us a box, once more for every hit it resolves (50 boxes 35 us, 200 boxes 125 us).

- A box record is `x, y, w, h` and `stride` 4 makes every box solid. With `stride` 6 the record is `x, y, w, h, type, layer`: `type` 0 slides, 1 stops, 2 only reports (a pickup or a switch), 3 bounces, 4 is a platform that can be jumped through. The array is never written, so you store the returned `x, y` yourself.
- Hit `k` is in `out[k * HIT_W ..]`: `out[k * HIT_W + HIT_B]` is the box, `HIT_NX` and `HIT_NY` the side that was hit (`ny < 0` means the mover stands on top). Use a normal to zero a velocity:

  ```lua
  local nboxes = 8                                    -- box records in `boxes` (stride 6), the player is record 0
  local x, y, n = boxes_move(boxes, nboxes, 0, p.x + p.vx, p.y + p.vy, hits, nil, 6)
  for k = 0, n - 1 do
    if hits[k * HIT_W + HIT_NX] ~= 0 then p.vx = 0 end
    if hits[k * HIT_W + HIT_NY] ~= 0 then p.vy = 0 end
  end
  p.x, p.y = x, y  boxes[0], boxes[1] = x, y
  ```
- A body at rest on the ground reports a hit with `t = 0` every frame and does not move, so `ny < 0` in the hit record is a reliable "on the ground" under gravity.
- `box_query(boxes, n, x, y, w, h, [out], [mask], [stride])` is "what is in this rectangle": a sword swing, a trigger area, a click. A point is `w = h = 0`. A box of `type` 2 is reported by `boxes_move` only when the mover enters it, so `box_query` is how to ask whether the mover is inside one now.
- Platformer step with tiles and moving boxes. Resolve the tiles first with `gridmove`, then let `boxes_move` take the tile-resolved position as its goal. The mover's record in `boxes` still holds the position it had at the start of the frame, so the sweep covers the whole move:

  ```lua
  -- tiles: u8 array, 1 = solid, 2 = one-way platform, MW cells a row. boxes: stride 6, the player is record 0, nboxes records in all.
  function step_player(p)
    p.vy += 1
    local x, y, hx, hy = gridmove(tiles, MW, p.x, p.y, 8, 8, p.vx, p.vy, 8, 1, 2)
    local n
    x, y, n = boxes_move(boxes, nboxes, 0, x, y, hits, nil, 6)
    for k = 0, n - 1 do
      if hits[k * HIT_W + HIT_NX] ~= 0 then hx = hits[k * HIT_W + HIT_NX] > 0 and -1 or 1 end
      if hits[k * HIT_W + HIT_NY] ~= 0 then hy = hits[k * HIT_W + HIT_NY] < 0 and 1 or -1 end
    end
    p.x, p.y = x, y  boxes[0], boxes[1] = x, y
    if hx ~= 0 then p.vx = 0 end
    if hy ~= 0 then p.vy = 0 end
    return hy == 1, n                                 -- standing on something, and how many hits `hits` holds
  end
  ```
  `gridmove` and `mapmove` take fractions: gravity of 0.2 a frame needs no remainder of its own. `gridmove` reports `hx, hy` as the direction the body was stopped in (1 is right or down), a normal points the other way, so the loop flips the sign. A frame in which only boxes stop the player still zeroes the velocity on that axis.
- Moving platform. The API has no riding. A platform is a box that you move yourself, and a rider is a body whose hit record of the last frame had the platform as `b` and `ny < 0`. Add the platform's move of this frame to the rider before both steps:

  ```lua
  -- plat.x, plat.y are the new position, plat.px, plat.py the position of the last frame
  if p.ride == PLATFORM_INDEX then p.x += plat.x - plat.px  p.y += plat.y - plat.py  boxes[0], boxes[1] = p.x, p.y end
  boxes[PLATFORM_INDEX * 6], boxes[PLATFORM_INDEX * 6 + 1] = plat.x, plat.y
  local on, nhits = step_player(p)
  p.ride = nil
  for k = 0, nhits - 1 do
    if hits[k * HIT_W + HIT_B] == PLATFORM_INDEX and hits[k * HIT_W + HIT_NY] < 0 then p.ride = PLATFORM_INDEX end
  end
  ```

**Game recipes.** Copy the function and keep the numbers until the game needs others. Each is a part of a complete program: `G` is a `u8` array of `MW * MH` cells (1 = solid), `T` the cell size in pixels, `p` the player with `x, y, w, h` as whole numbers.

- Platformer jump with coyote time, jump buffer, variable height and fractional speed, at 30 fps with `T` = 16. `p` also holds `vx, vy, coyote, buffer`, all 0 at the start. The map's four edges are walls (`outside` = true), so for a pit end the game when the player stands on the bottom edge.

```lua
function jump_step(p)                                -- once per _update
  local floor = p.vy >= 0 and gridbox(G, MW, p.x, p.y + p.h, p.w, 1, T, -1, true) > 0
  p.coyote = floor and 4 or max(p.coyote - 1, 0)     -- jump allowed 3 frames after a ledge
  p.buffer = btnp(BTN_A, -1) and 4 or max(p.buffer - 1, 0)   -- and pressed 3 frames early; -1: no repeat
  if p.buffer > 0 and p.coyote > 0 then p.vy, p.buffer, p.coyote = -6.2, 0, 0  sfx("jump") end
  if not btn(BTN_A) and p.vy < -2 then p.vy = -2 end -- short tap, short jump
  local dir = (btn(BTN_RIGHT) and 1 or 0) - (btn(BTN_LEFT) and 1 or 0)
  p.vx, p.vy = mid(-2.4, p.vx * 0.8 + dir * 0.6, 2.4), min(p.vy + 0.5, 8)
  local hx, hy
  p.x, p.y, hx, hy = gridmove(G, MW, p.x, p.y, p.w, p.h, p.vx, p.vy, T, -1, 0, true)
  if hx ~= 0 then p.vx = 0 end
  if hy ~= 0 then p.vy = 0 end
end
```

- Camera that follows with a dead zone and stays inside the map. `solid(x, y)` is the game's own test of a cell.

```lua
camx, camy = 0, 0
local function follow(cam, at, slack, screen, world)   -- one axis; at: the player's center
  if world <= screen then return (world - screen) // 2 end   -- a small map stays centered
  cam = mid(at - screen // 2 - slack, cam, at - screen // 2 + slack)   -- the dead zone
  return mid(0, cam, world - screen)                   -- never past the map's edge
end
local function camera_follow(slack_x, slack_y)         -- (0, 0) in _init, (48, 32) in _update
  camx = follow(camx, flr(p.x + p.w / 2), slack_x, SCREEN_W, MW * T)
  camy = follow(camy, flr(p.y + p.h / 2), slack_y, SCREEN_H, MH * T)
end
local function draw_world()                            -- visible tiles only; HUD after it
  camera(camx, camy)
  for y = max(0, camy // T), min(MH - 1, (camy + SCREEN_H - 1) // T) do
    for x = max(0, camx // T), min(MW - 1, (camx + SCREEN_W - 1) // T) do
      if solid(x, y) then rectfill(x * T, y * T, x * T + T - 1, y * T + T - 1, 7) end
    end
  end
  rectfill(p.x, p.y, p.x + p.w - 1, p.y + p.h - 1, 7)
  camera()
end
```

- List menu with a cursor, scrolling and sound. Call `menu_update` in `_update` and `menu_draw` in `_draw`. A list is `w` pixels wide and `rows * 12` high, with the arrows above and below it.

```lua
local function menu_update(m)    -- m = {items, sel = 1, top = 1, rows}; returns the index taken, or nil
  local n = #m.items
  if n == 0 then return end
  local d = (btnp(BTN_DOWN, 12, 3) and 1 or 0) - (btnp(BTN_UP, 12, 3) and 1 or 0)
  if d ~= 0 then sfx("blip") end
  m.sel = (min(m.sel, n) - 1 + d) % n + 1                                     -- wraps at both ends
  m.top = max(1, min(mid(m.sel - m.rows + 1, m.top, m.sel), n - m.rows + 1))  -- scroll, no empty rows
  if btnp(BTN_A, -1) then sfx("select") return m.sel end
end
local function menu_draw(m, x, y, w)
  for i = m.top, min(#m.items, m.top + m.rows - 1) do
    local ry = y + (i - m.top) * 12
    print(m.items[i], x + 4, ry + 1, 7)
    if i == min(m.sel, #m.items) then drawmode("xor") rectfill(x, ry, x + w - 1, ry + 11, 7) drawmode() end
  end
  if m.top > 1 then print("▲", x + w // 2, y - 10, 7) end
  if m.top + m.rows <= #m.items then print("▼", x + w // 2, y + m.rows * 12 + 1, 7) end
end
```

- Tile edges chosen from the neighbors. Call `map_size(MW, MH)`, `make_tiles()` and then `retile` for every cell in `_init`. After a cell of `G` changes, call `retile` for it and its four neighbors. Draw with `sheet(1) map(0, 0, 0, 0, MW, MH) sheet(0)`.

```lua
local function solid(x, y)          -- outside the map counts as ground: no edge along the border
  return x < 0 or y < 0 or x >= MW or y >= MH or G[y * MW + x] == 1
end
local function retile(x, y)         -- map tile 1..16 by the four neighbors, 0 = empty
  if x < 0 or y < 0 or x >= MW or y >= MH then return end
  local m = (solid(x, y - 1) and 1 or 0) + (solid(x + 1, y) and 2 or 0)
          + (solid(x, y + 1) and 4 or 0) + (solid(x - 1, y) and 8 or 0)
  mset(x, y, G[y * MW + x] == 1 and m + 1 or 0)
end
local function make_tiles()         -- once in _init: 16 tiles with a paper line along every open side
  sheet(1, 17 * T, T, T, T) target(1)
  for m = 0, 15 do
    local x, e = (m + 1) * T, T - 1  rectfill(x, 0, x + e, e, 7)
    if m & 1 == 0 then line(x, 2, x + e, 2, 0) end
    if m & 2 == 0 then line(x + e - 2, 0, x + e - 2, e, 0) end
    if m & 4 == 0 then line(x, e - 2, x + e, e - 2, 0) end
    if m & 8 == 0 then line(x + 2, 0, x + 2, e, 0) end
  end
  target() sheet(0)
end
```

- Bullet hell, a complete program: an enemy fires rings of bullets that bounce off walls, up to 360 on the screen at once. A bullet is an index into the arrays, so moving, bouncing and removing them is a few calls for all of them. The worst frame on the chip model is 13 ms of 33.

```lua
-- name: Ricochet
-- id: ricochet
-- how: Bullets bounce off the walls
--   Each second alive: 1 point
-- controls: dpad=move A=restart
-- screen: min 240x168
local T, MW, MH, MAX = 16, SCREEN_W // 16, SCREEN_H // 16, 600
local G, NEAR, OLD = array(MW * MH, "u8"), array(MAX, "i32"), array(MAX, "i32")     -- G: the walls, 1 = solid
local PX, PY, VX, VY = array(MAX, "f32"), array(MAX, "f32"), array(MAX, "f32"), array(MAX, "f32")
local LIFE, ONE, DOTS = array(MAX, "i16"), array(MAX, "u8"), array(3 * MAX, "f32")  -- DOTS: x, y, radius
ONE:fill(1) DOTS:fill(2)
for i = 0, MW * MH - 1 do                            -- the border and four pillars
  local x, y = min(i % MW, MW - 1 - i % MW), min(i // MW, MH - 1 - i // MW)
  if x == 0 or y == 0 or (x == MW // 4 and y == MH // 3) then G[i] = 1 end
end
function _init()
  n, age, over, p = 0, 0, false, {x = MW * T // 2 - 5, y = (MH - 2) * T}            -- n: the bullets alive
end
local function fire(x, y, turns, speed)
  if n == MAX then return end
  PX[n], PY[n], LIFE[n], VX[n], VY[n] = x, y, 180, polar(speed, turns)
  n += 1
end
local function move_bullets()
  vec_step(PX, PY, VX, VY, n)                        -- every bullet moves
  vec_collide(PX, PY, VX, VY, n, G, MW, T, 1)        -- and turns back at a wall (bounce 1)
  LIFE:add(ONE, -1, 0, n)
  n = cull(LIFE, n, 1, 0, OLD)                       -- LIFE 0 leaves; OLD: where each survivor was
  for a in all{PX, PY, VX, VY} do a:gather(a, OLD) end
end
local function hit(x, y, r)                          -- compares only the bullets in the player's column
  for k = 0, PX:select(NEAR, x - r, x + r, -1, 0, n) - 1 do
    if abs(PY[NEAR[k]] - y) <= r then return true end
  end
end
local function axis(a, b) return (btn(b) and 2 or 0) - (btn(a) and 2 or 0) end
function _update()
  if over then if btnp(BTN_A, -1) then _init() end return end
  age += 1
  ex, ey = MW * T / 2 + sin(age / 400) * MW * T / 6, MH * T / 2                     -- the enemy
  if age % 12 == 0 then for k = 0, 23 do fire(ex, ey, k / 24 + age / 700, 2) end end   -- a ring, turned a little
  p.x, p.y = gridmove(G, MW, p.x, p.y, 10, 10, axis(BTN_LEFT, BTN_RIGHT), axis(BTN_UP, BTN_DOWN), T)
  move_bullets()
  if hit(p.x + 5, p.y + 5, 4) then over = true sfx("explosion") shake(3, 8) end
end
function _draw()
  cls(0)
  for i = 0, MW * MH - 1 do if G[i] == 1 then rect(i % MW * T, i // MW * T, i % MW * T + T - 1, i // MW * T + T - 1, 7) end end
  DOTS:lerp(PX, 1, 0, n, 3, 0, 1) DOTS:lerp(PY, 1, 1, n, 3, 0, 1)                   -- x and y into the records
  drawlist("circ", DOTS, n, 3, 7)
  circfill(ex, ey, 9, 7) rectfill(p.x, p.y, p.x + 9, p.y + 9, 7)
  if over then gameover{score = age // 30} else text_outline(age // 30 .. " s  " .. n .. " bullets", T + 4, T + 4) end
end
```

- `segs_boxes(segs, ns, boxes, nb, [out], [mode], [sstride=4], [bstride=4], [mask=-1])` is the line-of-sight and bullet test against boxes. The segment record and the `mode` bits are those of `segs_circles`. `HIT_T` is where the segment enters, `HIT_AUX` where it leaves. With the world array of `boxes_move` (`bstride` 6) `mask` picks the layers a shot sees, and a `type` 2 trigger box is hit like a wall.
- `gridbox(grid, w, x, y, bw, bh, [cell=8], [mask=-1], [outside])` returns `count, cx, cy`: how many solid cells the box touches and the first one, row by row (`0, -1, -1` when none). It asks "is my head in a wall" or "am I on a ladder tile" without moving anything.
- `vec_collide(px, py, vx, vy, n, grid, gw, cell, [bounce], [friction], [mask=-1])` right after `vec_step` makes particles, bubbles and falling pickups hit a tile grid: `vec_step(px, py, vx, vy, n, 0.01)` then `vec_collide(px, py, vx, vy, n, tiles, MW, 8, 0.5, 0.9)`. Nothing may move the bodies between the two calls. 200 bodies cost about 0.4 ms on the chip model.
- `mapmove(..., bit)` takes a flag number 0 to 7 and `gridmove(..., mask)` takes a bit value, so `mapmove(..., 1)` and `gridmove(..., 1)` test different flags (flag 1 is value 2).
**Vectors and contact tests** (engine/core/algo_geom.c). `dist(x0, y0, x1, y1)`, `dist2(x0, y0, x1, y1)` (the square of the distance, no square root: compare it with `r * r`), `hypot(x, y)`, `unit(x, y)`, `rot(x, y, turns)`, `polar(len, turns)`, `approach(v, target, step)`, `round(x, [step])` (the nearest multiple of `step`, halves away from zero, a `step` of 0 or less is an error) and `intercept(dx, dy, vx, vy, speed)` replace the one-line helpers a game would otherwise define and call from Lua at 7 us each (a call into C is 2.4 us and allocates nothing). `rect_hit`, `circ_hit`, `circ_rect`, `seg_hit` and `in_poly` test one pair of shapes. `rect_hit`, `circ_hit` and `circ_rect` return `hit, px, py` (the push-out) and `seg_hit` returns `hit, x, y, t`, so `if rect_hit(...) then` works. `in_poly` returns true or false.

- Push a body out of a wall with the numbers the test returns:

  ```lua
  local hit, px, py = rect_hit(p.x, p.y, 8, 8, w.x, w.y, w.w, w.h)
  if hit then p.x += px  p.y += py  if px ~= 0 then p.vx = 0 else p.vy = 0 end end
  ```
- Aim at a moving target. `intercept` returns the time, or `nil` when the shot cannot catch it:

  ```lua
  local t = intercept(tx - gx, ty - gy, tvx, tvy, 3)       -- 3 pixels a frame
  if t then local dx, dy = unit(tx + tvx * t - gx, ty + tvy * t - gy) fire(gx, gy, dx * 3, dy * 3) end
  ```
- `rot` turns one point, `xform` turns many. Both follow `rspr`: a positive angle is counter-clockwise on the screen, so `rot(1, 0, 0.25)` is `(0, -1)`. `atan2(rot(1, 0, a))` gives `a` back.
- Rotate to face a direction a little at a time with `approach`: `a = approach(a, want, 0.02)` (the angle in turns, so wrap `want - a` into -0.5 to 0.5 first).
- `in_poly(pts, x, y)` takes the same `{x0, y0, x1, y1, ...}` table or f32 array as `polyfill`, so one shape can be drawn and tested.
- A game may define its own `dist`, `round`, `rot` or any other name here, with another argument list. The game's function replaces the engine's for that game only.
- On the chip model a helper costs 20 units (0.08 us) over the C call, 110 more with a square root (`hypot`, `dist`, `unit`, `intercept`). `rot` and `polar` are one call where `sin` and `cos` are two. A contact test costs 140 units, `in_poly` 140 plus 88 an edge.

**Point arrays** (engine/core/algo_xform.c). `xform(src, n, turns, scale, tx, ty, [out], [stride=2])` turns, scales and moves `n` points `x, y` kept in an f32 array, the other numbers of a record (`stride` above 2) are copied, `out` defaults to `src`. It does `x' = (x * cos(t) - y * sin(t)) * scale + tx` and `y' = (x * sin(t) + y * cos(t)) * scale + ty` for every point in one call, and a positive `turns` rotates counter-clockwise on the screen like `rspr`. `poly(pts, [c], [n])` and `polyfill(pts, [c], [n])` draw `n` points of an f32 array, so a turned shape needs no table:
- A vector shape is an array made once and drawn turned and scaled:

  ```lua
  function shape(t)                        -- {x0, y0, x1, y1, ...} as an f32 array, made once
    local a = array(#t, "f32")
    for i = 1, #t do a[i - 1] = t[i] end
    return a
  end
  local ship, vbuf = shape{14, 0, -9, -8, -5, 0, -9, 8}, array(64, "f32")   -- vbuf: the turned points of one call, up to 32 points
  function vpoly(x, y, a, s, pts, c)       -- the shape `pts` turned by `a` turns, `s` times larger, at x, y
    local n = #pts // 2
    xform(pts, n, a, s, x, y, vbuf)
    poly(vbuf, c or 7, n)
  end
  vpoly(64, 40, 0.1, 1.5, ship)
  ```
- Points that move together keep their own numbers: `xform(P, n, 0.01, 1, 0, 0, nil, 4)` turns the `x, y` of records `x, y, vx, vy` about the origin and leaves `vx, vy`. To turn about a center `(cx, cy)`, move the points first (`a:add` with `step`), or turn about the origin and give `tx, ty` the center.
- A wireframe: `xform3(V, n, m, tx, ty, tz, W)` multiplies `n` points `x, y, z` (records of 3) by the 3 x 3 matrix `m` (9 numbers, row-major, a table or an f32 array) and adds `tx, ty, tz`, `project(W, n, focal, cx, cy, [near=0.01], [P])` writes `sx, sy, depth` for each, with `sx = cx + focal * x / z` and `sy = cy + focal * y / z` (y down like the screen, so a model with y up needs `-y`). A point nearer than `near` gets `0, 0, -1`, so an edge whose end has `depth < 0` is skipped:

  ```lua
  local m = array(9, "f32")                 -- a turn about y by `a` turns, row-major
  m[0], m[2], m[4], m[6], m[8] = cos(a), -sin(a), 1, sin(a), cos(a)
  xform3(V, nv, m, 0, 0, 6, W)              -- the model in front of the camera, 6 units away
  project(W, nv, 120, 200, 120, 0.1, P)     -- the screen points of every vertex
  for e = 0, ne - 1 do
    local ia, ib = EDGES[2 * e] * 3, EDGES[2 * e + 1] * 3
    if P[ia + 2] > 0 and P[ib + 2] > 0 then line(P[ia], P[ia + 1], P[ib], P[ib + 1], 7) end
  end
  ```
  On the chip model a call costs 1000 units (4 us) and then 36 (`xform`), 60 (`xform3`) or 160 (`project`) units (0.14, 0.24, 0.64 us) a point.
**Sorting, gathering and culling records** (engine/core/algo_sort.c). One array can hold every field of a body, so a pool of particles, a list of sprites and a table of tiles are sorted, copied and thinned in one call each. The calls are `a:sort([key], [desc], [stride], [n])`, `a:gather(src, idx, [w], [mask])`, `a:scatter(idx, src, [w], [mask])`, `a:select(out, lo, hi, [mask], [i], [n])` and `cull(arr, n, stride, field, [out_oldindex], [lo], [hi])`. They are in Lua and in WASM (`array_sort`, `array_gather`, `array_scatter`, `array_select`, `cull`). A count `n` below 0 is 0 records in both, so a WASM program that means all of them passes INT32_MAX (0x7fffffff), which is cut to what fits.
- Depth order of sprites. A record is `depth, id, x, y` and the sort is stable, so sprites at equal depth keep their order from frame to frame:

  ```lua
  S:sort(0, true, 4, n)                    -- the farthest first: a record is depth, id, x, y
  for j = 0, n - 1 do spr(S[j * 4 + 1], S[j * 4 + 2], S[j * 4 + 3]) end
  ```
- A pool of particles. A record is `life, x, y, vx, vy`. Count down `life` with `a:add`, then `cull` drops the dead and moves the live to the front. The new count is the number of live particles, and the dead ones are zeroed, so the next frame can write into the end:

  ```lua
  P:add(ONE, -1, 0, n, 5, 0, 1)            -- life -= 1 for n records (ONE: an array of n ones)
  n = cull(P, n, 5, 0)                     -- life >= 1 stays
  ```
- A parallel array follows with the old indices. `cull(life, n, 1, 0, old)` compacts `life` and `old` receives where each survivor was, so `names:gather(names, old)` moves the matching array:

  ```lua
  local old = array(N, "i32")
  local k = cull(alive, n, 1, 0, old)
  names:gather(names, old)                 -- the survivors, in order (the call reads and writes the same array in index order)
  ```
- Look up a value for each tile id. `cost:gather(table, tiles)` writes `table[tiles[j]]` for every cell, the way `distmap` and `astar` want their cost arrays, and `a:scatter(idx, src)` writes the other way:

  ```lua
  cost:gather(TILE_COST, tiles)            -- cost[i] = TILE_COST[tiles[i]]
  ```
- Free cells of a grid. `grid:select(out, 0, 0)` writes the index of every cell that holds 0 (or any value in `[lo, hi]`, after `mask`) and returns the count, so a random free cell is `out[rndi(count)]`. With `mask` 4 and `lo = hi = 4` it finds the cells that have the bit of value 4 (flag 2) set.
- Sort one list by the keys of another: make records `key, index`, sort them by field 0 with `stride` 2, copy the indices into an `i32` array `order`, then `out:gather(src, order)` follows the order.
- `a:sort` moves records in place and needs no memory. NaN keys go last in both directions, so a field that holds NaN for "not drawn" leaves the visible records first.
**Neighbor counts, elementwise functions and grid reads** (engine/core/algo_math.c). `d:neighbors(src, w, [r=1], [v], [diag=true])` fills `d[i]` with the number of cells around cell `i` of the `w`-wide grid `src` that are not 0 (or equal `v`), so the numbers of a minesweeper board and the neighbor counts of a life-like rule are one call:

  ```lua
  local mine, near = array(W * H, "u8"), array(W * H, "u8")
  near:neighbors(mine, W)                  -- near[i]: the mines around cell i (0 to 8), outside the board counts 0
  near:neighbors(mine, W, 1, nil, false)   -- the four cells that touch only
  near:neighbors(mine, W, 2)               -- a 5 x 5 window
  ```
  A `u8` count wraps at 256, so a radius above 7 needs an `i16` or `i32` array for `d`. The call costs 2000 units and then 50 units a cell plus 14 for each cell of the window that is read (162 units, 0.65 us, a cell for `r = 1` with diagonals).
- `a:op(name, [b or k], [i], [n], [step])` is one engine function over many elements: `sqrt abs floor sin cos` (no second operand) and `div min max atan2` (an array `b` read from the same start and step, or a number). Newton steps, orbits and angles of whole lists stay in C:

  ```lua
  r:op("sqrt")                -- r[i] = sqrt(r[i])
  ang:op("atan2", dy)         -- ang[i] = atan2(ang[i], dy[i]) in turns, the engine's atan2(dx, dy)
  x:op("div", 2.5)            -- x[i] = x[i] / 2.5
  rec:op("max", 0, 1, n, 4)   -- the second field of n records of 4 numbers is at least 0
  ```
  On the chip model a call costs 2000 units, then 36 units an element, plus 31 (`min`, `max`), 54 (`floor`), 82 (`div`), 110 (`sqrt`), 136 (`sin`, `cos`) or 234 (`atan2`).
- `sample(grid, w, x, y, [mode], [wrap])` reads a grid between its cells: bilinear (`mode` 0) or nearest (1), at coordinates where the center of cell `(cx, cy)` is `(cx + 0.5, cy + 0.5)`. Terrain heights, a texture and a field read at a fractional point need no Lua blend. `wrap` repeats the grid (1 in x, 2 in y). With arrays, `sample(grid, w, xs, ys, out)` fills `out` in one call (280 units a point on the chip model):

  ```lua
  local h = sample(heights, GW, px / 8, py / 8)             -- the height under a body (grid cells of 8 pixels)
  sample(heights, GW, xs, ys, out, 0, 1)                    -- many points, the grid repeats in x
  ```
**Grayscale**: `gray(G)` at the start of `_draw`, with `G = array(width() * height(), "u8")`, makes every drawing function draw in grays: 0 black, 7 white, `shade(0..255)` any gray as a color, `dither(0.4)` mixes (fog, shadow). The engine makes the dots at the end of the frame. `glow(x, y, rx, ry, amount)` adds light, `light(ambient, x, y, r, power)` multiplies the picture by lamps, `reflect(row)` mirrors the picture above `row` in the pixels drawn after `mark(true)` (a wet ground), `smear(T, x, y, amount)` blurs the picture away from a point (speed; `T` is a second array as large as `G`). Use it for night, light, fog and depth. Keep the player and text at 0 or 7 and draw them last, keep neighbors 40 grays apart, and leave a menu or a puzzle in plain black and white. `docs/api.md` "Grayscale" has four complete examples.

**Drawing lists** (engine/core/gfx_list.c). A loop of `pset`, `line` or `rectfill` calls spends most of its time entering the call. `drawlist(kind, list, n, [stride], [color], [dash])` draws the records of an f32 array in one call, and `shapelist(list, n)` draws records of any of ten shapes (a pset, a line, a rect, a filled rect, a circle, a filled circle, a filled oval, a triangle, a filled triangle and a filled quad) with their own color, pattern and flags. The pixels are the ones the single calls draw under the same `camera`, `clip`, `fillp` and `drawmode`.
- Stars, shots and radar blips. A record is `x, y, brightness`: `stride` 3 skips the extra field, and one call replaces a `pset` loop. Fill the array with `a:add` and `a:mul`, then draw:

  ```lua
  drawlist("pset", STARS, n, 3, 7)
  drawlist("circfill", SHOTS, n, 3, 7)     -- x, y, r
  ```
- Orbits and rings from one unit circle. Make the points with `xform`, then draw the segments `x0, y0, x1, y1` as lines. A dash of `4 + 4 * 256` makes a dotted orbit, and the phase runs on from one segment to the next:

  ```lua
  drawlist("line", SEGS, n, 4, 7, 4 + 4 * 256)
  ```
- A town of quads, a HUD of boxes and rings, hatched darkness. A record of `shapelist` carries the shape, its color and its pattern, so one list holds mixed shapes and patterns in drawing order:

  ```lua
  -- kind, color, pattern, flags, x0, y0, x1, y1, x2, y2, x3, y3
  L[0], L[1], L[2], L[3] = SHAPE_QUADFILL, 7, 0x5a5a, SHAPE_OUTLINE    -- a quad fill with the pattern 0x5a5a and an outline
  L[4], L[5], L[6], L[7], L[8], L[9], L[10], L[11] = 10, 10, 60, 14, 56, 40, 8, 36
  shapelist(L, 1)
  ```
- `SHAPE_HALO` (4) draws a halo of paper around a shape (a mark readable over hatching) and `SHAPE_PAPER` (2) clears the shape's area first, so a pattern shows as ink and paper and not as ink over what was there. `SHAPE_OUTLINE` (1) adds an outline in the record's color after a filled shape. The kinds are `SHAPE_PSET` 0, `SHAPE_LINE`, `SHAPE_RECT`, `SHAPE_RECTFILL`, `SHAPE_CIRC`, `SHAPE_CIRCFILL`, `SHAPE_OVALFILL`, `SHAPE_TRI`, `SHAPE_TRIFILL` and `SHAPE_QUADFILL` 9 (the numbers 0 to 5 are those of the `DLIST_*` kinds of `drawlist`).
**Weighted random picks and a normal distribution.** `rnd(t, weights)` returns `t[i]` with the probability `weights[i] / sum`: `rnd({"coin", "gem", "key"}, {70, 25, 5})`. The weights are a table (from 1) or an `array()` (from 0) with as many entries as `t`, none negative (an error otherwise). All weights 0 give nil. One call draws one number from the generator, and nothing when the result is nil, so a replay with the same `srand` seed gives the same picks. `rnd_normal([mean = 0], [sd = 1])` returns a normally distributed number (the Box-Muller method) and always draws two numbers: `rnd_normal(10, 2)` is about 10 give or take 2. Both are Lua only. On the chip model `rnd(t, weights)` costs 400 units plus 400 an element (1.6 us) and `rnd_normal` 7400 units (30 us).

**Recipes for what has no function of its own.** Each one runs in `engine/tests/rnd_checks.lua`.
- Neighbor smoothing (a stencil of the four cells that touch, not the nine of a 3x3 window) of a grid `src` of width `W` and height `H`, both `i16` arrays. Add the four neighbors of every cell into a temporary, scale and limit it: `for _, d in ipairs({-1, 1, -W, W}) do tmp:add(src, 1, W + 1, (H - 2) * W - 2, 1, W + 1 + d) end tmp:mul(0.25) tmp:clamp(0, 60)`. `tmp` must start as zeros. The first and last column of a row read the neighboring row, so use only the cells inside the border. On 60 x 50 cells this is about 12 times faster than a Lua loop.
- Connected components (labels) of a mask `m` of width `W`: copy the mask into an `i16` array and flood every cell that is still 1 with its own number, 2 and up: `lab:copy(m) local n = 0 while true do local i = lab:find(1) if not i then break end n += 1 lab:flood(W, i % W, i \ W, n + 1) end`. `n` is the number of components, a cell of component `k` holds `k + 1` and an empty cell holds 0. Pass `true` as the last argument of `flood` for diagonal neighbors.
- Dot and cross products are `ax * bx + ay * by` and `ax * by - ay * bx`. A call would cost more than the arithmetic.
- `remap`, `invlerp` and a scalar `wrap` are one line each: `t = (v - a0) / (a1 - a0)`, `b0 + (b1 - b0) * t`, and `lo + (v - lo) % (hi - lo)`. `lerp(a, b, t)` and `clamp(v, lo, hi)` are functions.
- A pixel-exact hit between two sprites: test the boxes first with `rect_hit`, then compare the overlapping rows of the two sprites with `sget` (or the bytes of a sheet) only for the pairs that passed.
- Triangles of a polygon are not needed: `polyfill` fills any polygon.
- Pathfinding on a graph (not a grid): `astar` works on a grid with a `cost` array, which `a:gather` can build. A game with a real graph keeps its own heap in Lua.
- Sorted indices (`argsort`) and the best k: `a:sort` on records returns the records in order, and `a:gather` follows an index order.
- The nearest objects to a point: `segs_circles` with zero-length segments answers point-in-circle, `overlaps` lists the pairs, and `a:select` over a distance array that a Lua loop fills picks the closest.

**Juice in detail** (engine/core/fx_*.c; the short list is in ai.md). Everything is deterministic and uses its own random stream, so `rnd()` in your game is not changed by an effect; durations are update frames of your game (30 or 60 per second), kind defaults are written for 30 fps and scaled, so a 60 fps game looks the same.
- `emit(kind, x, y, [n], [opts])` returns the number made (0 for an unknown kind; at most as many per call as the pool holds; at most 1024 live particles, 64 on the small board; new ones replace old when full). `opts`, all optional, in px, frames of your game and turns (0 right, 0.25 up, like `sin`/`cos`): `speed` (fastest, px per update), `angle` and `spread` (cone width in turns, 1 = all round), `gravity` (px per update squared, negative rises), `friction` (the factor the velocity keeps each update, as in `vec_collide`: 0.9 = loses 10%), `life`, `size` (radius or side), `w`, `h` (spawn rectangle), `vx`, `vy` (added velocity: pass the owner's speed for a trail), `shape` (`"pixel" "dot" "disc" "line" "rect"`), `fade` (`"none" "shrink" "dither" "blink"`), `color` (0 = paper particles, for dark areas), `screen = true` (ignore the camera). Examples: `emit("sparks", x, y, 10, {angle = 0.25, spread = 0.3})` a fountain; `emit("trail", ball.x, ball.y)` each frame behind a moving object; `emit("rain", 0, -4, 3, {w = SCREEN_W, screen = true})`.
- Kinds: `explosion` (24 shrinking discs), `sparks` (12 streaks falling), `dust` (6 growing dithered puffs rising), `smoke` (slow big puffs), `debris` (8 squares falling), `confetti` (30 fluttering dots, long life), `trail` (one fading disc), `rain` (streaks), `snow` (swaying dots). Cost in the chip model: 4 pixel units per live particle per update plus the pixels drawn.
- Layers: effects are drawn after `_draw` with the camera your `_draw` left set (after `camera()` that is screen space). `particles()` draws particles and popups at that moment instead (inside `camera(x, y)` for a world that scrolls, before the HUD); it replaces the automatic draw for that frame. Shake moves the whole frame including the HUD.
- `shake` amount is at most 64 px and frames at most 120; a weaker call does not cut a stronger one short. `freeze` is at most 60 updates; a button pressed while frozen is lost, so keep it short. Tweens and `transition` callbacks do not run while frozen.
- `tween(obj, field, to, frames, [ease], [done])` writes `obj[field]` from the current value to `to` (exact at the end); a new tween of the same field replaces the old; `tween_stop(obj, [field])`; `done(obj)` runs once. Names accepted by `ease`/`tween`: easings.net with any spelling (`easeOutBack`, `out_back`, `OutBack`, `backOut`), `linear`; a name without direction (`"quad"`) is in-out; an unknown name is linear with one console note.
- `transition(kind, frames, [f])`: the first half covers the screen with ink, `f()` runs in the update where it is fully covered, the second half uncovers; also `transition("iris", 30, f, x, y)` closes towards (x, y). `fx_clear()` stops every effect, tween and timer of `after` and `every` (call it when you switch screens).
- Effects draw on a copy of the frame and the copy is put back, so a game that never calls `cls()` does not keep particles, text or a shifted picture.

**Music in detail** (engine/core/audio_seq.inc and its parts; one sequencer, time counted in audio samples at 22 050 Hz, so tracks never drift and the frame rate does not matter). Several ways in, all through `music(x, [loop])`:
- MML text (ai.md). `v0..15` volume; spaces and `|` are ignored; an unknown letter is skipped. Every track of `music{}` starts at the same instant; `tempo` is its starting `t`. `music_tempo(bpm)` changes the speed of a playing song (its first tempo becomes `bpm`).
- `music{events = {{at=0, track=1, hz=440, ms=120, vol=1}, ...}}` for a program that already has its own note list (a port): `at` and `ms` in milliseconds (`unit="samples"` for exact sample counts), `vol` 0..1. `{at=.., track=.., hz=.., vol=.., reg=true}` sets pitch and volume of a track's voice (or starts it): a Game Boy style register write; `hz=0` releases; `{at=.., track=.., wave=..}` changes the wave of a sounding voice (duty rotation); `loop_at=ms` is the loop point of the whole list. Describe the tracks with `tracks={{wave="tab1", ...}}`; events and MML may be mixed. `wave_table(slot 0..3, 16 bytes)` sets a 32 x 4-bit wave (high nibble first), played as `wave="tab0".."tab3"` (also in `sfx{}`); `voice_stop(i)` silences sfx voice i at once.
- One instrument per note, 255 slots: `music{instruments = {[40] = {wave="saw", vol=0.5, attack=2, decay=40, sustain=0.6, release=80}, ...}, events = {{at=0, track=1, hz=440, ms=120, inst=40}, ...}}`. Slot N (1..255) takes the same fields as a `tracks` entry; slots 1..16 are also the instrument of tracks 1..16, and an event without `inst` (or `inst=0`) plays its track's own. A `reg=true` event with another `inst` than the one that sounds restarts the voice with it. Raw calls: `music_inst(slot, 12-byte block)`, `music_note(track, at, hz, dur, vol, [inst])`, `music_reg(track, at, hz, vol, [inst])`. The tracker grid takes `inst 1..255` too (an instrument above 99 is written in the full four-field cell, not the short form).
- Long songs, events read while playing: `music{stream = data("song.ev")}` or `music_stream(data("song.ev"))` between `music_begin` and `music_go`. The data is a list of 8-byte records, little endian. `music_stream` copies it into the memory of the program (8 bytes a record until the next song, against 12 for an event), so a song with a pitch write every frame stays small, and the string or blob may go afterwards. With no room for the copy it returns -1 and `music_error()` says so. A record in Lua is `string.pack("<I2BBBBI2", dt, track - 1 | op << 4, vol, inst, aux, hz * 4)`. `dt` = samples since the previous record (0..65535; the first: since the start), `track` 0..15, `op` 0 note on (it sounds until op 1), 1 release, 2 register write (pitch and volume, as `reg=true`), 3 wave change (`aux` 0..10), 7 nothing (a rest longer than 65535 samples is several), `vol` 0..255, `inst` 0 = the track's own or slot 1..255, `hz*4` quarter hertz up to 16383 Hz. Records are in time order. One stream per song; it plays beside `events` and `tracks`. A wrong record gives `music_stream: record N has ...`.
- The tracker grid, a text a model can write line by line (`music(text)` takes it when the first word is `tracker`; `music{grid=text, loop=true}` too).
  - Header words, one or more per line, any order: `tempo 125` (beats per minute), `rows 4` (rows per beat; a row is 60 / (tempo * rows) s), `speed 6` (ticks per row, the unit of the effects), `loop`. Defaults 120, 4, 6. `tracker tempo=125 rows=4` on the first line works too.
  - `inst N wave=sq50 vol=0.7 attack=2 decay=40 sustain=0.6 release=80 vibrato=3 vibrato_rate=6` (N 1..255; the fields of `sfx{}`; `vol`, `sustain` 0..1; `wave` also `tab0..tab3`), or `inst N @guitar vol=0.5`, a shared instrument (ai.md; all 50 with their ranges: docs/api.md "Shared instruments"). It has its own envelope, `vol` is its only field, and the two kinds mix in one song. The effects below work on it. No `inst` lines: every instrument is `sq50`, vol 0.27.
  - `pattern name` starts a block of rows (no name needed for one pattern). A row: channels separated by `|`; each channel `note inst vol fx`, e.g. `C-4 01 v40 A0F`. Note: `C-4` is middle C (261.6 Hz, as MML `o4 c`), `C#4`, `Eb3`, `===` release, `^^^` cut, `...` none. Inst: `01`..`99` or `..` (the channel keeps its last). Volume: `v0`..`v64` or `...`. Effect: command letter and two hex digits, or `...`. A row number before the first `|` is ignored. Up to 16 channels; every row has as many channels as the first. Cells may be written without spaces as OpenMPT copies them (`C-501v40A0F`); a pasted OpenMPT pattern needs `inst` lines.
  - `order a b a` (names or numbers, written after the patterns) is the song order; default: the patterns as written, once. `end` stops reading.
  - Effects (MOD/XM numbering): `0xy` arpeggio (x and y semitones), `1xx` / `2xx` pitch slide up / down (xx/16 semitone per tick), `3xx` slide to the new note, `4xy` vibrato (x speed, y depth), `Axy` volume slide (x up, y down), `Bxx` jump to order xx (back to an earlier place = the song loops), `Cxx` volume 0..40 hex, `Dxx` next pattern, row xx (decimal digits), `Fxx` speed below 32 (hex 20) else tempo, `ECx` cut after x ticks, `EDx` delay x ticks. Others stop the song with a message.
  - A mistake gives one console line `music: tracker line 7, channel 2: cannot read "X-9" - the note is like C-4, ...` (and `music()` returns `false, message`). Limits: 255 patterns, 1024 orders, and the memory of your program: a song takes 12 bytes an event (a note is two events), and a song that does not fit says "out of memory for music events".
- A real module file: `music(data("song.xm"), true)` or `music{module=data("song.xm")}` plays MOD, XM or S3M (found by their tags), up to 32 channels. The song is yours to ship in a blob. An XM instrument named `@gtr`, `@lead`, `@kick` ... without samples is a shared instrument too (the first names of the table in docs/api.md), so the blob has only the notes. A module takes about 2 to 6 times its file size of your program's memory while it plays, and one that does not fit says so. `music_mute(channel)` mutes a channel; `music_pos()` is the time into the song; the 16 synth tracks and a module do not play together (a new `music` replaces the old).
- Cost on the chip model: a sounding synth voice or music track costs 300 ns per 22 050 Hz sample, a module channel twice that: 10 tracks are about 7 % of one core (on the S3 they run on the second core and do not count in the frame).

**Checking your game** (the same commands in the `tiny9` CLI and in the console page opened with `?debug=1`; the full list is `help`). Run the game and look at it instead of guessing: `tiny9 -c "load game.lua; press right 30; screen; peek player.x; report"`. `load` starts the game, `run N` / `press right+a N` advance N updates, `screen` prints the 1-bit screen as 100 x 60 characters (each 4 x 4 pixels, ` .:-=+*%#@` from empty to full ink; `screen full x y w h` gives single pixels), `peek expr` prints a value from your game (`peek #enemies`, `peek player.x, player.y`), `poke lives 0` or `poke p.hp 0` sets a global or a field of a table (to reach the game-over screen at once), `save a` and `restore a` return to an exact moment, `report` gives one verdict line with the problems, the engine's warnings and the chip cost, `shot f.png` writes a PNG, `pack` makes the share link. A game that fails to load, calls a missing function or stops with a runtime error says so in `report` and `log`. In the console page: `?debug=1` adds a panel with a command line, pause / step, save / restore, a watch list and the text screen, and `window.tiny9.command("run 60; peek x")` returns the same text; `<page>?debug=1&run=run+300%3Breport#cart=...` runs a script by itself and writes the report into the page and the verdict into the tab title.

**Pictures from an image model (title screens, backdrops, big sprites).** A reader with ChatGPT or any image model can ship a drawn picture; the console turns it into a 1-bit sheet blob. Use it for a title or game-over screen and for a backdrop of a menu; never behind the play field, where a picture makes the field harder to read.
- Ask the image model for (replace GAME): `Black and white 1-bit pixel art for the video game GAME: <what the picture shows>. Landscape, 5:3 (for example 1500 x 900), pure black ink on a pure white background, thick clean outlines, dotted shading like early Macintosh and Game Boy games, high contrast. No color, no gray gradients, no anti-aliasing, no text, no frame, no copy of an existing character.` For sprites on a transparent ground add `one separate sprite per cell of a 4 by 2 grid, wide white gaps, white background`. Ask 2 or 3 times and keep the cleanest picture.
- Convert it (every way is the same converter, `cli/src/i2s.c`): the page box "Image converter" (https://ablazered.github.io/tiny9/#picture: "Choose an image", look at the preview, change the dithering, "Save image", then "Copy for the AI" gives the text that tells the game-writing model the sheet name and size; the game that names it with `data("name")` carries the image in its cart); or `tiny9 image title.png --size 400x240 --method bayer -o blobs/title.sheet --preview prev.png`; or `engine/tools/img2sheet.py` (same options, and it opens GIF, WebP, progressive JPEG with Pillow). The answer is the line to use: `sheet(1, data("title.sheet"), 400, 240)`. The file holds the ink plane then the mask plane (1 = opaque), rows padded to bytes, left pixel in the top bit: exactly what `sheet(i, bytes, w, h)` reads.
- Draw it: `function _init() sheet(1, data("title.sheet"), 400, 240) end`, then in `_draw` `sheet(1) sspr(0, 0, 400, 240, 0, 0) sheet(0)` (the sheet is a slot; `sheet(0)` is the default one). The picture is never redrawn by hand: one `sspr` per frame, or draw it once into a `target()` sheet. `tiny9 check game.lua --blob-dir blobs` and `tiny9 pack game.lua --blob-dir blobs` give the game its `data()` files (every file of the folder is a blob named like the file; `engine/tools/pack.py --blob-dir` does the same); without `--blob-dir`, `data("title.sheet")` is nil in the check.
- Options: `--size WxH` (or `--width`, `--height`; no size: as large as fits 400x240 with the aspect kept), `--fit contain|cover|stretch` (all of it with bars of paper / fill and cut / distort), `--crop X,Y,W,H`, `--method`: `bayer` ordered dots, regular like the DOS ports, best for backdrops; `fs` Floyd-Steinberg, smoother, noisier; `outline` unsharp mask + Floyd-Steinberg + dark pixels kept solid, best for sprites and line art; `thresh` plain black and white, with `--threshold`; `--contrast 1.3 --gamma 1.2 --bias N` and `--autolevel` (the darkest and brightest 1 % are stretched to black and white by default), `--invert`. Transparency: `--transparent none` (opaque, paper where white), `alpha` (the picture's own transparency), `white` (white connected to the border is clear, white inside a figure stays paper: sprites drawn on a white page), `paper` (every white pixel is clear, one plane), default `auto` (alpha when the file has any). `--tile 16x16` sets the tile size (the canvas grows to whole tiles; the Lua line then carries it); `--grid 4x2 --tile 16x16` cuts the picture into 4 by 2 equal cells, each fitted into one 16x16 tile: tile n of the sheet is cell n in reading order, and `spr(n, x, y)` draws it. A sheet is at most 4096 x 4096 and 1 048 576 pixels; 400 x 240 is 24 000 bytes (a bayer backdrop of that size packs to about 4 KB in the cart).
- A 1-bit picture of a 1500 x 900 drawing is a loss: fine lines become dots. Look at the preview, try `bayer` and `outline`, raise `--contrast`, and prefer pictures with large shapes and thick outlines over detail.

**Help texts in detail** (the short form is in ai.md "Help and capabilities"; code: engine/core/help.inc; cart format: docs/cart.md "Help texts")
- Where: the comment lines at the top of the file, before the first line of code; blank lines are allowed, `--[[` is not a header. A key is `how` or `controls` (any case) followed by `:`. A field continues on the next comment lines that have two or more spaces (or a tab) after `--`; the lines are joined by a line break. A continued line may itself read `Drag: shift in the green` (an indented line is always text of the open field). A blank line, an unindented line with another `key:` (`name:`, `id:`) or an ordinary comment ends the field. A key given twice is read once.
- Limits (bytes of UTF-8): how 480, controls 240. Longer text is cut by the engine (`report` says so) and refused by `pack.py`. The font has Latin with accents, Cyrillic (also Ukrainian, Belarusian, Serbian), Greek, common typography and the button icons; other characters show as `?`. Keep each sentence short: the screen is 66 columns wide on 400 x 240, 40 on 240 x 240 and 21 on 128 x 64, and it scrolls.
- Controls grammar: entries `BUTTONS=action` separated by `;`, `,`, a line break, or just a space before the next button (`A=double jump B=fire` is two entries). `BUTTONS` is one or more of `left right up down a b x y start select dpad` joined by `/` or `+`, shown as icons (`←/→`, `Ⓐ`, `Ⓑ`, `Ⓧ`, `Ⓨ`, `START`, `SELECT`, `dpad` is four arrows). Text before an unknown `word=` is shown as it is.
- `controls{...}` takes a table (keys are the same `BUTTONS` strings, values the action; shown in the order of the buttons) or one string. It is the text of the screen at that moment; a game with modes calls it again on every mode change. It does not change which buttons work.
- The screen: title bar "How to play", then controls (icons in a column, action wrapped beside them), then how as a list (Ⓐ..Ⓨ plate, `•` or the item's own first glyph; each line is one item); scrolled with UP / DOWN (one row) and LEFT / RIGHT (a page); A, B or START go back. A game without the texts shows "This game has no description." and `tiny9 check` warns.

**Settings and difficulty in detail** (the short form is in ai.md "Help and capabilities"; code: engine/core/hints.inc; cart format: docs/cart.md "Difficulty")
- The rows of Settings in the menu `≡`: Difficulty (when the game declares names and calls `difficulty()`), Volume (everything), Music (the sequencer and module player: `music(...)`, `music{...}`), Sounds (the 8 sfx voices: `sfx`, `tone`), Invert screen, Brightness (a device with a backlight), Picture (a game that uses `blit_pal`), Language, CPU load, Button hints, Colors (a color panel). Each sound level is 0..10, default 10, saved on the device, and applied in the mixer after your volumes: `vol` in `sfx{}` and `music_vol` stay the game's own mix and are multiplied by the player's levels. Do not read or draw them; there is no function for the levels on purpose.
- `-- difficulty: names`: 2 to 5 names of 1..16 bytes (up to 64 bytes in all); names are separated by spaces or commas (no space inside a name); a continued line (`--   hard`) is joined. A list that breaks these limits is dropped (`report` says so, `pack.py` refuses). The record in the cart is 0x07.
- `difficulty()`: the chosen index, 0 for the first name; 0 when no names are declared. The choice is stored under the game's `-- id` on this device; a game started for the first time gets the middle name (index `(n-1)/2`: `easy normal hard` starts at 1, two names start at 0). It is read at any time and may change between two frames while the menu is open; a game that keeps state per run copies it at the start of a run.
- Not provided, on purpose: screen shake on/off, text speed, button swap. A game that needs one keeps it as its own line (`menuitem`).

**Button hints in detail** (the short form is in ai.md "Help and capabilities"; code: engine/core/hints.inc, engine/core/help.inc)
- `hints(t, [opts])`: `t` maps keys to labels. Keys (any case): `a b x y`, `lr` (left/right), `ud` (up/down), `dpad`, `left right up down`, `start select`; an unknown key is skipped with one console line; a value that is not a non-empty string is skipped. The strip draws A, B, X, Y first, then the d-pad keys, then START and SELECT, whatever the table order. `opts` is the string `pin`. `hints()` or `hints{}` clears the labels. It draws only for a program that declares the zone: `-- hints: yes` among the first comment lines of a Lua program (same place as `-- how:`), `engine/tools/pack.py --hints` for a WASM cart (cart record 0x0B, docs/cart.md "Hint zone"); `tiny9 check` says when `hints()` is called without it.
- A label is cut to its first 2 words (and 23 bytes); `tiny9 check` reports the first longer one. Calling `hints` with the content already shown changes nothing, so the 4 s timer is not restarted by a call every frame; any other content (also another `opts`) shows the strip again for 4 s.
- The zone: `TC_HINTS_ZONE_H` = 12 rows at the bottom of the display, reserved for the whole run of a program that declares hints. Its screen is the display minus those rows from the first line of `_init` on (`width()`, `height()`, `SCREEN_W`, `SCREEN_H`; `screen(w, h)` and the whole-number scale fit inside them, a smaller screen is centered in them), a program never draws into the zone and `screen(w, h)` of the whole display is refused. A program without the declaration has every row and no zone. On a display no taller than 12 rows there is no zone.
- Drawing: after `_draw`, the effects and the present, into the physical picture (it is not in the frame buffer: `pget` never sees it). Font 0 at every display size; each entry is the wide icon (2 cells), 2 px, the label, 3 px apart, from the left; entries that do not fit before the battery are left out from the right. The battery icon (17 x 7 px, four segments, a bolt on the charger; the segments follow the board's `power.empty_mv`..`full_mv`, blinking without segments at or under `low_mv`) is at the right edge when the board measures the battery and the host can read it. The zone is also in the picture behind the system menu.
- Timer: the labels show while pinned; else for 4 s after the content changed and again after 6 s with no button held; hidden at once when the player holds a button after that. The zone stays (the picture does not grow back), only its labels go.
- The player can turn the labels off (Settings, "Button hints", stored per device); the zone and the battery stay. Every program starts with no hints.
- WASM: `hints_begin()`, `hint(key, label)` (0, or -1 for an unknown key) for each entry, then `hints_show(flags)` with `HINTS_PIN`.
- `button_icon(b, x, y, [c])`: `b` is `BTN_LEFT..BTN_SELECT`, `ICON_LR`, `ICON_UD`, `ICON_DPAD` or a name (`"a"`, `"lr"`, `"dpad"`, `"start"`); drawn in the current font (2 cells wide, one cell high) and pen (`c` sets the pen as in `print`): a plate with the letter cut out in bold (A B X Y), with one or two arrows cut out (d-pad directions), a cross (`dpad`); START and SELECT are their words. Returns the x after it (WASM: the same). The plate has no halo: on a hatched picture put a paper `rectfill` behind it.

**`has(name)`: what answers true.** The name is the name of the group of the API it gates. `true` on every board: `sound` (tone, sfx), `music`, `save` (dget, dset, save_get, save_put), `sheet` (sheets and maps), `array`, `algo` (life, noise, astar, distmap, raycast, fov, overlaps, flood), `fx` (emit, shake, freeze, tween, transition), `data` (data() blobs). In WASM `sheet`, `array`, `fx` and `data` give 0, because those functions are Lua only. `false` always: `mouse`, `touch`, `keyboard`, `pointer` (no pointer exists, `stat(30..39)` is not there either; text comes from the system keyboard, `kbd_open` and `kbd`, which every board has and which `has` does not report). `mic`, `modem`, `wifi` and any other name that is not a function are false too. `has("fast")` is for WASM programs (see "Heavy C programs"). An ordinary function name (`rectfill`) gives true and one console note, because the function exists; do not rely on it.

## Memory of a big program: heap and pool

A Lua program's compiled code (instructions, constants, line information) is stored in the board's pool when the program loads, not in the Lua heap. The heap (`heap_kb` of the board) holds the program's data, its strings and about a third of its compiled code (the function records and string constants). A program needs nothing in its source for this: write the game as usual. `tiny9 check` prints `memory` in the report (`heap_peak_kb`, `pool_used_kb`, `code_in_heap_kb`, in the sizes of the device) and fails a program whose heap peak is over the board's heap. Code that does not fit the pool stays in the heap (`code_in_heap_kb`) and counts in that peak.

The names of local variables and upvalues are not kept. An error message says `upvalue '?'` for a local, and a call of a nil local says its line. The file name and line numbers are unchanged, and names of globals and fields are kept. A first comment line `-- debug: names` keeps the names while the program is being debugged; remove it for the release, because the names cost heap (about 100 KB for a 500 KB program).

## More data than the cart holds

A game with more data than fits next to its code ships it as data carts of its own (`pack.py --type data --target GAME_ID --name "Part 2" --blob-dir DIR OUT.t9`). `data("name")` finds a name in the game's own blobs first, then in those carts; `data()` lists all names. Only the blob you ask for is unpacked, and only one at a time is held: read what you need into your own arrays or strings (`array(n, "u8", blob)`, `blob:sub(i, j)`) before asking for the next, because the earlier blob then becomes an error to use. A blob and its cart together must fit the board's data window (`body_kb`, 1216 KB on the example board); the refusal names the blob. Check a name with `data()` first when the cart may not be installed (`data("name")` gives `nil` and one debug note for a name nobody has).

## Sound from samples (a synthesizer, an emulator, a tracker of your own)
`pcm_push(samples)`: int16 little-endian mono samples at `PCM_RATE` (22050 Hz), a Lua string or a WASM buffer, into a ring of `PCM_RING` (1024) samples that plays beside the sound effects; it returns how many samples fitted. `pcm_free()` is the room left. Each update, push `PCM_RATE // fps * 5 // 4 - (PCM_RING - pcm_free())` samples (a frame and a quarter in the ring): no gaps, about one frame of delay. An empty ring is silence. A program in C that pushes a short click: `examples/c-example/main.c`.

**Heavy C programs (WASM): `--compiled` and `has("fast")`.** A game in Lua or in light C needs nothing of this. A C program that an interpreter runs too slowly (textured 3D with its own renderer, a port of a PC game) is packed with `pack.py --type wasm --compiled --id mygame --name "My game" game.wasm mygame.t9` (`engine/tools/pack.py`; `tiny9 pack` packs Lua games). The page then runs it with the browser's own WebAssembly engine at full speed. On an ESP32-S3 it needs machine code in the cart as well: `pack.py --add-aot esp32s3 IN.t9 OUT.t9` adds it (`docs/cart.md`, "Machine code"). `tiny9 check` gives such a program an estimate with a low and a high bound, so check the speed on the board. In the program `has("fast")` is 1 when a frame has time to spare (machine code on a board, the browser's engine on the page) and 0 when it is interpreted. It is known in `init` and does not change: use it to choose the detail of the picture.

**Emulators and interpreters (WASM).** `set_fps(fps)` takes any whole rate from 30 to 60: 50 for a PAL or Dendy machine (the frame budget is 20 ms, `tiny9 check` and the page judge frames against 1000 / fps), 60 or 30 otherwise. `late()` is the number of updates run since the last draw ended, the running one included: 1 on time, 2 or more when the engine is behind its clock, so an emulator can skip the rendering of an update (keep running the machine for its sound) while it is behind. `clock()` is the wall clock in seconds since 1970, 0 when the host has none (the page has one, the `tiny9` tool and most boards do not): use it for a real-time clock chip of a machine, never for pacing. `data_read(name, off, dst, len)` reads a range of a data cart of your own program by its cart name (a BIOS installed once as a data cart `bios`: `pack.py --type data --target ID --name bios --no-compress bios.bin`; a body stored raw is read straight from flash and takes no memory, a deflated one is inflated whole into the data window first), and `data_read("", off, dst, len)` reads the cart you were started with. A data cart whose file would be larger than the cart file window after deflate (448 KB on the ESP32-S3 boards) is packed raw with flag 64 by `pack.py` and `tiny9 pack` (a ranged data cart, `docs/cart.md`): the launcher then gives your program no body, `cart_start(len)` is called with the size of the file and `cart_buffer` is not called, so a program that wants such files reads them with `data_read("", off, dst, len)`. It returns the bytes copied, 0 past the end, -1 when there is no such cart.
