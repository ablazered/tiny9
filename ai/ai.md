# Tiny9 console: write one Lua game that runs on the first try

You write ONE Lua 5.4 file for the Tiny9 console, which uses a PICO-8-style API. The file is loaded exactly as you write it and nobody will send you error messages to fix, so follow this spec literally and use only the functions listed in section 4.

## 1. Hard facts

- Screen: **`SCREEN_W` x `SCREEN_H`** pixels: 400 x 240 on the default board, other boards range from 128 x 64 to 480 x 320; never hard-code either number, lay the game out from the two constants. A game whose layout is fixed to one size (for example a 400x240 picture) declares it with `-- screen: 400x240` among the first comment lines (or `pack.py --screen 400x240`): the console then gives the game exactly that screen from `_init` on, centered on a taller display, and refuses it on a display that is smaller. A game without the line has the whole display, whatever its size. A game that lays out from `SCREEN_W` / `SCREEN_H` (the right way) declares `-- screen: min 400x240` (its smallest screen): it gets the whole display, a smaller display refuses it, and `tiny9 check --sizes` runs it on 400x240 up to 640x480 and reports what a size breaks (drawing and text past an edge, an empty band, a slow frame). `screen(w, h, [border])` asks for a smaller screen, centered, and raises an error when the size does not fit the display (nothing changes, so read `SCREEN_W` and `SCREEN_H` first); `border` (a color 0..15 or a 16-bit `fillp` pattern) fills the margin around it, default paper. Origin top-left, y grows downward. It is NOT 128 x 128.
- **1 bit per pixel.** Colors 0..15 are accepted, but the screen shows only ink or paper. 0 = paper (background), 7 = full ink. Other colors are mapped by their PICO-8 brightness:
  - Fills (`cls rectfill circfill ovalfill`) become a dither of ink dots. Ink density: 0 = 0%, 1 = 19%, 2 = 31%, 3/5/8 = 38%, 4 = 44%, 13 = 50%, 11/12 = 56%, 9/14 = 69%, 6 = 81%, 10/15 = 88%, 7 = 100%.
  - Lines, outlines, pixels and text are solid: colors 2..15 = ink, colors 0 and 1 = paper (drawing with them erases). Use 7 for anything that must be seen.
  - Ink over ink is invisible. Put a color-0 `rectfill` behind text or sprites that sit on a dithered fill. Tell things apart by shape, outline and dither density, never by hue.
- Buttons are indices 0..9 (constants `BTN_LEFT BTN_RIGHT BTN_UP BTN_DOWN BTN_A BTN_B BTN_X BTN_Y BTN_START BTN_SELECT` hold them). One player only. **Most games need only 0..5**: use the d-pad and A/B.

  | index | button | PICO-8 / position |
  |---|---|---|
  | 0 1 2 3 | left, right, up, down | same as PICO-8 |
  | 4 | A (right face button) | PICO-8 "O" |
  | 5 | B (bottom face button) | PICO-8 "X" |
  | 6 | X (top face button) | optional, TIC-80 position |
  | 7 | Y (left face button) | optional, TIC-80 position |
  | 8 | START | optional |
  | 9 | SELECT | optional |

  Use 6..9 only when the game really needs more than two action buttons; pause is the console's MENU button, so START is free for the game, and START+SELECT held together is the game's too (only a device without a MENU button opens the menu that way; the web page and boards with a MENU button never do). The screen shows the X and Y buttons only while the game reads `btn(6)` / `btn(7)`, so a game that never asks about them keeps a simple pad.
- Input is only the 10 buttons. There is no mouse, touch, pointer or keyboard to read, and there never will be: `stat()` has no mouse, `mouse()` does not exist. Text (a name, a word, an answer) comes from the system keyboard: call `kbd_open` (section 4, Input) and never draw a letter grid of your own.
- Entry points: `_init()` once, `_update()` at 30 fps (or `_update60()` at 60 fps), then `_draw()`. Use `_update` unless the game needs 60 fps (`set_fps(n)` sets any whole rate from 30 to 60). The screen is not cleared for you: call `cls(0)` first in `_draw`. Optional `_sleep()` (WASM: export `sleep`) is called once before the console hibernates: free caches you can rebuild; the game continues after the wake.
- Lua 5.4, numbers are 32-bit (int32 / float32); integer literals multiply as int32 and wrap past 2^31 silently, so write big constants as floats (`600000.0`). PICO-8 shortcuts work (`+=  -=  *=  /=  %=  ..=  !=  \` integer division), plain Lua syntax always works too. Write ordinary `if ... then ... end` blocks.
- Forgiving runtime: calling an unknown global function does nothing, and a Lua error skips that frame (a small "!" flashes top-right). Never rely on this.
- One file, no `require`, no external images, sounds or data, no `load`, no `peek/poke`. Strings: UTF-8. The font draws ASCII, Latin letters with accents (Latin-1 and Latin Extended-A: `naïve`, `Pokémon`, `Łódź`, `Čeština`, `Zürich`, `ğ ı ş ș ț`), Cyrillic (Russian, Ukrainian `і ї є ґ`, Belarusian `ў`, Serbian and Macedonian), Greek, typography (`— – “ ” „ « » … • ° ± × € £ ¥ © ® ™ §`), Japanese kana, the common Chinese and Japanese characters (12 px wide) and the button icons; anything else (emoji) shows as `?`.

## 2. A complete minimal game

Start from this game and change it; do not begin from a blank file. A complete, richer game in one file (title, play, game over, best score, sounds, music, juice, layout from the display) is `examples/lua-example/main.lua`: copy its shape. A 1-bit 400 x 240 game is solid shapes (`rectfill`, `circfill`, `line`) and text in color 7, with the player and the enemies drawn as clearly different shapes; the player and each enemy are at least 10 x 10 px (a 4 px dot or a letter is not a character); never random dots or a blank screen.

```lua
-- name: Dodge
-- id: dodge
-- how: Each passed rock: 1 point
--   Best score is saved
-- controls: left/right=move A=restart after game over

function _init()
  best = dget(0)
  px, py, score, over = SCREEN_W / 2, SCREEN_H - 20, 0, false
  rocks = {}
end

function _update()
  if over then
    if btnp(4) then _init() end
    return
  end
  if btn(0) then px -= 3 end
  if btn(1) then px += 3 end
  px = mid(4, px, SCREEN_W - 4)
  if rnd(1) < 0.08 then add(rocks, {x = rnd(SCREEN_W), y = -6}) end
  for r in all(rocks) do
    r.y += 2
    if r.y > SCREEN_H then del(rocks, r) score += 1 end
    if abs(r.x - px) < 8 and abs(r.y - py) < 8 then
      over = true
      sfx("explosion")
      if score > best then best = score dset(0, best) end
    end
  end
end

function _draw()
  cls(0)
  for r in all(rocks) do circfill(r.x, r.y, 5, 7) end
  rectfill(px - 5, py - 5, px + 5, py + 5, 7)
  print("score " .. score .. "  best " .. best, 4, 4, 7)
  if over then
    local s = "GAME OVER - press Ⓐ"
    print(s, (SCREEN_W - text_width(s)) / 2, SCREEN_H / 2 - 5, 7)
  end
end
```

## 3. PICO-8 habits that differ here

| PICO-8 habit | On Tiny9 |
|---|---|
| 128 x 128 screen, center 64,64 | 400 x 240, center 200,120. Use `SCREEN_W` / `SCREEN_H`, never 128 |
| 16 visible colors | 1 bit, see section 1. Do not draw text in color 0 or 1 |
| `spr(n, x, y)`, sprite sheet, `map() mget() sspr() fget() palt()` | Not in this file: sheets and maps are in ai-advanced.md. Small images are simpler as `sprite{...}` and `spr(img, x, y)` |
| `sfx(3)`, `music(0)` (numbers) | No sound bank. Use `sfx("coin")`, `sfx{...}`, `music("MML string")` |
| `peek poke memcpy memset reload cstore` | Absent, see "Not on Tiny9" in section 4. Keep data in Lua tables or `array(n, "u8")` |
| Font 4 x 6 | Font 6 x 10: text width = `text_width(s)` (6 px a letter in fonts 0 and 1, 8 px in font 2), line height 10, about 66 characters per line |
| Fixed-point numbers, overflow at 32767 | float32 / int32. Use `flr()` before using a number as a table index or in `string.rep` |
| `rnd(n)` | Same: a float in [0, n). Use `flr(rnd(n))` for whole numbers; `rnd(table)` picks an element |
| `sin` and `cos` take turns, `sin` is inverted | Same: move with `x + cos(a)`, `y + sin(a)`. a = 0 right, 0.25 up, 0.5 left, 0.75 down |

## 4. API reference

**Drawing** (`c` = color 0..15, optional, defaults to the current pen; always pass it to `print` and shapes)
- `cls([c])` fill the whole screen (default 0, paper)
- `pset(x,y,[c])`, `pget(x,y)` returns 7 (ink) or 0 (paper)
- `line(x0,y0,x1,y1,[c],[w])`, `w` pixels wide with round ends
- `rect(x0,y0,x1,y1,[c])`, `rectfill(x0,y0,x1,y1,[c])` corners inclusive, any order
- `circ(x,y,[r=4],[c])`, `circfill(x,y,[r=4],[c])`
- `oval(x0,y0,x1,y1,[c])`, `ovalfill(x0,y0,x1,y1,[c])` ellipse inside the box
- `tri(x0,y0,x1,y1,x2,y2,[c])` outline, `trifill(...)` filled; `poly(pts,[c])` outline, `polyfill(pts,[c])` filled, `pts = {x0,y0,x1,y1,...}` (up to 512 points, any outline, even-odd fill); `poly(pts,false)` leaves the outline open. Fills take `fillp`.
- `rrect(x,y,w,h,[r],[c])`, `rrectfill(...)` rounded rectangle (w, h in pixels); `pal(c0,c1)` draws color c0 as c1 from now on (shapes and text; `pal()` resets)
- `print(s,[x,y],[c])` draws any value as text and returns the x after it; `text_width(s)` is the width of `s` in pixels in the current font; `\n` starts a new line; `print(s,c)` prints at the cursor; P8SCII codes work (`\f7` color, `\#0` background, `\t \r \- \| \+ \*3a`, `\^c` clear, `\^j` jump)
- `font(n)`: 0 small 6x10 (default), 1 6x12, 2 big 8x16 for titles; the font stays until changed and `font()` returns it; `print` returns the x after the text in that font, the cell is 6, 6 or 8 px wide and 10, 12 or 16 px tall. Button icons work in text: `print("Press Ⓐ")` (Ⓐ Ⓑ Ⓧ Ⓨ are the buttons A B X Y; also ✕ ≡ ◐ ★ ♥ █ ▲ ▼ ◄ ► ← ↑ → ↓)
- `textbox(s,x,y,w,[align],[c])` breaks `s` into lines of at most `w` pixels at spaces and `\n` (`align` `"left"` default, `"center"`, `"right"`), draws them and returns the height in pixels and the number of lines; `textbox_size(s,w)` returns the same and draws nothing. `text_scaled(s,x,y,sx,[c],[sy])` is `print` with every pixel sx wide and sy high (1..8 each; `sy` is `sx` when left out) for titles, returns the width drawn. `text_outline(s,x,y,[c],[sx],[sy])` is the same (scale 1 when left out) with an outline of one scaled pixel in the opposite color: the eight outline copies are drawn first, the text on top. `textstep(px)` sets the width of one letter cell (6 by default; `textstep(5)` fits 80 columns, `textstep()` back).
- `drawmode("xor")` toggles the pixels a call would draw (a cursor on any background; drawing twice erases), `drawmode("paper")` draws everything in paper (erase, punch holes), `drawmode()` back to ink; it returns the mode before. `dither(0.5)` lets only that share of every pixel written through (a 4x4 checker pattern, 0..1; fades, shadows), `dither()` off. Both apply to shapes, text, `spr`, `sspr`, `map`, `rspr`.
- `sprite_outline([on])` (no argument or `true` turns it on, `false` or 0 off; returns the state before): while on, `spr`, `sspr`, `rspr`, `sprlist`, `blit` first draw a 1-pixel paper ring around the ink of what they draw (4 neighbors), so a sprite reads over any hatching: turn it on for the player's figure when the background is busy (tiles, dots, hatching); `sprite_outline(false)` ends it. Costs 5 times the pixels of the call.
- `blit_pal(pix, w, h, stride, x, y, pal, flags)` draws a color picture of palette indices (8, 4 or 2 bits a pixel, `PAL_BPP8`/`PAL_BPP4`/`PAL_BPP2`) with an RGB palette (`0x00RRGGBB` a 32-bit entry, 256, 16 or 4 entries; `pix` and `pal` are strings or `array()`s) as 1 bit, in the picture mode the player chose in the system menu or with MENU + LEFT/RIGHT (threshold, tones 2 x 2 by luminance, which is the default, Bayer, Bayer with more contrast, Atkinson). Camera, clip, pen color and `BLIT_OPAQUE` as `blit`; `PAL_BACKDROP` draws index 0 flat; `PAL_PREFER_*` is the default mode you ask for. Do not convert colors yourself and do not add a picture switch: the engine does it, and `pget` after it reads the mode in force. Draw it every frame, because the player can change the mode at any time. Returns 0. A bad depth, size or a short buffer draws nothing and is an error in Lua (-1 in WASM) (`docs/api.md`, "Color pictures").
- `drawlist(kind, list, n, [stride], [color], [dash])` draws n records of an f32 array as `pset`, `line`, `rect`, `rectfill`, `circ` or `circfill` in one call (stars, shots, orbits, rings; `dash` makes dotted lines) and `shapelist(list, n)` draws records of mixed shapes (kinds `SHAPE_PSET` 0 to `SHAPE_QUADFILL` 9) with a color and a pattern each; same pixels as the single calls (`ai-advanced.md`)
- `terrain(h, p, n, pats, cam, [detail, m])` draws a height grid as ground seen through one pinhole camera (low flight, driving, a view over hills): `h` `array(n*n,"f32")` heights in m, `p` `array(n*n,"u8")` material 1..k, `pats` `array(4*k,"u16")` four 4x4 `fillp` patterns per material from lit to shaded, `cam` `array(CAM_FIELDS,"f32")`, set by the constants that are its indices (`cam[CAM_FOCAL] = 250`). `planet(heights, surface, pats, cam)` draws the same body from far as a sphere (u8 grids by latitude and longitude) (`CAM_LAT`, `CAM_LON` and `CAM_AZ` are in radians, the only angles of the API that are) and does not paint over the ground `terrain` drew. `terrain_top(x)`, `terrain_dist(x)` give the top row and the depth of that ground per screen column (cut sprites behind hills with `sprlist` flag 4); `cam_project(cam, gx, gz, h)` (Lua only) gives the screen point of a ground point (`sx, sy, depth`) for craft, buildings and shadows. 400 columns with 64 samples each take 84 ms on one core at `CAM_CW` 1 and 24 ms at 4, or 48 and 14 ms on two cores, and `CAM_CW` 0 picks the width for about 36 ms of the chip model. Layout of `cam`, every option and all the measured figures: ai-advanced.md "Column rendering".
- `gridview(cells, mats, w, pats, portals, cam, [tex], [panels], [seen])` draws a cell grid (Wolfenstein/Portal rooms with different floor and ceiling heights, steps, pits, windows) with walls, floors and ceilings in the same 400 columns and camera as `terrain` (`CAM_RECURSE` portals deep; the picture through a portal is exactly the direct view from the camera moved through the pair; wall <-> floor/ceiling pairs too, by a ray per pixel; `COL_EDGES` in `cam[CAM_FLAGS]` draws ink edge lines on the visible face boundaries); `gridspr(list, n, cam)` draws billboards and oriented quads cut by it; `grid_ray(cells, mats, w, portals, x, z, h, dx, dz, dh, maxs, [out], [panels])` is the first hit of a gameplay ray through the same cells and portals, `portal_transform(...)` moves points and velocities through portals (speed kept), `grid_project(...)` gives the screen point of a world point seen through a chain of portals. A chamber of 400 columns costs about 47 ms on one core and 26 ms on two (the firmware uses both) on the board at `CAM_CW` 1 (floors and ceilings are most of it): use `CAM_CW` 2 to 4, or `CAM_CW` 0 to let the call choose 1, 2, 4 or 8 from the last frame's whole cost. For a Wolfenstein-style view: `tex` (wall bitmaps: ids from `CAM_TEXMAT` on are `CAM_TEXW` x `CAM_TEXH` pictures, `sheetcols` makes them from a sheet), `panels` (8 floats each: a thin wall in a cell at an offset, slid aside: doors and push walls; `grid_ray` takes the same array as its last argument and stops at them), `COL_FLAT` in `cam[CAM_FLAGS]` (flat screen-fixed floor and ceiling, over 10 times cheaper), `seen` (the cells the rays entered; the call then draws at column width 1); ai-advanced.md "Grid walls and portals". A portal pair record is 18 numbers (a box and an optional oval for each opening; ai-advanced.md). Conventions: cell (x, z) is `cells[z * w + x]` and row 0 is the south edge (flip a text level); `cells` is exactly `w*h*2` floats and `mats` exactly `w*h*6` bytes; the heading `CAM_YAW_S`, `CAM_YAW_C` is clockwise from north; `CAM_H` is an absolute height. Details and an example: ai-advanced.md "Grid walls and portals".
- `tex3`, `cam3`, `mesh3`, `draw3` draw textured 3D models and buildings made of triangles and quads, and the engine removes hidden surfaces with a depth buffer. Take them for shapes that are neither walls on a grid (`gridview`) nor hills (`terrain`), or to put a model into one of those views. The array layouts are in ai-advanced.md "Textured 3D": read it first.
- `camera([x,y])` shifts everything drawn after it by (-x,-y); `camera()` resets. Draw the HUD after `camera()`
- `clip([x,y,w,h])` limits drawing to a box; `clip()` resets
- `color([c])`, `cursor(x,y,[c])`, `fillp(p)` (16-bit 4x4 pattern, a 1 bit leaves the pixel untouched; `fillp()` off)
- `invert([on])` swaps ink and paper on the whole screen at output (no argument toggles, `true` on, `false` off; off again at every launch)

**Sprites** (a picture is text)
- `img = sprite{"..##..", ".#..#."}` one string per pixel row, up to 256 x 256. `#` (or any other character) = ink, `.` space `0` = transparent, `o` = opaque paper. `img.w`, `img.h`. A `sprite{}` value is a picture, not a table: no `#img`, no `img[i]`; keep shapes (Tetris pieces, maps) as plain 0/1 tables and draw their cells with `rectfill`.
- `spr(img, x, y, [flip_x], [flip_y])` draws it in ink. `rspr(img, x, y, [turns], [scale], [w, h])` draws it turned by `turns` (counter-clockwise like `sin`/`cos`: 0.25 turns the right edge to the top; `atan2(dx, dy)` of a target makes a sprite drawn pointing right face it) and scaled (`scale` a number or `{sx, sy}`, negative mirrors) about its center, which is placed at x, y; `img` is a `sprite{}` or a sheet tile number (`w`, `h` in tiles). The picture is not smoothed: small ones turn roughly, draw them large or by hand.
- Create sprites once (top level or `_init`), never inside `_draw`.

**Input**: `btn(i)` held now, `btnp(i)` pressed this frame (repeats after 15 frames, then every 4, at 30 fps); `btnp(i, delay, rate)` repeats after `delay` frames, then every `rate` frames (menus: `btnp(BTN_DOWN, 12, 3)`); `btnp(i, -1)` is the press alone, with no repeat; `btnr(i)` is the release. `btn()` with no argument returns a bit mask of all ten buttons (bit i = index i); it does not make the X and Y buttons appear.

**Text entry** (a name, a high-score tag, a word, a number): `kbd_open(prompt, [default], [maxlen=16], [flags])` opens the console's own on-screen keyboard over your last frame and returns true (false if one is already open). Your game gets no `_update` or `_draw` while it is open. Ask once, then read `kbd()` in your next updates: `nil` means nothing yet, `false` means the player canceled, otherwise it is the text, once. `maxlen` is in characters (1 to 255), `flags`: `KBD_DIGITS` for a number pad (digits only), `KBD_UPPER` to start in capitals. Its keys are the letters of the player's console language plus a page of digits and signs (your game does not choose them). The last key of the signs page switches the layout to the next of the nine console languages. Do not draw a keyboard, a letter wheel or a name-entry grid yourself. A plain `tiny9 check` types `AAA123` and Done for you. With `tiny9 run --keys` the script answers it: `F text:Ann; F done` or `F cancel`, where F is the frame the keyboard opened on (`tiny9 docs input`); an unanswered keyboard stops the run with that frame named.
```lua
if btnp(BTN_A) and not asking then kbd_open("Your name", name, 8); asking = true end
if asking then local r = kbd(); if r ~= nil then asking = false; if r then name = r end end end
```

**Math**: `flr ceil abs min max mid sgn sqrt` (`min` and `max` take any number of arguments, `min(x)` is `min(x, 0)`; `mid(a,b,c)` is the middle value, `sgn(0)` is 1), `sin(a) cos(a)` (turns, see section 3), `atan2(dx,dy)` angle in turns toward (dx,dy), y down, so `atan2(tx-x, ty-y)` is the heading to a target and `atan2(0,-1)` is 0.25 (up). `rnd(n)`, `rndi(n)` (a whole number 0 to n-1, the same call in WASM), `rndi(a,b)` (a whole number from a to b, both included: `rndi(1,6)` is a die), `srand(n)`, `band bor bxor bnot shl shr rotl rotr`, operators `& | ^^ ~ << >> >>> <<> >><`, `\ // % ^`, `x op= y`, and the `math.*` table.

**Tables and strings**: `add(t,v)`, `del(t,v)` removes the first equal value, `deli(t,i)`, `count(t)`, `foreach(t,f)`, `all(t)` (use as `for v in all(t) do`; deleting the current item inside the loop is safe), `#t`, `ipairs`, `pairs`. Strings: `sub(s,i,j)`, `tostr(v)`, `tonum(s)`, `split(s,sep)`, `chr(n)`, `ord(s)`, `..`, `#s`, `string.format`.

**Sound**
- **Make the game's own sounds.** The main actions (jump, shot, hit, pickup, step, push) and the big moments get sounds made for this game with `sfx{...}` (next line): pick the wave, pitch, slide and length that fit its character, heavy or light, soft or harsh. The stock sounds below are the same in every game, so use them only for menus and small things.
- Stock sounds: `sfx("coin")`. Names: `coin pickup jump hit hurt explosion laser shoot powerup blip select`; aliases: `explode death win gameover click beep step bounce bonus fire menu`. An unknown name plays `blip`.
- `sfx{wave="sq50", freq=440, slide=0, ms=150, vol=0.8}`. wave: `sq12 sq25 sq50 sq75 tri saw noise`. Also `attack decay release` (ms), `sustain` 0..1, `vibrato` (percent), `vibrato_rate` (Hz). `sfx(-1)` is silence. Two or three layered calls make a richer sound (a short `noise` and a falling `tri` for a thud), and `sfx_at(n, {...})` plays one `n` updates later.
- `music("t120 o4 l8 cdefgab>c", true)` plays a tune (QBasic PLAY syntax: `t` tempo 32..480, `o` octave, `l` default note length, `v` volume 0..15, notes `a`..`g` with `#` `+` `-` and a length number and dots, `r` rest, `>` `<` octave up/down; `#` or `+` is sharp, `-` flat; spaces and `|` are ignored; `o`, `l` and `v` hold until the next one, `o4 l4` at the start; `o4 c` is middle C). The number after a note is its length, never its octave: `b4` is B as a quarter note; write the octave with `o4` (or `>` `<`), so B4 A4 G4 is `o4 b a g`. Keep notes inside MIDI 28..108 (`o1` E to `o8` C): every `>` needs a later `<`; the console log warns once when a note leaves that range or the text looks like `b4 a4` octave notation. `true` loops it. `music()` stops it. Start a tune once (in `_init` or on a state change), never every frame. Timing is exact to the audio sample, not the frame.
- Several parts, one clock: `music{tempo=140, loop=true, tracks={{wave="sq50", vol=0.3, notes="o4 l8 cdefg"}, {wave="tri", vol=0.4, notes="o2 l4 c g"}, {wave="noise", vol=0.2, release=40, notes="l8 c r c r"}}}`. Up to 16 tracks, each with its own voice (sfx never cuts the music). A track plays one note at a time: a chord is one track for each note, or an arpeggio. A track takes the `sfx{}` fields `wave vol attack decay sustain release vibrato vibrato_rate`. A `noise` track without `sustain` is a drum: each note decays to silence in 60 ms (set `decay` to change it; give `sustain` for a held hiss). The same holds for `inst N wave=noise` in the tracker grid. `wave="@NAME"` takes a real instrument instead of a wave (next line). Then `music_mute(track, [on])`, `music_vol(track, 0..256)` (256 is full, track -1 is the whole music), `music_tempo(bpm)`, `music_stop([fade_ms])`, `music_pos()` (ms into the tune, of the sound that is heard now, so a picture drawn from it matches what the player hears), `music_playing()` (still true while paused), `music_pause(on)` (true keeps the music's place and silences it, false goes on from there, returns whether it is paused; sound effects are not affected; `music_stop` or new music ends the pause); in these calls the first track of `tracks={...}` is track 0.
- **Instruments:** `wave="@guitar"` in `tracks`, `inst 1 @guitar vol=0.5` in the grid. They have their own envelope: only `vol` goes with them (melody and bass about 0.5, chords 0.3 to 0.4, drums 0.3 to 0.5). Use them in every song with 3 or more parts and choose a different set for each place. A song with many of them takes up to 0.15 s to start: start it once, on a state change.
  - melody: `@violin @cello @flute @clarinet @accordion @organ @lead @square @saw @triangle` (waves) `@bell @marimba @celesta` (night, magic); chords and arpeggios: `@guitar @ukulele @harp @harpsichord @pluck @distortion`; held chords, slow to start: `@strings @choir @pad`; bass, notes `o1` and `o2`: `@bass @double_bass @synth_bass @chip_bass`
  - drums, always the note `c` of octave 4: `@kick @snare @hihat @open_hat @clap @brush @rim @tom @taiko @crash @ride @shaker @conga @bongo @claves @tick @anvil`
```
local bar = {C = "o3 cg>ce<g>ec<g", G = "o2 g>dgbgbgd", A = "o2 a>ea>c<a>c<ae", F = "o2 f>cfafafc"}        -- 8 eighths a bar
local low = {C = "o2 c4.c8<g4>c4", G = "o1 g4.g8>d4<g4", A = "o1 a4.a8>e4<a4", F = "o1 f4.f8>c4<f4"}
local function chords(t) local s = "l8 " for c in all(split("C,G,A,F,C,G,F,C")) do s ..= t[c] .. " " end return s end
function tune_town() music{tempo = 112, loop = true, tracks = {                                      -- 8 bars
  {wave = "@flute", vol = 0.5, notes = "o5 l8 edce g4e4 | d4<b4g2> | c<a>ce a4e4 | f4edc2 | edce g4>c4< | <b4>d4g2 | agfe f4a4 | g4e4c2"},
  {wave = "@guitar", vol = 0.4, notes = chords(bar)}, {wave = "@bass", vol = 0.5, notes = chords(low)},
  {wave = "@kick", vol = 0.5, notes = ("l4 crcr"):rep(8)}, {wave = "@snare", vol = 0.4, notes = ("l4 rcrc"):rep(8)}, {wave = "@hihat", vol = 0.3, notes = ("l8 cccccccc"):rep(8)}}} end
```
  Give every track the same number of bars: the song repeats when the longest one ends. A second section with other chords and another melody keeps a long scene fresh; an instrument that plays only there is a track that rests before it (`("r1 "):rep(8)`).
- **Which one:** MML for one melody or up to 4 tracks that you can write as notes in a row. The tracker grid when the parts must line up row by row: drums with chords, arpeggios, a bass with a lead. Write the grid like this (rows are steps; `|` separates channels; `...` is empty; a cell is note, instrument, volume `v0..v64`, effect):
```
music([[tracker
tempo 120  rows 4
inst 1 wave=sq50 vol=0.5 release=60
inst 2 @bass vol=0.6
inst 3 @snare vol=0.4
pattern a
C-4 01 ... ... | C-2 02 ... ... | ... .. ... ...
E-4 01 ... ... | ... .. ... ... | C-4 03 ... ...
G-4 01 ... ... | G-2 02 ... ... | ... .. ... ...
=== .. ... ... | === .. ... ... | C-4 03 ... ...
]], true)
```
  Every row has the same number of channels. `===` releases a note. A wrong cell stops the song with one console line that names the line and the field. More (instruments, effects, patterns and `order`, `music{module=...}`): ai-advanced.md.

**Juice (use it!)**: built in, no assets, one line each; a game that only works looks dead, so add them to every hit, pickup, start and end.
- `shake(px, [frames=10])` screen shake; `flash([frames=6], [invert])` fills the frame with ink and fades it out (`invert` true inverts the frame instead); `freeze([frames=4])` hit-stop (skips `_update`, `_draw` still runs, use 2-6).
- `emit(kind, x, y, [n], [opts])` particles: `explosion sparks dust smoke debris confetti trail rain snow`; `weather("rain"|"snow", [0..1])` falls over the whole screen. Drawn after `_draw` in screen coordinates; in a scrolling world call `particles()` inside your `camera(...)`, before the HUD.
- `popup("+100", x, y, [frames=36], [scale=1])` floating text, x is its center; `sfx("coin")` with it.
- `tween(t, "x", 100, 20, "outBack")` or `tween(t, {x = 1, y = 2}, 20, "outQuad", done)` moves fields over 20 updates; `ease("outQuad", p)` maps 0..1 to 0..1 (names of easings.net: `inQuad outCubic inOutSine outBack outElastic outBounce ...`).
- `transition("fade"|"wipe"|"iris"|"blinds"|"dissolve", frames, function() state = "play" end)` covers the screen, runs the function while it is covered, uncovers it; `transitioning()` is true meanwhile. `iris` takes the center as `x, y` after the function (default: the middle of the screen).
- `title{name = "ZAPPER", sub = "...", prompt = "Press Ⓐ", hint = "arrows move, Ⓐ fires", best = best}` and `gameover{score = s, best = best}` draw a finished screen every frame you call them (title clears the screen itself; gameover dims what you drew before it).
- **Your own short tunes** for a cleared level, a win, a new record and a loss: take the first notes of the melody of this game's own song, with their rhythm (0 is a rest, a repeated 0 a longer one), and give them a new ending: upward for a win, downward for a loss. 5 to 12 notes. A plain rising chord (`60 64 67 72`) is what every game has, so do not write one. They sound over the music:
  ```lua
  function fanfare(notes, step, wave)   -- MIDI numbers, 0 = rest; step: updates a note
    for i, m in ipairs(notes) do
      if m > 0 then sfx_at((i - 1) * step, {wave = wave or "sq25", freq = 440 * 2 ^ ((m - 69) / 12), ms = step * 33, vol = 0.6}) end
    end
  end
  ```
  Call it once with the melody and once with a second voice. A long win theme for an ending screen is a `music{loop=false, ...}` of its own.
- `jingle("start"|"win"|"lose"|"level"|"pickup")`: stock tunes over the music, the same in every game, for a quick draft only. The song goes on quietly under them. Start a new song before the jingle, not after it: a new `music(...)` ends the jingle.
```lua
function hit(e)                                       -- an enemy dies
  emit("explosion", e.x, e.y) popup("+100", e.x, e.y - 8)
  shake(3, 8) freeze(2) sfx("explosion") score += 100
end
function _update()
  if state == "title" and btnp(4) and not transitioning() then
    transition("iris", 24, function() state = "play" jingle("start") end)
  end
end
function _draw() cls(0) if state == "title" then title{name = "ZAPPER", prompt = "Press Ⓐ"} end end
```

**Saves**: `dget(i)` returns the saved number (0 if never set), `dset(i, v)` stores it, i = 0..63. Saves belong to the game's `-- id`. Call `dset` only when a value changes (a new best score), not every frame. `cartdata("id")` is accepted and optional.

**Timers**: `after(frames, f)` calls `f()` once, `every(frames, f)` every `frames` updates; both return a handle for `cancel(h)`, `cancel_all()` stops all (at most 512 timers). They run at the start of `_update`, count updates (not while `freeze` or the menu holds the game) and stop at `fx_clear()`. `lerp(a, b, t)` is a + (b - a) * t, `clamp(v, lo, hi)`.

**Buttons are predictable**: each does what its on-screen hint says; keeping a button's role the same across screens is good but not required. In play any button may do any game action, including using a limited resource (a bomb, a potion). What must not happen on one press is losing the game itself (restarting, quitting, starting a new game over a save, deleting saved data). These need a confirmation, and restarting the whole game is the system menu's job.

**Misc**: `time()` or `t()` seconds since start, `stat(7)` fps, `printh(s)` writes to a debug log the player never sees. `menuitem(1,"label",f)` adds a line to the system menu (up to 8; the menu already has Continue, Restart, Game list, Settings, How to play and About this game: do not add lines that repeat them); `run()` restarts, `stop(msg)` leaves, `flip()` ends a frame in a program with its own loop (no `_draw`).

**Help and capabilities** (the console draws the "How to play" screen itself, in its menu `≡` and in the launcher; your game never draws a help screen)
- Two comment lines at the top of the file, after `-- name:` and `-- id:`: `-- how:` a LIST of short items, one per line, each at most 6 words (up to 480 bytes in all), and `-- controls: A=jump B=fire left/right=move` (up to 240). Do not write the game's goal or story anywhere in the help: the player finds them by playing (a goal there is a spoiler). The screen shows each how item as a list line; an item may start with a button glyph (`Ⓑ ring: dotted blocks turn solid`) or a symbol (`▲`, `♥`). Next items go on the next comment line with two or more spaces after `--` (`--   Ⓐ jump: over gaps`). These are fragments, not sentences: no "you", no "in order to", no story. `tiny9 check` warns when an item has more than 6 words. Any language the font has (Latin, Cyrillic). Controls are `BUTTONS=action`: `left right up down a b x y start select` or `dpad`, joined with `/` (`left/right=move`); the screen shows button icons.
- `controls{A = "jump", B = "fire", ["left/right"] = "move"}` replaces the controls text while the game runs (call it when the buttons change meaning, for example per mode); `controls()` puts the `-- controls:` text back, `controls{}` shows none.
- **Button hints:** when the buttons change meaning between screens or modes (builder, editor, sim, strategy, RPG menu) or the game has 3 or more actions a player cannot guess, put `-- hints: yes` among the first comment lines and call `hints{A = "place", B = "delete", X = "mirror"}` on every such change (every frame with the same table is fine; `hints()` clears); labels are verbs of 1 or 2 words, only for what cannot be guessed (face buttons, hold actions, mode switches), never plain d-pad movement. A 1-2 button arcade game needs none.
- A game with `-- hints: yes` has a screen 12 rows shorter (`height()` is 228 on the 400x240 display, from `_init` on; nothing you draw reaches the 12 rows), so its smallest screen is declared as `-- screen: min 400x228` (with `min 400x240` it does not start on the default board): the console draws your labels there, and the battery level in the right corner. It hides the labels after 4 s of play (they come back on a change or after 6 s idle); `hints(t, "pin")` keeps them on. Without the line `hints()` draws nothing and the game has the whole display. `button_icon(BTN_A, x, y)` draws the console's wide button icon (also `"lr"`, `"ud"`, `"dpad"`) and returns the x after it: use it in prompts and menus (`Ⓐ start` on a title), and the one-cell glyphs `Ⓐ Ⓑ Ⓧ Ⓨ` inside running text.
- **Settings belong to the console, not to your game.** Never build a volume, music, sound, invert or options screen: the menu `≡` has Settings with Volume, Music and Sounds (your `music(...)` and your `sfx(...)` are scaled separately) and Invert screen, saved per device, and for a game that draws with `blit_pal` a Picture row (how colors become 1 bit, saved per game; never build a picture switch). Play sounds and music at their natural level.
- **Menus and settings are the console's.** Settings also has Brightness on a device with a backlight, Language, CPU load, Button hints and your Difficulty. About this game shows your game's name, version, size and an optional line `-- made-with: Example Model 1.0 (agent)` (the model and tool that made the game, up to 48 bytes, same place as `-- how:`; leave it out when unsure). The console's texts are in the player's language (English, Russian, Ukrainian, Chinese, Spanish, Portuguese, German, French, Japanese); your game's texts are yours and stay in one language. `lang()` returns that setting as a BCP 47 code (`"en"`, `"ru"`, `"uk"`, `"zh-Hans"`, `"es"`, `"pt"`, `"de"`, `"fr"`, `"ja"`): use it only to choose between texts you wrote yourself in several languages (a game that is in one language ignores it; the game's name and How to play stay as the author wrote them). In a WASM program `lang()` is the index in that order, 0 for English, 1 for Russian, 8 for Japanese.
- **Icon and shelf:** the launcher shows a 16x16 icon beside each game. `pack.py --cover icon.png --cover-size 16x16 --cover-method thresh` (or `tiny9 pack game.lua --cover icon.png --cover-size 16x16`) puts a 1-bit picture into the cart's cover record; a cover larger than 16x16 is not shown as an icon, and a game without one gets the icon of its platform. A comment line `-- shelf: Classics` (one line, 1 to 32 bytes, same place as `-- how:`) says which shelf of the launcher the game stands on; leave it out when unsure, a collection can set the shelf when it adds the game.
- **Difficulty:** if the game has levels, add a comment line `-- difficulty: easy normal hard` (2 to 5 names of up to 16 bytes, spaces or commas between, any language the font has; same place as `-- how:`). The Settings page shows Difficulty with those names (only if the game calls `difficulty()`). Read `difficulty()` every frame where it matters (damage, speed, lives left). A game that does not read it again applies a change from the next game, and the menu says so. The choice is saved per game. `difficulty()` returns the chosen index from 0 (`easy` is 0; 0 when none is declared). The middle name is selected at first (`normal`). Read it where you use it, for example `local lives = ({5, 3, 1})[difficulty() + 1]`; the player can change it in the menu at any time, so a game that fixes it per round reads it when the round starts. Never build your own difficulty screen.
- `printh(s)` (Lua and WASM) writes one line to the debug console: the page with `?debug=1`, `engine.log` of `tiny9 check`, the board's serial log.
- `has("name")` asks if a part exists on this device. A Lua game does not need it: `sound`, `music`, `save`, `sheet`, `fx` and the other built-in parts are always there, and `mouse`, `touch`, `keyboard`, `mic`, `wifi` never are.

**Not on Tiny9** (a call prints one console note and does nothing): `peek poke peek2 poke2 peek4 poke4 memcpy memset reload cstore` (and `@x %x $x`), `save load folder ls info resume serial trace`, `#include`, `pal(c0,c1,1|2)` and recoloring sprites, `extcmd` except `pause reset go_back shutdown`, `stat(16..26, 46..56)` sound state, `stat(30..39)` mouse and keyboard, P8SCII `\^x \^y \^r \^d \^o \^@ \v`, `sfx(n)` and `music(n)` banks.

**Handy patterns**
- Center text: `print(s, (SCREEN_W - text_width(s)) / 2, y, 7)`.
- Box overlap: `a.x < b.x + b.w and b.x < a.x + a.w and a.y < b.y + b.h and b.y < a.y + a.h`.
- Speeds are per frame: at 30 fps, 3 px per frame crosses the screen in about 4.5 s. Count time in frames (`tick += 1`; 30 ticks = 1 s).
- Grid cell under a point: `grid[flr(y / 20) + 1][flr(x / 20) + 1]` (a table index is never a fraction).
- Boards, cards, menus, paint and strategy: draw your own cursor that jumps one cell per d-pad press (`btnp`), A selects, B cancels/back.
- Game states: a variable such as `state = "title" | "play" | "over"` switched in `_update` and drawn in `_draw`.

Do not use names of API functions as your own variables or functions (`add del all count sub split time t line rect circ color clip camera cursor print font sfx music play sprite spr mid min max flr rnd sin cos stat`). Declare helper variables `local`.

**Typed arrays and whole-number math** (for big grids, maps, buffers; a Lua table of 65,536 numbers is far too big, `array(65536, "u8")` is 64 KB)
- `a = array(n, [kind])`, kind `"u8" "i8" "u16" "i16" "i32" "f32"` (default `"i32"`), all zero. `a[i] = v` and `a[i]` count from **0** (not 1 like tables); `#a` is the length. An index outside `0..#a-1` reads 0 and writes nothing (one log line). An integer kind floors the stored number and wraps it like a C cast (256 in a `"u8"` array is 0), an `"f32"` array keeps the fraction. `a:fill(v, [i], [n])`, `a:copy(src, [si], [di], [n])` (src is another array of any kind, indices from 0), `a:pack([i], [n])` gives the bytes of n elements from i (all by default) as a string, `array(n, kind, bytes)` makes one from them.
- `a >> n` keeps the sign (`-8 >> 1` is -4), `a >>> n` shifts in zeros (`-8 >>> 1` is 2147483644); `shr` and `lshr` are the same as functions. `idiv(a, b)` divides and cuts toward zero (`idiv(-7, 2)` is -3, while `-7 // 2` is -4), `imod(a, b)` is the remainder that goes with it (`imod(-7, 2)` is -1, while `-7 % 2` is 1). `muldiv(a, b, c)` is a*b/c with a product that cannot overflow, cut toward zero. Whole numbers only (a fraction is floored), results stay within +-2147483647.
- `stat(1)` is how much of the last frame's time the chip needed (0.5 = half, above 1 = too slow, the game runs slower). `rnd_state()` returns the random generator's state, `rnd_restore(s)` puts it back: the same `rnd` numbers follow.
- Platformer jump (coyote time, jump buffer), camera with a dead zone, scrolling list menu, tile edges by neighbors: ai-advanced.md, "Game recipes".
- Bullet hell (hundreds of bullets, walls, one enemy) with `vec_step`, `vec_collide` and `cull`: a complete program in ai-advanced.md, "Game recipes".

For big ports: ai-advanced.md. A program in C that is too slow for an interpreter (3D, a port of a PC game) is packed with `pack.py --type wasm --compiled` (ai-advanced.md, "Heavy C programs").

## 5. Budget and size limits

- Keep per-frame work modest. The real device runs roughly 25-40 thousand Lua VM instructions per frame at 30 fps in a game with a large Lua heap, and more in a small one (the chip model of `tiny9 check` prices an instruction by its kind and by the size of the Lua heap: a local move or arithmetic about 0.1-0.3 us, a field or global read 0.3 us in a small heap and up to 1.5 us in a heap of 448 KB and more, a function call 0.3 to 4.5 us, a new table or closure about 5.8 us; so keep hot values in locals and make few tables per frame). One loop step costs about 5-10 instructions, so a loop over every pixel (96,000 pixels) is far too slow and so is comparing every object with every other one.
- A grid you rewrite every frame (Life, paint, flood fill) must touch at most about 2,000 cells per frame: use a 40 x 24 grid of 10 px cells, or spread the update over frames. Never loop over 400 x 240 pixels or a 96,000-entry array in `_update` or `_draw`.
- Big grids: `life()`, `flood()`, `astar()`, `fov()`, `noise()`, `overlaps()` do the whole job in one call (the array forms give indices from 0, the table forms positions from 1); many bodies: `a:add(b, k, i, n, step, bi, bstep)` (`step` and `bstep` step through the records of `a` and `b`), `vec_step()` and `segs_circles()` (bullets against ships) work on arrays of records; more data than the cart holds: data carts read by `data(name)`; see ai-advanced.md.
- Moving boxes and tile grids: `boxes_move(boxes, n, i, gx, gy, [out])` sweeps one box through a list and returns `x, y, hits`, `box_query` lists what is in a rectangle, `gridmove(grid, w, x, y, bw, bh, dx, dy, [cell=8], [mask=-1], [oneway], [outside])` is `mapmove` for a plain array (`outside` true makes the cells outside the grid solid), `gridbox(grid, w, x, y, bw, bh, [cell=8], [mask=-1], [outside])` returns `count, cx, cy` (the solid cells a box touches and the first one: a test for a head in a wall or a ladder tile), `vec_collide` bounces `vec_step` bodies off a grid (ai-advanced.md, "Boxes, cell grids and bodies").
- One vector or one pair of shapes: `dist`, `dist2` (the square of the distance, no square root), `hypot`, `unit`, `rot`, `polar`, `approach`, `round`, `intercept`, and `rect_hit`, `circ_hit`, `circ_rect`, `seg_hit`, `in_poly` (`rect_hit`, `circ_hit` and `circ_rect` return `hit, px, py`, `seg_hit` returns `hit, x, y, t`, so `if rect_hit(...) then` works, and `in_poly` returns true or false; ai-advanced.md, "Vectors and contact tests").
- Many points at once: `xform(pts, n, turns, scale, tx, ty, [out], [stride])` turns, scales and moves `n` points kept in an f32 array, `xform3` and `project` do the same for 3D points, and `poly(pts, [c], [n])` draws `n` points of an f32 array (ai-advanced.md, "Point arrays").
- Lists of records in one array: `a:sort([key], [desc], [stride], [n])` is a stable sort by a field (sprite depth), `cull(arr, n, stride, field, [out_oldindex])` drops the dead records of a pool and returns the live count, `a:gather(src, idx, [w])` and `a:scatter(idx, src, [w])` copy by index, and `a:select(out, lo, hi)` lists the indices whose value is in a range (ai-advanced.md, "Sorting, gathering and culling records").
- Counts and reads over a whole grid: `d:neighbors(src, w, [r], [v], [diag])` counts the matching cells around each cell, `a:op("sqrt" and so on, [b or k], [i], [n], [step])` applies one function to many elements, `sample(grid, w, x, y)` reads a grid between its cells (ai-advanced.md, "Neighbor counts, elementwise functions and grid reads").
- Random: `rnd(t, weights)` picks `t[i]` by the weights (loot tables), `rnd_normal([mean=0], [sd=1])` is a bell curve; recipes for smoothing a grid, labeling islands and other helpers without a function are in ai-advanced.md.

- Prefer `rectfill`, `circfill`, `line`, `print` and `spr` over `pset` loops. A few hundred sprites, shots or tiles per frame are fine; thousands are not.
- Build the whole level, maze or dungeon once (in `_init` or when the game starts), or one row per frame; never search or flood-fill the whole map in a frame of play.
- Never build a table with one entry per screen pixel (Lua memory is limited by the board: 2624 KB on the default one, far less on a small one). Tile maps up to a few thousand cells are fine.
- Exceeding 2,000,000 instructions in one call makes the engine skip the frame (`_init`, `_update`, `_draw`, and the top-level code of a program until its next `flip()`). The engine may also stop a call that keeps the chip busy for many seconds inside engine functions. The budget also applies to the top-level code of a test program that never calls `flip()`: a loop of 3,000,000 steps there stops the program with "program used up its time budget".
- Lua numbers in a program are float32 (24 bits of mantissa): 100 additions of 0.01 give 0.9999993, and near 1e6 the step between two numbers is 0.0625, so `x + 0.03` does not change `x`. Keep counters and sums that must stay exact below 2^24 (16,777,216) as whole numbers, and measure time in frames or whole milliseconds.
- At most 200 local variables are active at once in one function, and the top-level code of the file is one function (the main chunk). A program with more fails to load with "too many local variables (limit is 200) in main function". Wrap a group of locals in `do ... end` (the locals end with the block, so two blocks of 150 are fine), or keep them in a table.
- Source size: in a chat without tools, small enough to finish in one answer (for a big famous game, a recognizable core: one level, a few enemies); an agent with tools writes what the game needs. A game shared as a link can hold about 170 KB of source (the link limit is 64,000 characters). A sprite is at most 256 x 256. Sound: 8 voices at once; the newest sound replaces the oldest when all are busy.

## 6. How to answer

Reply with ONE complete Lua file in ONE code block; no other text is needed. The first line must be `-- name: <Title>` (up to 64 characters), the second `-- id: <short-id>` (lowercase letters, digits, `-` and `_`, up to 32 characters), then `-- how:` list items and `-- controls:` lines (see "Help and capabilities"; the console shows them, so do not draw a help screen or a list of buttons yourself). Then the code. Make the game restartable (press Ⓐ after game over) so it never ends in a dead state.

## 7. Self-check before you answer

1. The file starts with `-- name:`, `-- id:`, `-- how:` and `-- controls:` lines (every button the game uses is in `controls`, and there is no `-- goal:` line because the goal is not told). The file is a single code block.
2. Positions and sizes use `SCREEN_W` / `SCREEN_H` not 128 and not a fixed number.
3. The game loop is in `_update()` (or `_update60()`) and `_draw()`; `_draw` starts with `cls(0)`; nothing blocks or waits.
4. Every function I call appears in section 4 or is defined in my file. No `peek`, `poke`, `sfx(number)`, `music(number)`, `require`, `io`, `os`.
5. No external assets: images are `sprite{...}`, sounds are `sfx("name")` / `sfx{...}` / `music("MML")`.
6. Everything that must be seen is drawn with color 7 on paper; text is never drawn in color 0 or 1; nothing important is drawn over a dithered fill without a color-0 box behind it.
7. Table indices and loop counts are whole numbers (`flr`); lists I delete from are walked with `all()`.
8. Per-frame work is small: no per-pixel loops, no giant tables, tunes and sounds started once, `dset` only on change.
9. The game can be restarted after it ends, and it has a clear goal, score or win/lose state.
10. Every variable that `_update` or `_draw` reads is set before the first frame (at the top of the file or in `_init`, not inside `start_game()`); an error in `_update` skips the whole frame.
11. No volume, music, sound, invert or difficulty screen of my own: the console's menu has them; levels are declared with `-- difficulty:` and read with `difficulty()`.
