# API reference

All the functions you can call from a Tiny9 game. A game is either a Lua 5.4 file or a WASM module, and functions have the same names and work the same way in both.

[`ai/ai.md`](../ai/ai.md) is a short guide for language models. The machine-readable list is in `engine/tools/api.def`.

## The machine

| | |
|---|---|
| Screen | `SCREEN_W` x `SCREEN_H`, 400x240 on the default board, from 128x64 to 480x320 on the other boards. 1 bit per pixel. The origin is the top left and y grows down |
| Colors | 0 to 15. 0 is paper and 7 is ink. Filled shapes draw a color as a dither pattern. Lines, outlines, pixels and text are solid: 2 and up is ink, 0 and 1 paper |
| Frame rate | Lua: 30 updates a second, or 60 with `_update60`. WASM: 60. Any rate from 30 to 60 with `set_fps` |
| Input | Ten buttons: D-pad, A, B, X, Y, START, SELECT. No mouse, touch or keyboard |
| Sound | 8 voices, `sfx` presets and a synth, music as MML, a tracker grid (patterns in plain text) or MOD, XM and S3M modules |
| Fonts | 6x10, 6x12 and 8x16 with Latin, Cyrillic, Greek and button icons, and a CJK font |
| Memory | Set by the board. Every ESP32-S3 board with 8 MB of PSRAM gives 2624 KB of Lua heap, 768 KB for compiled code and carts up to 448 KB. The records of `gridview`, the rows of `planet` and the particle pool of `emit` and `weather` count against the heap from the first call until the program ends (143 KB, 48 KB and 36 KB on a 400 pixel wide display, 46 KB, 6 KB and 2 KB on a board with a heap under 1 MB). On a board without PSRAM the working tables of `terrain` (4 KB), `planet` (12 KB besides its rows), `noise` (8 KB) and `gridview` and `grid_ray` with panels (4 KB each) count the same way, and a call that finds no room fails with an error that names it. Such a board runs `terrain`, `planet` and `gridview` on one core. Music takes 12 bytes an event of a song and 1.7 to 6 times the file of a module |
| Time | The frame budget is 33 ms at 30 fps. `tiny9 check` reports the cost of your game in ms on the chip model (a timing estimate from per-operation cycle costs) |
| Saves | 64 numbers with `dget` and `dset`, or raw bytes with `save_get` and `save_put`. The board sets the size |

## Reading the tables

The Where column:

- `both`: Call it by name in Lua or import it as `env.<name>` in WASM.
- `Lua`: Available in Lua only.

Square brackets mark an optional argument.

The C declarations are in [`engine/include/tc_api.h`](../engine/include/tc_api.h).

### Numbers and strings

Numbers are int32 or float32. Whole numbers are limited to +-1e9.

- If a function expects a whole number and you pass a fraction, Tiny9 rounds it down.
- A missing or non-numeric argument counts as 0, except that `true` counts as 1.
- Extra arguments are ignored.

In WASM, pass a string as a pointer and a length. Names and short texts (`text_width`, `text_scaled`, keys, labels) are cut to 255 bytes. In Lua, `print` and the data arguments (`save_put`, `serialize`, pixel and sheet strings) take the whole string.

### Lua errors

If you call a function that doesn't exist, Tiny9 writes one line to the console and does nothing else for that call. If an error occurs inside `_init`, `_update` or `_draw`, Tiny9 skips that frame.

Don't rely on either behavior.

## Program shape

| Name | Arguments | Returns | Where | Notes |
|---|---|---|---|---|
| `_init` | none | none | Lua | Called once. A WASM module exports `init`. |
| `_update`, `_update60` | none | none | Lua | 30 or 60 updates a second (`set_fps` sets another rate, 30 to 60). At least one of `_update`, `_update60`, `_draw` is needed. A WASM module exports `update` and sets the rate with `set_fps`. |
| `_draw` | none | none | Lua | Called after the updates. The screen is not cleared for you. A WASM module exports `draw`. |
| `_sleep` | none | none | Lua | Optional. Called once before the device hibernates ("Turn off"), after the last completed frame. Free what the program can rebuild (a cache read from a file or from `data_read`) and set the freed memory to zero, which keeps the snapshot small. Nothing is drawn. After the wake the program continues where it was and gets no wake event. If the snapshot is refused as too big, the program goes on, so it must work with the caches released. The engine runs a full garbage collection after `_sleep`. The time budget of a call applies, and an error is logged like a frame error. A WASM module exports `sleep` (no arguments, no result). A program with `run` has none. |
| export `run` | none | none | WASM | A WASM program with its own loop (it blocks in `delay` or waits for a button) exports `run` instead of `init`, `update` and `draw`, and calls the import `flip()` to end each frame. The module is built with `wasm-opt --asyncify`. See `docs/platforms.md`. |
| `set_fps` | `fps` (30 to 60) | 0, or -1 for a rate outside 30 to 60 | both | The update rate, a whole number of updates a second (without it 30 for `_update`, 60 for `_update60` and for WASM). The frame period is `1000 / fps` ms, so the chip-model budget of a frame is 20 ms at 50. |
| `frame` | none | frame count | both | Updates since the start. |
| `late` | none | updates | WASM | The updates run since the last draw ended, the running update included: 1 when the engine is on time, 2 or more when it ran several updates for one frame because it fell behind. In `draw` it is the number of updates that ran for this frame. A program that renders its own picture (an emulator) uses it for frame skipping. |
| `clock` | none | seconds | both | The wall clock: whole seconds since 1970-01-01 UTC, 0 when the host has none (a device with no clock source, the `tiny9` command line) and 2147483647 from 2038. Not for pacing: the host can set it, so it can jump, and `frame` counts updates. |
| `time`, `t` | none | seconds | Lua | Seconds since the start. |
| `exit` | none | none | both | Leaves the program for the shell, between frames. |
| `run`, `reboot`, `stop`, `flip` | `stop(msg)` | none | Lua | `run()` or `reboot()` restarts the program, `stop(msg)` leaves with a message, `flip()` ends a frame of a program that has its own loop (no `_draw`). |
| `screen` | `w`, `h`, [`border`] | 0, or -1 (an error in Lua) | both | Asks for a smaller logical screen, centered at the largest whole scale. It fails when it does not fit the display. Resets camera, clip, pattern, `sprite_outline` and the screen. `border` fills the margin around it: a color 0..15 (mapped to ink or paper by brightness) or a 16-bit `fillp` pattern 16..65535 (a 1 bit is paper). Default 0, paper. A solid ink margin (7) also makes the hint zone ink with paper labels. The margin is in screenshots, no drawing call touches it, it does not count in the frame cost, and a new `screen` call resets it. A value outside 0..65535 returns -1 (an error in Lua). A WASM module imports `screen(w, h, border)` with all three arguments (0 for a paper margin). |
| `set_scale` | `s` (1 to 4) | scale | both | The logical screen is the display divided by `s`. |
| `width`, `height` | none | pixels | both | The logical screen. With a hint zone the height is 12 rows less. |
| `stat` | `n` | number | Lua | 1: share of the frame the chip needed (above 1 is too slow), 0: Lua memory in KB, 7 and 8: frames per second. Other values are 0. |
| `printh` | `s` (cut to 255 bytes) | none | Lua, WASM | A line to the debug console: the console under the page's screen with `?debug=1`, `engine.log` of the `tiny9` command line, the serial log of a board. |

## Drawing

All drawing calls take the camera, the clip box, the pattern and the draw mode into account.

| Name | Arguments | Returns | Where | Notes |
|---|---|---|---|---|
| `cls` | `[c]` | none | both | Fills the screen, resets clip and cursor. Default color 0. |
| `color` | `[c]` | none | both | The pen. A color given to a drawing call becomes the pen. The default pen is 7. |
| `pset` | `x, y, [c]` | none | both | One pixel. |
| `psetc` | `x, y, c` | none | both | The same without changing the pen. |
| `pget` | `x, y` | 7 or 0 | both | Reads a pixel. |
| `line` | `x0, y0, x1, y1, [c], [w=1]` | none | both | `line(x, y)` continues from the last end. `w` is the width in pixels, a wide line has round ends. WASM: `line(x0, y0, x1, y1)` and `line_wide(x0, y0, x1, y1, w)`. |
| `hline` | `x0, x1, y` | none | both | A horizontal line. |
| `rect`, `rectfill` | `x0, y0, x1, y1, [c]` | none | both | Corners included, in any order. |
| `rect_wh`, `rectfill_wh` | `x, y, w, h` | none | both | A width or height below 1 draws nothing. |
| `rrect`, `rrectfill` | `x, y, w, h, [r], [c]` | none | Lua | Rounded rectangle. |
| `circ`, `circfill` | `x, y, [r=4], [c]` | none | both | The radius is limited to 4096. |
| `oval`, `ovalfill` | `x0, y0, x1, y1, [c]` | none | Lua | An ellipse in the box. |
| `tri`, `trifill` | `x0, y0, x1, y1, x2, y2, [c]` | none | both | Outline, and filled. |
| `poly`, `polyfill` | `pts, [c]` | none | both | `pts = {x0, y0, x1, y1, ...}`, up to 512 points, even-odd fill. `poly(pts, false)` leaves the outline open. A WASM module passes the points as a buffer and its length (`engine/include/tc_api.h`). |
| `pal` | `c0, c1` | none | Lua | Draw color c0 as c1 (shapes and text). `pal()` resets. |
| `fillp` | `[p]` | none | Lua | 16-bit 4x4 pattern. A 1 bit leaves the pixel untouched. `fillp()` turns it off. |
| `pattern` | `id` | none | both | One of 8 built-in fill patterns, 1 to 8. 0 removes it. It applies to every drawing call. |
| `fillp_opaque` | `on` | none | both | Where the pattern does not draw, draw paper. |
| `drawmode` | `mode` | the mode before | both | `"ink"`, `"xor"` (flip the pixels a call would draw), `"paper"` (erase). WASM: `DRAW_INK`, `DRAW_XOR`, `DRAW_PAPER`. Sprites and maps take about 1.5 times as long in `"xor"` and `"paper"`. |
| `dither` | `[level]` | the level before | both | Ordered dithering (4x4 Bayer matrix): only a share of the pixels is drawn. Lua: 0 to 1, and the level before is in the same unit. WASM: 0 to 16, 16 is off. |
| `camera` | `[x, y]` | none | both | Shifts what is drawn after it. `camera()` resets. Draw the HUD after resetting it. |
| `clip` | `[x, y, w, h]` | none | both | Limits drawing to a box. `clip()` resets. |
| `clip_reset` | none | none | both | Resets the clip. |
| `cursor` | `x, y, [c]` | none | Lua | Where `print` writes without a position. |
| `invert` | `[on]` | the state | both | Swaps ink and paper at the output. No argument toggles. It is off again at every start. The player has a separate setting. The picture is inverted when exactly one of them is on. |

## Text and fonts

Three fixed-width fonts: 0 is 6x10 (default), 1 is 6x12, 2 is 8x16. The text is UTF-8: ASCII, Latin letters with accents, Cyrillic, Greek, Japanese kana, the common Chinese and Japanese characters, typography, box drawing and the button icons. Anything else shows as `?`.

| Name | Arguments | Returns | Where | Notes |
|---|---|---|---|---|
| `print` | `s, [x, y], [c], [align]` | the x after the text | both | `align` `"left"`, `"center"` or `"right"` (`ALIGN_*`): every line starts at `x`, is centered on it or ends there. WASM: `print_align(s, x, y, align)`. `s` is any value in Lua (`tostr`). `\n` starts a new line. Without x and y it prints at the cursor. In Lua P8SCII codes work (`\f7` color, `\#0` background, `\^c` clear, and others), and `?expr` at the start of a line is `print(expr)`. In WASM the call is `print(s, x, y)` and P8SCII codes have no effect. |
| `font` | `[n]` | the font in use | both | 0, 1 or 2. 3 is a font made with `font_sheet` (Lua only). It stays until changed and is reset at every start. |
| `font_sheet` | `i, first` | none | Lua | Makes the tiles of sheet i the font: character code `cp` is tile `cp - first`. The cell is at most 8 wide and 32 high. |
| `text_width` | `s` | pixels | both | |
| `text_scaled` | `s, x, y, sx, [c], [sy]` | the width drawn | both | Each pixel of the glyph is sx wide and sy high, 1 to 8. |
| `text_outline` | `s, x, y, [c], [sx], [sy]` | the x after the text | both | `text_scaled` with a one-pixel outline in the opposite color. |
| `textbox` | `s, x, y, w, [align], [c]` | Lua: height and line count, WASM: line count | both | Breaks at spaces and `\n` to the width `w`. `align` is `"left"`, `"center"`, `"right"` (WASM: `ALIGN_*`). On a board without PSRAM a WASM program's text buffer (4 KB) is taken from its heap at the first call, and a call that finds no room returns -1. |
| `textbox_size` | `s, w` | as `textbox` | both | The same without drawing. |
| `texticons` | `[on=true]` | the state before | both | The button glyphs and arrows of a text (`Ⓐ Ⓑ Ⓧ Ⓨ ← → ↑ ↓ ↔ ↕ ✚`) are drawn as the wide icons of `button_icon`, two cells each, by `print`, `textbox` and `text_width`: `texticons() print("Ⓐ open", 200, 90, 7, "center")`. Scaled text keeps the narrow glyphs. |
| `textstep` | `[px]` | the step | both | The advance of one glyph, up to 32. `textstep()` returns to the font's own width. |
| `button_icon` | `b, x, y, [c]` | the x after it | both | The wide icon of a button (`BTN_*`, `ICON_LR`, `ICON_UD`, `ICON_DPAD`). |
| `wrap` | `s, cols` | a table of lines | Lua | Breaks the text at spaces into lines of at most `cols` characters. A longer word is cut. |

The button glyphs `Ⓐ Ⓑ Ⓧ Ⓨ`, `✕ ≡ ◐ ★` and the arrows can be written in any string: `print("Press Ⓐ")`.

## Sprites, sheets and maps

A **sprite** is a picture made of text: `img = sprite{"..##..", ".#..#."}`. `#` (or any other character) is ink, `.`, space and `0` are transparent, `o` is opaque paper. `img.w` and `img.h`. It is at most 256 x 256. It is not a table. A **sheet** is a 1-bit picture in C memory with tiles (default sheet 0 is 128 x 128 with 8 x 8 tiles, up to 4 sheets, 4096 x 4096 and 1 048 576 pixels each). A **map** is a grid of 16-bit cells (up to 4 maps, 524 288 cells). A pixel of a sheet is 0 (clear), 1 (paper) or 7 (ink). WASM programs have no sheets and maps. They draw with `blit` and `rspr`.

| Name | Arguments | Returns | Where | Notes |
|---|---|---|---|---|
| `sprite` | `{rows}` | picture | Lua | See above. Create it once, not in `_draw`. |
| `spr` | `img, x, y, [flip_x], [flip_y]` or `n, x, y, [w, h], [fx], [fy]` | none | Lua | A `sprite{}` picture, or tile number n of the current sheet (w, h in tiles). |
| `blit` | `bits, w, h, x, y, flags` | none | both | Rows packed most significant bit first, each row padded to a byte, `w` and `h` 1 to 65535. Flags `BLIT_FLIP_X`, `BLIT_FLIP_Y`, `BLIT_ROT_90`, `BLIT_ROT_180`, `BLIT_ROT_270`, `BLIT_OPAQUE`. |
| `blit_pal` | `pix, w, h, stride, x, y, pal, flags` | 0, or -1 | both | A color picture of palette indices, drawn as 1 bit in the mode the player chose (below). WASM adds the byte length after `pix` and after `pal`. |
| `realcolors` | none | true or false (WASM 1, 0) | both | For debugging only (below). |
| `rspr` | `img, x, y, [turns], [scale], [w, h]` | none | both | Rotates and scales about the center. Lua: `turns` counter-clockwise like `sin` and `cos`, `scale` a number or a table `{sx, sy}`. WASM: the angle in 1/65536 turn and `scale_x`, `scale_y` in 1/256. |
| `sspr` | `sx, sy, sw, sh, x, y, [dw, dh], [fx], [fy]` | none | Lua | Stretched copy from the sheet, nearest-neighbor scaling. |
| `sprlist` | `list, n` | none | Lua | Draws n records of an `array(11 * count, "f32")` as `sspr` calls, back to front (`ai-advanced.md`). |
| `sprite_outline` | `[on]` | the state before | both | While on, sprite calls first draw a one-pixel paper ring around their ink. It costs 5 times the pixels. |
| `sheet` | `i`, or `i, w, h, [tw, th]`, or `i, src, w, h, [tw, th], [offset]` | `i, w, h, tw, th` | Lua | Selects, creates or loads a sheet. `src` is a string, an `array` or a `data()` blob. |
| `sget`, `sset` | `x, y` and `x, y, c` | color | Lua | Pixel of the current sheet. |
| `sheetop` | `op, sx, sy, w, h, dx, dy, [src]` | none | Lua | `"and" "or" "andnot" "xor" "copy"`, and `"fill"` with a value. |
| `sheetpack`, `sheetedge`, `scount` | arguments in `ai/ai-advanced.md`, "Sheets and maps" | | Lua | The bytes of a rectangle, the value outside the sheet, the number of ink pixels. |
| `sheetcols` | `dst, offset, x, y, w, h` | bytes written | Lua | A rectangle as a wall bitmap for `gridview`: w columns of ceil(h / 8) bytes into the u8 array `dst`, top row the most significant bit, ink 1. |
| `map`, `mget`, `mset` | `map(cx, cy, x, y, [cw, ch], [layer])`, `mget(x, y)`, `mset(x, y, n)` | | Lua | `layer` is a flag mask. Cell 0 is not drawn. |
| `map_size`, `mapsel`, `mapload`, `mapmask`, `mapwrap` | | | Lua | Map size, the current map, loading cells, the tile mask, a map that wraps. |
| `fget`, `fset`, `fsetr` | | | Lua | Tile flags (8 bits). |
| `palt` | `c, on` or `palt()` or `palt(mask)` | none | Lua | Which colors are transparent. |
| `animtile` | `n, m` | none | Lua | `map` draws tile n as tile m. |
| `tline` | `x0, y0, x1, y1, mx, my, [mdx, mdy], [layers]` | none | Lua | A textured line sampled from the map. |
| `mapmove` | `x, y, w, h, dx, dy, [bit=0], [oneway]` | `x, y, hx, hy` | Lua | Moves a box against the map cells whose tile has flag `bit`, a flag number 0 to 7. A tile with the flag `oneway` stops only a box that moves down onto it. Positions and moves may have fractions: a box at 10.25 that moves by 0.5 is at 10.75. `gridmove` takes a bit value instead of a flag number. |
| `target` | `[i]` | none | Lua | Sends all drawing into sheet i. `target()` ends it. |
| `grab` | `i, dx, dy, sx, sy, w, h` | none | Lua | Copies a screen rectangle into sheet i. |

**Color pictures: `blit_pal`.** A color picture and its palette are turned into 1 bit in the mode the player chose in the system menu (Settings, Picture) or with MENU + LEFT or RIGHT. The choice is stored per program, and the program does not know the mode.
- `pix` holds `h` rows of `stride` bytes. A pixel is an index of 8, 4 or 2 bits, packed with the first pixel in the high bits. The last row needs no padding after its `w` pixels. `pal` has one entry per index (256, 16 or 4): `0x00RRGGBB` as a 32-bit little-endian number, so the bytes are blue, green, red, 0. In Lua `pix` and `pal` are strings or an `array()` of any kind (the bytes in memory order). In WASM the call takes a pointer and a byte length for each.
- `flags`: bits 0 and 1 are the depth (`PAL_BPP8` 0, `PAL_BPP4` 1, `PAL_BPP2` 2, and 3 is refused without `PAL_COLOR`). `BLIT_OPAQUE` (16) paints the paper pixels too, as `blit` does. `PAL_BACKDROP` (32) draws index 0 flat: paper when its luminance is 64 or more, else ink, in every mode. Bits 8 to 11 are the mode the program prefers as the default (`PAL_PREFER_THRESHOLD` 256, `PAL_PREFER_TONES` 512, `PAL_PREFER_BAYER` 768, `PAL_PREFER_CONTRAST` 1024, `PAL_PREFER_ATKINSON` 1280). The player's choice wins over it. Without a preference, or with a value this engine does not know, the mode is tones. Other bits are ignored.
- Luminance is `(54 R + 183 G + 19 B) >> 8`, 0 to 255. Ink is dark, paper is light, and the pen color decides what ink is painted with, as for `blit`. Camera and clip apply. The dither patterns are aligned to the screen, so a picture that scrolls does not shimmer.
- Modes, in the order of the menu: **threshold**: paper from luminance 96. **Tones** (the default): luminance in 5 steps, each a 2 x 2 dither pattern (black, one paper pixel in four, a checker, three in four, paper). **Bayer**: ordered dithering with a 4 x 4 matrix, 17 levels. **Bayer: contrast**: the same with luminance up to 32 black, from 208 white and the rest spread between them. **Atkinson**: error diffusion over the part of the picture inside the clip, rows from the top. Its conversion costs 3 to 4 times that of the others, and it flickers on a scrolling picture.
- `pget` after `blit_pal` reads the pixels of the mode in force, so a program that reads its picture back has to expect any mode. `tiny9 check` and the reference screenshots use the default (tones).
- The call returns -1 and draws nothing for a depth of 3 without `PAL_COLOR`, `w` or `h` outside 1 to 65535, a `stride` below a row, or a `pix` or `pal` shorter than the sizes above. Lua raises an error for the same. A picture off the screen is drawn as far as it is on it.
- `PAL_COLOR` (64), `PAL_RGB565` (3) and `realcolors` belong to a debug mode of the page opened with `?debug=1`. Everywhere else `realcolors()` is false and a call with `PAL_COLOR` draws nothing. Leave them out of your games.
- Cost: on an ESP32-S3 a 160 x 144 picture takes about 1.5 ms in tones and 6 ms in Atkinson, a 320 x 200 one 4 ms and 16 ms, so draw it once per frame at most.
- A program is not told when the player changes the mode, so draw every frame.

## Input

One player. The buttons are the indices 0 to 9 and the constants `BTN_LEFT BTN_RIGHT BTN_UP BTN_DOWN BTN_A BTN_B BTN_X BTN_Y BTN_START BTN_SELECT`. Most games need only 0 to 5. The system MENU button is not visible to a program, and neither is a button pressed while MENU is held (a system chord, `device-internals.md`, "MENU button"). There is no mouse or touch, and a program cannot read a keyboard: text comes from the system on-screen keyboard (`kbd_open`, below). The screen shows the X and Y buttons only while a game asks about them with `btn(6)` or `btn(7)`.

| Name | Arguments | Returns | Where | Notes |
|---|---|---|---|---|
| `btn` | `[i]` | held now | both | Without an argument: a mask of the ten buttons (bit i is button i). Lua returns a boolean, WASM 0 or 1. |
| `btnp` | `i, [delay], [rate]` | pressed this frame | both | With the defaults it repeats after 15 frames and then every 4 (at 30 updates a second). `delay` below 1 (use -1) is the press alone. A WASM module always passes all three. |
| `btnr` | `i` | released this frame | both | |
| `kbd_open` | `prompt, [def], [maxlen], [flags]` | opened | both | Opens the system on-screen keyboard over the game (see below). `prompt` is the question shown above the text (cut to 95 bytes, and to what fits), `def` the text it starts with (cut to `maxlen` characters, and a character the keyboard cannot type is dropped), `maxlen` the most characters the text takes (1 to 255, Lua default 16, a value outside is cut to the nearest end), `flags` `KBD_DIGITS` (only the digits 0 to 9) and `KBD_UPPER` (start in upper case, in Japanese in katakana). A flag the engine does not know is ignored. Lua returns true, or false when a keyboard is already open or waiting to open. WASM: `def` and `prompt` are (pointer, length) pairs, `maxlen` and `flags` are always passed, the result is 0 or -1. |
| `kbd` | none | the text, or nil, or false | both | The result of the keyboard, read once. Lua: nil while the keyboard is open or waiting to open, or when nothing was asked, false when the player canceled, else the text (a string, UTF-8, at most 4 bytes a character). WASM: `kbd(dst, dst_len)` returns -1 for "nothing yet", -2 for a cancel, else the length in bytes of the text, copied into `dst` with a NUL after it (a text longer than `dst_len - 1` bytes is cut at a character, and a buffer of `4 * maxlen + 1` bytes always fits). A second call after a result gives nil or -1 until the next `kbd_open`. |

**Text entry: `kbd_open` and `kbd`.** A game that needs a name, a word or an answer uses the system keyboard. `kbd_open` opens the keyboard when the frame that called it is over. While it is open the game gets no `update` and no `draw`, the sound is paused, and the last frame of the game stays under the keyboard (on a display smaller than 224 x 150, such as 128 x 64, the keyboard covers all of it). The program then reads the result on its next update, with `kbd`:

```lua
function _update()
  if want_name then kbd_open("Your name", name, 8); want_name = false; asking = true end
  if asking then
    local r = kbd()
    if r ~= nil then asking = false; if r then name = r end end   -- false: the player canceled
  end
end
```

The keys: the d-pad moves over the keys, A types, B deletes the last character, X types a space, Y changes the case (in Japanese hiragana and katakana), SELECT shows the next page of keys, START is done and the menu button cancels. Text is added and deleted at its end only. The layout follows the device's language: Latin with a page of Chinese punctuation for Chinese (there is no input method for Chinese), Latin with a page of diacritics for Spanish, Portuguese, German and French, Cyrillic for Russian and Ukrainian (with `і ї є ґ`), hiragana and katakana for Japanese, and for every language a page of digits and signs. A small display splits a page of keys into several. The last key of the signs page is the language key: it shows the layout that is on (`EN`, `RU`, `UK`, `ZH`, `ES`, `PT`, `DE`, `FR`, `JA`), and A on it takes the next one in that order. The chosen layout holds until the program ends or the device language changes. With `KBD_DIGITS` there is one page of the ten digits, no space and no case. On the web page the computer keyboard types directly while the keyboard is open (any character the font has), Backspace deletes, Enter is done, Esc cancels, Tab shows the next page and the arrows move over the keys. On a phone the browser's own keyboard does not open. `has("keyboard")` stays false.

- The keyboard survives hibernation.
- A program that ends, restarts or is replaced while the keyboard is open drops it. The result of a keyboard that was never read is dropped by the next `kbd_open`.
- Only one keyboard exists: `kbd_open` while one is open or waiting to open changes nothing and reports it.

## Numbers, random, bits

| Name | Arguments | Returns | Where | Notes |
|---|---|---|---|---|
| `flr`, `ceil`, `abs`, `sgn`, `sqrt` | `x` | number | Lua | `sgn(0)` is 1. |
| `min`, `max` | `a, [b=0], ...` | number | Lua | The smallest and the largest of any number of arguments. With one argument the other is 0, as in PICO-8, and `nil` counts as 0. A call as the last argument passes all its results. |
| `mid` | `a, b, c` | number | Lua | The middle value. |
| `sin`, `cos` | `a` in turns | number | Lua | As in PICO-8: `sin` is inverted. `a = 0` right, 0.25 up. |
| `atan2` | `dx, dy` | turns | Lua | y goes down: `atan2(0, -1)` is 0.25. |
| `rnd` | `[x]` or `t, [weights]` | float or element | Lua | In [0, x). `rnd(t)` picks an element, `rnd(t, weights)` picks `t[i]` with probability `weights[i] / sum` (a table or an array of weights as long as `t` and none negative, an error otherwise, and all 0 gives nil). `t` is a Lua table: `rnd(array)` reads the array as the number 0 and returns 0. One draw. |
| `rnd_normal` | `[mean=0], [sd=1]` | float | Lua | Normal distribution (Box-Muller), two draws a call. `rnd_normal(10, 2)` has the mean 10 and the standard deviation 2. |
| `rndi` | `n`, or `a, b` | 0 to n-1, or a to b | both | Whole numbers. `rndi(a, b)` includes both ends, as `math.random(a, b)`, and is an error when `b` is below `a` (Lua only). |
| `srand` | `x` | none | both | The same seed gives the same game on every target. Every bit of `x` counts, a fraction too: `srand(1)` and `srand(1048577)` are different games. |
| `rnd_state`, `rnd_restore` | `s` | string | Lua | Saves and restores the generator (16 bytes). |
| `band bor bxor bnot shl shr lshr rotl rotr` | | | Lua | Bit operations. The operators `& \| ^^ ~ << >> >>> <<> >><` work too. `>>` keeps the sign, `>>>` shifts in zeros. |
| `idiv`, `imod`, `muldiv` | `a, b[, c]` | | Lua | Division cut toward zero, the remainder that goes with it, and `a*b/c` with a 64-bit product. |
| `u8 u16 i8 i16` | `x` | number | Lua | Wrap to 8 or 16 bits. |
| `lerp`, `clamp` | `a, b, t` and `v, lo, hi` | number | Lua | |
| `noise`, `noise_seed`, `noise_detail` | `noise(x, [y], [z])` | 0 to 1 | Lua | The noise of p5.js. |

`+ - * / %` and the engine's functions for numbers, vectors, contacts, rays, points, grids and `ease` give the same results to the last bit on a board, on the page and in `tiny9`. The exceptions come from the C library of each platform and can differ in the last bits: `rnd_normal`, `^` (`x ^ 2` is exact), and `math.sin`, `math.cos`, `math.tan`, `math.exp`, `math.log`, `math.atan`. Replays and shared ghosts should not depend on them: use `sin`, `cos` and `atan2`.

**Vectors and collision tests.** Helpers for one vector or one pair of shapes. The vector helpers in the table are Lua only, and a WASM program writes them inline. The collision tests are in Lua and in WASM (`rect_hit`, `circ_hit`, `circ_rect`, `seg_hit`, `in_poly`: the float arguments go in one f32 `args` buffer in the order of the Lua signature, the answer comes back in an f32 `res` buffer as `hit, px, py` or `hit, x, y, t`, and the call returns 1, 0 or -1 when a buffer is too short). `in_poly(pts, n, args)` takes the points as f32 pairs, `n` is the number of points (a negative `n` is 0 points, so a WASM program that means all of them passes INT32_MAX, 0x7fffffff, which is cut to what fits), and `args` is the f32 pair `x, y`. The argument order of every WASM call is in `engine/tools/api.def`. A game that defines its own global of one of these names (another `dist`, `round`, `rot`) keeps working: its function replaces the engine's.

| Name | Arguments | Returns |
|---|---|---|
| `dist`, `dist2` | `x0, y0, x1, y1` | the distance between two points, or its square |
| `hypot` | `x, y` | the length of `(x, y)`, no overflow below 1e18 |
| `unit` | `x, y` | `x, y` of length 1, or `0, 0` for a zero vector |
| `rot` | `x, y, turns` | `x, y` turned by `turns`. A positive angle turns counter-clockwise on the screen although y points down, the direction of `rspr` and of the engine's `sin`: `rot(1, 0, 0.25)` is `(0, -1)`, and `atan2` of the result is the angle back |
| `polar` | `len, turns` | `len * cos(turns), len * sin(turns)`, so `polar(1, 0.25)` is `(0, -1)` |
| `approach` | `v, target, step` | `v` moved toward `target` by at most `abs(step)`, never past it |
| `round` | `x, [step=1]` | the nearest multiple of `step`, halves away from zero. `step` of 0 or less is an error |
| `intercept` | `dx, dy, vx, vy, speed` | the smallest `t >= 0` at which a shot of `speed` fired now meets a target at offset `(dx, dy)` moving by `(vx, vy)` a unit of time, or `nil` when it never does. The aim point is `dx + vx * t, dy + vy * t` |
| `rect_hit` | `ax, ay, aw, ah, bx, by, bw, bh` | `hit, px, py`: the minimum translation vector that pushes box a out of box b, along the axis of smaller penetration. Equal penetration on both axes goes along x, and equal penetration on both sides of the axis goes to +x. Touching boxes are not a hit, and the push is 0, 0 |
| `circ_hit` | `ax, ay, ar, bx, by, br` | `hit, px, py`: the push of circle a along the line of centers by the penetration depth. Concentric circles push along +x |
| `circ_rect` | `cx, cy, r, bx, by, bw, bh` | `hit, px, py`: the push of a circle out of a box. A center inside the box leaves through the nearest side |
| `seg_hit` | `x0, y0, x1, y1, x2, y2, x3, y3` | `hit, x, y, t`: where the segments cross, `t` along the first. Segments that share an end point hit. Parallel, collinear and zero-length segments give no hit |
| `in_poly` | `pts, x, y, [n]` | `true` when the point is inside the polygon (even-odd rule). `pts` is `{x0, y0, x1, y1, ...}` or an array of any kind, like `polyfill`, but a string of int32 pairs is an error, `n` the number of points (default all, a negative `n` is 0). Fewer than 3 points is never inside. The test uses the numbers as they are, while `polyfill` floors every vertex: a game that wants the drawn pixels floors its points first |

These answer one pair. `overlaps` and `segs_circles` stay the calls for lists. A box of width or height 0 or less overlaps nothing. In Lua a NaN argument of a collision test is read as 0 (as everywhere), in a WASM f32 buffer a NaN gives no hit, and a box with a NaN field in an array is skipped.

## Tables and strings

PICO-8 names: `add(t, v, [i])`, `del(t, v)`, `deli(t, [i])`, `count(t, [v])`, `foreach(t, f)`, `all(t)` (deleting the current item inside the loop is safe), `sub`, `tostr`, `tonum`, `chr`, `ord`, `split(s, [sep], [number])`, `pack`, `cocreate`, `coresume`, `costatus`, `yield`. Everything of Lua 5.4 stays, except `load`, `dofile`, `loadfile` and `string.dump`. `math.random`, `os.time` and `os.clock` exist on the engine's own generator and clock. `require` loads a part of the program or a standard library. `io.write` writes to the debug console and `io.open` fails. Calls on `love`, `pyxel`, `playdate` and `pygame` only write a console line. `serialize(v)` and `deserialize(s)` turn tables into a string and back (shared references and cycles are kept, functions are skipped). `shuffle(t)` shuffles a list.

## Sound

| Name | Arguments | Returns | Where | Notes |
|---|---|---|---|---|
| `sfx` | `"name"`, or `{wave=, freq=, slide=, ms=, vol=, ...}`, or a 12-byte block | none | both | Names: `coin pickup jump hit hurt explosion laser shoot powerup blip select` and aliases. An unknown name plays `blip`. `sfx(-1)` is silence. The table fields are `wave` (`sq12 sq25 sq50 sq75 tri saw noise`), `freq`, `slide`, `ms`, `vol`, `attack`, `decay`, `sustain`, `release`, `vibrato`, `vibrato_rate`. A WASM module passes the 12-byte block. |
| `tone` | `freq, ms, wave, vol` | none | both | One note on a free voice. Frequencies above 11 000 Hz play as 11 000. |
| `tone_at`, `sfx_at` | `delay, ...` | 0, or -1 when full | both | Queue a note in whole updates: `tone_at(delay, freq, ms, wave, vol)`, `sfx_at(delay, sound)`. In Lua the sound is a table with the fields of `sfx` or a 12-byte block, in WASM the block. `snd_clear()` removes the waiting notes. |
| `voice_stop` | `i` | none | both | |
| `wave_table` | `slot, 16 bytes` | none | both | A custom wave (4 slots, waves 7 to 10). |
| `music`, `play` | `"MML"`, `("MML", true)` to loop, `{...}`, `("tracker\n...")`, or module bytes | none | Lua | QBasic PLAY syntax. A table with `tracks`, `events` or `stream`. A tracker grid. MOD, XM and S3M modules, as a string or a `data()` blob, with [shared instruments](#shared-instruments). `music()` stops. |
| `music_play`, `music_mml`, `music_begin`, `music_inst`, `music_note`, `music_reg`, `music_wave`, `music_loop_at`, `music_go`, `music_stream`, `music_module` | | | both | The same, event by event, for a WASM program or a port. |
| `music_stop`, `music_mute`, `music_pause`, `music_vol`, `music_tempo`, `music_pos`, `music_playing`, `music_error` | | | both | Control of the running tune. In these calls tracks count from 0, and `music_vol(-1, v)` sets the volume of the whole music (0 to 256). `music_mute(track, [on])`: `on` is a boolean or 0/1 (default true), true or a number other than 0 mutes the track, false or 0 unmutes it. WASM passes an int: `music_mute(track, on)`. `music_pause([on])` (on as in `music_mute`) keeps the music where it is and silences it until `music_pause(false)`, and returns whether it is paused: the tune or module goes on from the same place, `music_playing()` stays true and `music_pos()` holds one value while paused, and sound effects go on. `music_stop` or new music ends the pause. `music_pos()` is the position of the sound that is heard now (the host's output delay is taken off), so a picture drawn from it matches what the player hears. |
| `pcm_push`, `pcm_free` | `samples` | samples taken, room | both | 16-bit little-endian mono samples at `PCM_RATE` = 22050 Hz into a ring buffer of `PCM_RING` = 1024 samples (46 ms: a frame and a quarter of samples fit it down to 30 updates a second). For emulators. |
| `pcm_square` | `hz, ms, [vol=64], [duty=50]` | samples queued | both | Appends `ms` of a square wave of `hz` Hz to the same ring (`vol` 0 to 255, `duty` 1 to 99 percent high, `hz` 0 is silence). The phase carries on from the previous call. Fewer samples are queued when the ring is full. |

Up to 16 music tracks, each with its own voice, so a sound effect never cuts the music. The sound is 8 voices for effects. The settings (overall volume, music and sounds) belong to the device: a game does not build its own volume screen.

### Shared instruments

The engine has a set of 50 instruments for music: strings, guitars, basses, drums and synthesizers. A song has only its notes in the cart, so it takes a few KB. The sound is the same on the page, in `tiny9` and on a device.

```lua
music{tempo=120, loop=true, tracks={
  {wave="@violin", vol=0.5, notes="o5 l4 e g a2"},
  {wave="@bass", vol=0.5, notes="o2 l4 c c <a a>"},
  {wave="@kick", vol=0.5, notes="l4 c r c r"},
}}
```

- **`music{tracks=...}` and `music{instruments=...}`:** write `wave="@NAME"`. `vol` is 0 to 1, 0.5 without it.
- **Tracker grid:** write `inst 1 @NAME vol=0.5`.
- **XM file:** name an instrument `@NAME` with the first name of the table and give it no samples. Only instruments that a note uses are loaded.

`attack`, `decay`, `sustain`, `release` and `vibrato` have no effect on a shared instrument: it has its own envelope. Shared instruments and synthesizer waves can be mixed in one song (MML, tracker grid or tables), with up to 32 different shared instruments. At the same `vol` drums, basses and chords are quieter than a melody instrument, so a mix starts from equal values.

A drum plays at its natural pitch with the note C4: `c` in a track (octave 4 is the default) or `C-4` in the grid. Each drum is a track or a channel of its own. In the grid, drums can take turns in one channel.

| Name | Other names | Sound | Use | Notes |
|---|---|---|---|---|
| `lead` | `chip_lead`, `synth_lead` | bright pulse wave, vibrato | melody | C4 to C7 |
| `lead2` | `pulse_lead` | thin pulse wave that fades | second voice, answers | C4 to C7 |
| `sqr` | `square` | hollow square wave | melody, retro games | C4 to C7 |
| `saw` | `sawtooth`, `brass`, `trumpet` | ls027b7dh01, brass-like saw | loud melody, battles | C4 to C6 |
| `tri` | `triangle` | soft triangle wave | quiet melody, bass line | C3 to C6 |
| `arp` | `pluck`, `synth_pluck` | short pluck of a square wave | arpeggios | C3 to C7 |
| `stab` | `chord_stab` | short chord hit | off-beat chords | C3 to C5 |
| `pad` | `synth_pad` | wide, slow synth | held chords | C3 to C5 |
| `dist` | `distortion`, `electric_guitar`, `distortion_guitar` | overdriven power chord | riffs, one note is a chord | E2 to E4 |
| `bell` | `electric_piano`, `vibraphone` | electric piano, small bell | melody, menus | C4 to C7 |
| `bass` | `bass_guitar`, `electric_bass` | round plucked bass | bass line | E1 to C3 |
| `sbass` | `synth_bass`, `saw_bass` | saw bass | dance, battles | E1 to C3 |
| `pbass` | `pulse_bass`, `chip_bass` | pulse bass | chip music | E1 to C3 |
| `dbass` | `double_bass`, `upright_bass`, `contrabass` | double bass | walking bass, calm places | E1 to C3 |
| `piz` | `pizzicato` | plucked low strings | light bass | E1 to C4 |
| `gtr` | `guitar`, `acoustic_guitar` | nylon guitar | chords, arpeggios | E2 to E5 |
| `uke` | `ukulele`, `banjo` | small, short guitar | light chords | C4 to C6 |
| `harp` | `piano` | soft, rings long | arpeggios, calm places | C2 to C6 |
| `hpsi` | `harpsichord` | harpsichord | old castles, puzzles | C3 to C6 |
| `mar` | `marimba`, `xylophone` | marimba | melody, jungles | C4 to C6 |
| `cel` | `celesta`, `music_box`, `glockenspiel` | celesta, music box | night, snow, magic | C4 to C7 |
| `dbell` | `church_bell`, `tubular_bells` | deep bell | single notes, dark places | C3 to C5 |
| `whistle` | `flute`, `recorder`, `ocarina` | flute with breath | calm melody | C5 to C7 |
| `clar` | `clarinet`, `oboe` | clarinet | calm melody | C4 to C6 |
| `acc` | `accordion`, `harmonica` | accordion | melody, harbors and towns | C4 to C6 |
| `organ` | `church_organ` | church organ | chords, boss rooms | C3 to C6 |
| `vln` | `violin`, `viola`, `fiddle` | violin | melody | G3 to C7 |
| `cello` | - | cello | low melody, sad scenes | C2 to C5 |
| `str` | `strings`, `string_ensemble` | violins, slow start | held chords | C4 to C6 |
| `lstr` | `low_strings` | low strings, slow start | held low notes | C2 to C4 |
| `choir` | `voice`, `vocals` | voices, slow start | held chords, mystery | C3 to C6 |
| `kick` | `drum`, `kick_drum`, `bass_drum` | bass drum | beat 1 and 3 | C4 |
| `skick` | `soft_kick` | soft bass drum | calm beat | C4 |
| `snare` | `snare_drum` | snare drum | beat 2 and 4 | C4 |
| `brush` | `brushes` | snare with brushes | calm beat | C4 |
| `clap` | `hand_clap` | hand clap | beat 2 and 4 | C4 |
| `rim` | `rimshot`, `side_stick` | stick on the rim | light beat | C4 |
| `tom` | `tom_tom` | tom | fills, lower and higher notes work | G3 to G4 |
| `taiko` | `timpani` | big low drum | battles | C4 |
| `hat` | `hihat`, `hi_hat`, `closed_hat` | closed hi-hat | eighth notes | C4 |
| `ohat` | `open_hat`, `open_hihat` | open hi-hat | off-beats | C4 |
| `crash` | `cymbal`, `crash_cymbal` | crash cymbal | start of a section | C4 |
| `ting` | `ride`, `ride_cymbal` | ride cymbal | quiet eighth notes | C4 |
| `shk` | `shaker`, `maracas`, `tambourine` | shaker | sixteenth notes | C4 |
| `cgl` | `conga`, `conga_low` | low conga | latin beat | C4 |
| `cgh` | `conga_high`, `bongo` | high conga | latin beat | C4 |
| `clv` | `claves`, `woodblock` | claves | latin beat | C4 |
| `tick` | - | clock tick | clocks, menus | C4 |
| `tock` | - | lower clock tick | clocks | C4 |
| `anvil` | `metal`, `cowbell` | struck metal | forges, factories | C4 |

A wrong name is an error: `music()` returns `false` and a message with the nearest names. When the set or the memory for an instrument is missing, a similar synthesizer voice plays instead (in an XM song the instrument is silent), and its name is in the console and in `music_error()`.

An instrument never changes after its release. `tiny9 pack` and `pack.py` set the engine version that the instruments of a song need ([versioning.md](versioning.md)). Each instrument is a file of `engine/instruments`.

## Effects and timers

Built in, no assets. Durations are in updates.

| Name | Arguments | Notes |
|---|---|---|
| `shake` | `px, [frames=10]` | Shakes the picture, fading out. |
| `flash` | `[frames=6], [invert]` | A flash of ink. `true` inverts the frame. |
| `freeze` | `[frames=4]` | Skips `_update` (hit stop). Use 2 to 6. |
| `emit` | `kind, x, y, [n], [opts]` | Particles: `explosion sparks dust smoke debris confetti trail rain snow`. |
| `particles` | none | Draws particles and popups now, inside your own `camera`. |
| `particle_count` | none | The number of particles alive now. |
| `weather` | `"rain"` or `"snow", [0..1]` | Falls over the whole screen. |
| `popup` | `text, x, y, [frames=36], [scale=1]` | Floating text. `x` is its center. On a board without PSRAM the popup table (5.5 KB) is taken from the program's Lua heap at the first call, and a call that finds no room raises an error. |
| `ease` | `name, t` | An easing function from 0..1 to 0..1. The names of easings.net. |
| `tween` | `obj, field, to, frames, [ease], [done]` or `obj, {fields}, frames, [ease], [done]` | Moves fields of a table. `tween_stop(obj, [field])`. |
| `transition`, `transition_cover`, `transition_uncover`, `transitioning` | `kind, frames, [f], [x, y]` (`transition_uncover`: `kind, frames, [x, y]`) | Covers and uncovers the screen. `x, y` is the center of the `iris` (default: the middle of the screen). Kinds: `fade wipe wipe_left wipe_right wipe_up wipe_down iris blinds dissolve`. |
| `title`, `gameover` | `{name, sub, prompt, hint, best}`, `{score, best, name, prompt}` | Finished screens, called every frame. |
| `jingle` | `"start"`, `"win"`, `"lose"`, `"level"`, `"pickup"` | A short tune over the music, which goes on more quietly and has its level back at the end. `music_stop` and `music()` stop only the music. A new `music(...)` ends the tune. `music_playing()` is true while it sounds. |
| `fx_clear` | none | Clears all effects, tweens and timers (`after`, `every`). |
| `after`, `every`, `cancel`, `cancel_all` | `frames, f` | At most 512 timers. On a board without PSRAM their table (8 KB) is taken from the program's Lua heap at the first `after` or `every`, and a call that finds no room returns 0, as one that finds the table full. A fractional period counts in parts of an update. They run at the start of `_update`. |
| `timer_start`, `timer_next`, `timer_cancel`, `timer_clear` | | Polled timers (both runtimes). Do not poll `timer_next` in a program that uses `after` or `every`. |

## Typed arrays and algorithms

`array(n, [kind], [bytes])` makes a typed array outside the Lua heap's tables. `kind` is `"u8"`, `"i8"`, `"u16"`, `"i16"`, `"i32"` (default) or `"f32"`. `a[i]` counts from **0**. An index out of range reads 0 and writes nothing. Stored numbers wrap like a C cast. Methods: `a:fill(v, [i], [n])`, `a:copy(src, [si], [di], [n])`, `a:pack([i], [n])`, `a:sum()`, `a:count(v)`, `a:find(v, [from])`, `a:equal(src)`, `a:flood(w, x, y, v, [diag=false])`. A grid is an array and a width: cell (x, y) is `a[y * w + x]`.

**Arithmetic on many elements at once.** `a:add(b, [k=1], [i=0], [n], [step=1], [bi=i], [bstep=step])` is `a[i + j * step] += k * b[bi + j * bstep]` for `j` from 0, `n` times (default: as many as fit in both). `a:mul(k)` or `a:mul(b)` (then with `[i], [n], [step], [bi], [bstep]`) multiplies, `a:clamp(lo, hi, [i], [n], [step])` limits, `a:wrap(lo, hi, [i], [n], [step])` brings a value into `[lo, hi)` (angles, a world that wraps), `a:lerp(b, t, [i], [n], [step], [bi], [bstep])` is `a += (b - a) * t` (`t` = 1 copies). Each returns `a`. `step` makes them work on an array of records: with 4 numbers a body (`x, y, vx, vy`), `r:add(r, 1, 0, n, 4, 2, 4)` is `x += vx` for every body. The elements go in index order, so two overlapping spans see their own writes. The arithmetic is float32 with no fused multiply-add. An integer array stores the floored result, wrapped like a write of `a[i]`. A span outside the array is cut to what fits, a `step` below 1 is an error. `a:clamp(lo, hi)` with `lo > hi` gives `hi` for every value above `lo`, and `a:wrap(lo, hi)` with `hi <= lo` changes nothing.

| Name | Arguments | Returns |
|---|---|---|
| `life` | `src, dst, w, [rule="B3/S23"], [wrap]` | live cells after one generation from `src` into `dst` |
| `astar` | `grid, w, sx, sy, gx, gy, [diag=false], [cost]` | `{{x, y}, ...}` or `nil` |
| `d:distmap` | `grid, w, tx, ty, [diag=false], [cost]` | cells reached. Fills `d` with distances |
| `raycast` | `grid, w, x, y, dx, dy, [maxd]` | `dist, cx, cy, side, u` or `nil` |
| `fov` | `opaque, w, x, y, radius, out` | number of visible cells |
| `overlaps` | `list`, or `a, b`, or four arrays, or eight arrays | `{{i, j}, ...}`: pairs of overlapping boxes. The table forms give positions from 1, the array forms give indices from 0 (`xs[pair[1]]` is the box) |
| `vec_step` | `px, py, vx, vy, [n], [drag], [maxspeed]` | none. `v *= 1 - drag`, the velocity cut to length `maxspeed` (when above 0), then `p += v`, for `n` bodies in four arrays (default: the shortest) |
| `segs_circles` | `segs, ns, circles, nc, [out], [mode=0], [sstride=4], [cstride=3]` | the number of hits written to the f32 array `out` (3 numbers a hit: segment, circle, `t`), or without `out` a list `{{segment, circle, t}, ...}`. Indices count from 0 |

**`segs_circles`** tests `ns` line segments against `nc` circles. Segment `k` is `segs[sstride * k]` = `x0, y0, x1, y1` and circle `c` is `circles[cstride * c]` = `x, y, r`, so segments and circles can be fields of larger records. `t` is where the segment first meets the circle, from 0 (its start) to 1 (its end), and 0 when it starts inside. `mode` adds bits: 1 reports every circle a segment meets (ordered by segment, then `t`), not only the nearest (a tie goes to the lower index). 2 reads the last two numbers of a segment as `dx, dy`, so a record `x, y, vx, vy` is the path of a body in one step. The call stops at the end of `out` (at most 4096 hits without it) with a debug note. Unlike `overlaps`, the numbers it returns are 0-based.

**Boxes and cell grids.** `boxes_move` moves one box through a list of axis-aligned boxes (swept collision) and answers with what it hit. `box_query` lists the boxes that overlap a rectangle or contain a point. `segs_boxes` is `segs_circles` for boxes. `gridmove` is `mapmove` for a plain array of cells, `gridbox` counts the solid cells a box touches, and `vec_collide` lets the bodies of `vec_step` hit a grid. All except `segs_boxes` are in Lua and in WASM (the numbers in an f32 `args` buffer, the results in an f32 `res` buffer, lengths in bytes, the call returns 0 or a count, or -1 for an argument that cannot be used).

| Name | Arguments | Returns |
|---|---|---|
| `boxes_move` | `boxes, n, i, gx, gy, [out], [mask], [stride=4]` | `x, y, hits`: where box `i` ends when it moves toward the goal `gx, gy`, and the number of hits. The hits are written to `out` |
| `box_query` | `boxes, n, x, y, w, h, [out], [mask], [stride=4]` | the number of boxes that overlap the rectangle, written to `out` as hits. `w = h = 0` asks for a point |
| `segs_boxes` | `segs, ns, boxes, nb, [out], [mode=0], [sstride=4], [bstride=4], [mask=-1]` | the number of hits written to `out`. Lua only. The box records are the ones of `boxes_move`: `bstride` 4, or 6 and more with `type` and `layer`, and `mask` tests the layer as it does there. `type` does not change what a segment hits, as in `box_query`. A `bstride` of 5 or below 4 is an error |
| `gridmove` | `grid, w, x, y, bw, bh, dx, dy, [cell=8], [mask=-1], [oneway], [outside]` | `x, y, hx, hy` as `mapmove`, against the cells of an array |
| `gridbox` | `grid, w, x, y, bw, bh, [cell=8], [mask=-1], [outside]` | `count, cx, cy`: the solid cells the box touches and the first one (row by row) |
| `vec_collide` | `px, py, vx, vy, [n], grid, gw, [cell=8], [bounce=0], [friction=1], [mask=-1]` | the number of bodies that were blocked |

A box is `x, y, w, h` (top left, y down) in an array, `stride` numbers apart. The other fields of a record may hold your own data. `stride` 4 is plain boxes that block every mover. A `stride` of 6 or more adds the `type` of the box at offset 4 and its `layer` at offset 5. A stride of 5 is an error. A box with `w <= 0` or `h <= 0` takes part in nothing, touching edges are not an overlap, and a NaN in a box skips the box. `n` is cut to the boxes the array holds. `boxes` is never written: store the returned `x, y` yourself.

`type` decides what a box does to the mover:

| `type` | Response |
|---|---|
| 0 slide | The mover stops at the contact and keeps the part of the move along the surface. A zero in the field is this, the safe choice |
| 1 touch | The mover stops at the contact |
| 2 cross | The hit is reported and nothing stops. It is reported once, when the mover enters |
| 3 bounce | The rest of the move is reflected off the surface |
| 4 one-way | Blocks only a mover that moves down and whose bottom edge is at or above the top of the box when the call starts. Otherwise the mover passes and nothing is reported |

`mask` is one number. With `nil` or -1 every box takes part. Otherwise a box takes part when `layer & mask ~= 0`, so layer 0 never collides under a mask. With `stride` 4 every box is on every layer and `mask` is ignored.

`boxes_move` sweeps the move (continuous collision detection), so a fast mover does not tunnel through a thin box. A mover within 1/1024 pixel of a face counts as touching it, so a box that rests on a floor under gravity reports a hit with `t = 0` every frame and keeps the same `y`. Each other box is resolved at most once per call. After each response the rest of the move is tested again with the new goal, against the boxes not yet resolved, and the next box is the one with the smallest `t`, then the nearer center, then the lower index. A mover that starts inside a box gets a hit with `t = 0` and a normal toward the smaller penetration. It is not pushed out, and a goal that leaves along that normal is not blocked. A goal equal to the start gives no hits. A mover with `w = h = 0` is a point. A gap exactly as wide as the mover can be passed. `n` above 8192 is an error (WASM: -1), whatever the length of the array. `box_query` and `segs_boxes` have no such limit, so a larger world can use `box_query` to copy the boxes near the mover into a small array for `boxes_move`.

Hits go to the f32 array `out`, `HIT_W` (8) numbers each, in the order they were resolved. A call with no `out` writes nothing and returns the same numbers. When `out` is full the rest of the hits are dropped (one debug note) and the count stops at what fits. Read hit `k` as `out[k * HIT_W + HIT_T]`.

| Constant | Field | Meaning |
|---|---|---|
| `HIT_A` (0) | `a` | the index of the mover or segment, -1 for `box_query` |
| `HIT_B` (1) | `b` | the index of the box that was hit |
| `HIT_T` (2) | `t` | where the hit is along the move or segment, 0 to 1, 0 when it starts inside. For `boxes_move` it is relative to the part of the move left at that hit |
| `HIT_NX`, `HIT_NY` (3, 4) | `nx, ny` | the unit normal of the surface, pointing toward the mover |
| `HIT_X`, `HIT_Y` (5, 6) | `x, y` | the top left of the mover at the contact, or of the query rectangle, or the point where the segment enters |
| `HIT_AUX` (7) | `aux` | 0, and for `segs_boxes` the `t` where the segment leaves the box |

`segs_boxes` is used like `segs_circles`, with these differences: a hit in `out` is `HIT_W` (8) numbers, not 3, and `out[k * HIT_W + HIT_T]` holds the same `t` as offset 2 of a `segs_circles` hit, a call without `out` returns only the count (no table), and a segment that only touches an edge is no hit (a tangent circle is a hit for `segs_circles`). A box with `w` or `h` of 0 or less is skipped, and a box or segment with a non-finite number is skipped. Segment `k` is `x0, y0, x1, y1` (`mode` 2 reads the last two numbers as `dx, dy`), `mode` 1 returns every box a segment meets in order of `t` and 0 only the nearest, and a segment that starts inside a box is a hit with `t = 0`.

`gridmove` works on any array: cell `(cx, cy)` is `grid[cy * w + cx]`, the height is `#grid // w`, and `cell` is the size of a cell in pixels. A cell is solid when `grid[c] & mask ~= 0` (default -1: any cell that is not 0, the same default as for boxes). A cell with `grid[c] & oneway ~= 0` blocks only a body that moves down across its top edge. Cells outside the grid are empty unless `outside` is true (or a number other than 0), then they are solid: `outside` is a separate last argument, and no bit of `mask` has a special meaning. Positions and moves may have fractions, as in `mapmove`. The move is `mapmove`'s: x first, then y, and `hx`, `hy` are -1, 0 or 1, the direction that stopped the box. **`mask` is a bit value and `mapmove`'s `bit` is a flag number**: `mapmove(..., 1)` tests flag 1 (value 2) and `gridmove(..., 1)` tests value 1. `gridbox` counts the cells with the same `cell`, `mask` and `outside` rules, and returns `0, -1, -1` when none is solid.

`vec_collide` goes right after `vec_step`, with nothing that moves the bodies in between. `n` defaults to the shortest of the four arrays, as in `vec_step`. `vec_step` is Lua only, so a WASM program does the step `p += v` itself (with the drag and the speed limit it needs) before the call. In Lua the grid may be an array of any kind, in WASM the grid is a u8 array and the four body arrays are f32 arrays. A body whose new position is in a solid cell goes back: the x move is undone when the cell at the new x is solid, then the y move likewise, and the velocity on a blocked axis is multiplied by `-bounce` and the other by `friction`. Bodies in free cells are not touched. Positions outside the grid are free. With f32 arrays the undo (`p - v`) can differ from the old position by one unit in the last place, and with `i32` arrays it is exact. `vec_collide` uses `gw`, the width of the grid, and `cell`, the size of a cell in the units of the bodies.

In WASM the boxes are an f32 array and a grid is a u8 array. `boxes_move(boxes, n, i, args, mask, stride, out, res)` takes `args` = `gx, gy` and fills `res` with `x, y, hits` (floats), `out` of length 0 only counts. `box_query(boxes, n, args, mask, stride, out)` takes `x, y, w, h` and returns the count. `gridmove(grid, w, args, cell, mask, oneway, outside, res)` takes `x, y, bw, bh, dx, dy` and fills `x, y, hx, hy`, `gridbox(grid, w, args, cell, mask, outside, res)` takes `x, y, bw, bh` and fills `count, cx, cy`, and `vec_collide(px, py, vx, vy, n, grid, gw, cell, mask, args)` takes `bounce, friction`. A mask that does not filter is -1 for boxes and grids.

Recipes for a platformer step and a moving platform are in `ai-advanced.md`.

**Point arrays.** `xform`, `xform3` and `project` move many points kept in an f32 array. They are in Lua and in WASM (one import each, the numbers in an f32 `args` buffer, lengths in bytes, a program passes the same array as `out` to work in place, the call returns the number of points done or -1).

| Name | Arguments | Returns |
|---|---|---|
| `xform` | `src, n, turns, scale, tx, ty, [out], [stride=2]` | `out` (default `src`): each point `x, y` turned by `turns`, times `scale`, plus `tx, ty` |
| `xform3` | `src, n, m, [tx, ty, tz], [out]` | `out` (default `src`): each point `x, y, z` times the 3 x 3 matrix `m` (9 numbers, row-major, an f32 array or a table) plus `tx, ty, tz` |
| `project` | `src, n, focal, cx, cy, [near=0.01], [out]` | `out` (default `src`): each point `x, y, z` becomes `sx, sy, depth` with `sx = cx + focal * x / z` and `sy = cy + focal * y / z`. A point with `z < near` (or `z <= 0`) becomes `0, 0, -1` |

`src` and `out` are f32 arrays, `n` counts records (a negative `n` is 0 records and the call returns 0), and the call cuts `n` to the records that lie whole in both arrays. `xform` takes records of `stride` numbers (at least 2): the numbers after `x, y` are copied unchanged, so a point can carry a color or an id. `xform3` and `project` take records of 3. A positive angle rotates counter-clockwise on the screen although y points down, the direction of `rspr` and of the engine's `sin`: `xform` of `(1, 0)` by a quarter turn (0.25) is `(0, -1)`. Per point it is `x' = (x * cos(t) - y * sin(t)) * scale + tx` and `y' = (x * sin(t) + y * cos(t)) * scale + ty` with the engine's `sin` and `cos`. `out` may be `src`. A NaN coordinate gives NaN, not an error. `project` leaves y pointing down like the screen, so a camera that looks along +z with y up passes `-y`.

`poly(pts, [c], [n])`, `poly(pts, false, [c], [n])` and `polyfill(pts, [c], [n])` take `pts` as a table, an array of any kind (an f32 array draws a shape without making a table) or a string, and `n`, the number of points to use (default all, at most 512). Numbers are floored: a table and an f32 array with the same numbers draw the same pixels. A WASM program passes the buffer and its length.

**Records in arrays: sort, gather, scatter, select, cull.** These calls work on arrays of any kind and on records of `stride` numbers (the fields of a body, a sprite or a particle in one array). Indices count from 0. A count `n` below 0 is 0 records in Lua and in WASM, so a WASM program that means all of them passes INT32_MAX (0x7fffffff), which is cut to what fits. In WASM the methods are the imports `array_sort`, `array_gather`, `array_scatter` and `array_select`, and `cull` has the same name. Each array is passed as a pointer, its length in bytes and its kind (0 `u8`, 1 `i8`, 2 `u16`, 3 `i16`, 4 `i32`, 5 `f32`), the numbers `lo` and `hi` go in an f32 `args` buffer, and a call returns a count or -1 for an argument that cannot be used (Lua raises an error for the same argument).

| Name | Arguments | Returns |
|---|---|---|
| `a:sort` | `[key=0], [desc], [stride=1], [n]` | `a`, with its first `n` records (default: all that fit) in order of field `key`. The sort is stable |
| `a:gather` | `src, idx, [w=1], [mask]` | `a`: `a[j*w + k] = src[(idx[j] & mask) * w + k]` for each index `j` and `k` below `w` |
| `a:scatter` | `idx, src, [w=1], [mask]` | `a`: `a[(idx[j] & mask) * w + k] = src[j*w + k]`, in order of `j` |
| `a:select` | `out, lo, hi, [mask], [i=0], [n]` | the number of indices written to the `i32` array `out`: the `j` in `[i, i + n)` with `lo <= (a[j] & mask) <= hi` |
| `cull` | `arr, n, stride, field, [out_oldindex], [lo=1], [hi]` | the number of records kept |

`a:sort` keeps equal keys in their old order, in both directions. A NaN key sorts last whether `desc` is set or not. `-0` and `0` are equal keys. An `i32` array is compared as integers, so values above 2^24 stay in order. `key` must be below `stride`. A tail shorter than a record stays where it is. Without `stride` the numbers themselves are sorted.

`a:gather` reads `idx` as integers of any kind, with `mask` (default -1, all bits) applied first. A position outside `src` gives 0. The number of records is the shorter of `idx` and `a` divided by `w`. A value is converted as `a[i] = src[i]` would, so a `f32` source is floored into an integer array. `a:scatter` is the inverse: the last write to an element wins, and a position outside `a` is dropped. When `a` and `src` are one array, the calls see their own writes, as `a:add` does.

`a:select` stops when `out` is full, so the count is at most the length of `out`. A `f32` array is compared by value (`mask` -1) or floored and masked, and a NaN never matches. `lo` and `hi` are numbers, so an `i32` value above 2^24 is matched only as exactly as an `f32` holds it.

`cull` moves the records of the first `n` whose number at `field` is in `[lo, hi]` (default: 1 or more, no upper limit) to the front, in order, and sets the rest of the first `n` records to 0. `out_oldindex` (an `i32` array) receives the old index of every kept record, as many as it holds, so a parallel array can follow with `a:gather(b, out_oldindex)`.


**Neighbor counts, elementwise functions and grid reads.** `d:neighbors`, `a:op` and `sample` work on typed arrays of any kind. They are in Lua and in WASM (`neighbors`, `array_op` and `sample` imports: each array is a pointer, its length in bytes and its kind 0 `u8`, 1 `i8`, 2 `u16`, 3 `i16`, 4 `i32`, 5 `f32`, a float goes in an f32 `args` buffer, the call returns the number of elements done or -1).

| Name | Arguments | Returns |
|---|---|---|
| `d:neighbors` | `src, w, [r=1], [v], [diag=true]` | `d`: `d[i]` is the number of cells in the `(2r+1)` by `(2r+1)` window around cell `i` of the `w`-wide grid `src` (cell `i` itself excluded) that hold `v` (default: not 0) |
| `a:op` | `name, [b or k], [i], [n], [step]` | `a`: each element of the span becomes `name` of itself (`sqrt`, `abs`, `floor`, `sin`, `cos`) or of itself and `b[j]` or the number `k` (`div`, `min`, `max`, `atan2`) |
| `sample` | `grid, w, x, y, [mode=0], [wrap=0]` | the grid read at the point `x, y` (a number) |
| `sample` | `grid, w, xs, ys, out, [mode=0], [wrap=0], [n]` | `out`: `out[j]` is the grid read at `xs[j], ys[j]` |

`neighbors` counts the cells that lie in the grid: outside it counts 0. `diag` means "the eight neighbors" here and in `astar`, `d:distmap` and `a:flood`, but the default differs: true for `neighbors`, false for the other three. `diag = false` counts only the four arms of the cross, `r` cells long each. The grid has `#src // w` rows and `d` gets the cells that fit in both arrays. A cell holds `v` when `src` would store `v` in it, as `a:count(v)` decides, and the count is stored like a write of `d[i]` (a `u8` array wraps at 256). `d` and `src` must be different arrays.

`a:op` uses the engine functions of the same name on each element: `sin` and `cos` take turns, and `sin` is the negative of the usual sine because y grows downward (as in PICO-8: `sin(0.25)` is -1, so `a:op("sin")` gives `-math.sin(2 * math.pi * x)`), `atan2(a[j], b[j])` is `atan2(dx, dy)` in turns, `sqrt` of a negative number is 0, and `div` by 0 gives infinity in an f32 array (an integer array stores the saturated integer of infinity: 2147483647 or -2147483648 in `i32`, 255 in `u8`), and 0 / 0 stores 0. For `sqrt`, `abs`, `floor`, `sin` and `cos` the second argument is unused but keeps its place: `a:op("sqrt", nil, 1, 3)` starts at element 1, while `a:op("sqrt", 1, 3)` ignores the 1 and the 3 and runs over the whole array. `b` is read from the same start `i` with the same `step` as `a`, and `n` is cut to the shorter array. An integer array stores the floored result. The arithmetic is float32.

`sample` reads `grid` (any kind, `#grid // w` rows) at cell-center coordinates: the center of cell `(cx, cy)` is `(cx + 0.5, cy + 0.5)`, so `sample(g, w, 0.5, 0.5)` is `g[0]`. `mode` 0 is bilinear interpolation of the four cells around the point, `mode` 1 is nearest-neighbor (the cell that holds the point). A point outside the grid repeats the edge cells. `wrap` repeats the grid instead: bit 1 for x and bit 2 for y (`wrap = 3` for both). The array form fills `out` for the shortest of `xs`, `ys`, `out` and `n` (in WASM the import has no `n`, and it returns the number of points where Lua returns `out`). A `mode` other than 0 and 1 is an error in Lua and -1 in WASM, `wrap` is not checked (the two low bits are used), and a NaN coordinate reads 0.

**Drawing lists.** `drawlist` and `shapelist` draw many shapes from one array in one call. Each shape is drawn like the single call (`pset`, `line`, `rect`, `rectfill`, `circ`, `circfill`, `tri`, `trifill`, `ovalfill`, `polyfill`), so `camera`, `clip`, `fillp`, `pattern`, `dither`, `drawmode` and a target sheet apply as they do to a loop of calls. `drawlist` is in Lua and in WASM, `shapelist` is Lua only.

| Name | Arguments | Returns |
|---|---|---|
| `drawlist` | `kind, list, n, [stride], [color], [dash]` | the number of records drawn |
| `shapelist` | `list, n` | the number of records drawn |

`kind` is a name (`"pset"`, `"line"`, `"rect"`, `"rectfill"`, `"circ"`, `"circfill"`) or the constant of the same name (`DLIST_PSET` 0, `DLIST_LINE`, `DLIST_RECT`, `DLIST_RECTFILL`, `DLIST_CIRC`, `DLIST_CIRCFILL` 5). `list` is an `array()`, normally `f32`. A record is the fields of the single call: `x, y` for a pset, `x0, y0, x1, y1` for a line, `rect` and `rectfill` (any two opposite corners), `x, y, r` for a circle. `stride` is the number of fields between two records and defaults to the fields of the shape, so a record can carry other numbers after them (a color, a life count). A stride below the fields of the shape is an error. `n` counts records and is cut to the records that lie whole in `list`. A negative `n` is 0 records. A field is floored as `pset(x, y)` floors it. `color` (0 to 15, default the current color) is the color of the whole call, and the current color is the same afterwards.

`dash` (lines only) is `on + off * 256`: `on` pixels drawn, then `off` pixels skipped. The pattern starts at the first pixel of the first line and continues across the lines of the list, so a polyline of segments is one dash pattern. A line that starts where the one before ended does not draw that pixel twice. Each call starts the pattern again. `dash` 0, or `off` 0, draws solid lines.

In WASM `drawlist(kind, list, len, n, stride, color, dash)` takes the f32 array and its length in bytes (4-byte aligned). `stride` 0 is the width of the shape, `color` -1 is the current color, and the call returns the number of records drawn, or -1 for a kind that does not exist, a stride below the fields or an unaligned list. An `n` below 0 draws 0 records and returns 0, so a program that means all passes INT32_MAX (0x7fffffff).

`shapelist` takes records of 12 numbers, drawn in list order: `kind, color, pattern, flags, x0, y0, x1, y1, x2, y2, x3, y3`. `kind` is a number 0 to 9 with a constant for each: `SHAPE_PSET` 0, `SHAPE_LINE` 1, `SHAPE_RECT` 2, `SHAPE_RECTFILL` 3, `SHAPE_CIRC` 4, `SHAPE_CIRCFILL` 5, `SHAPE_OVALFILL` 6, `SHAPE_TRI` 7, `SHAPE_TRIFILL` 8 and `SHAPE_QUADFILL` 9. The numbers 0 to 5 are those of the `DLIST_*` constants of `drawlist`. A pset takes the point `x0, y0`, a line, a rect, a rectfill and an oval take the corners `x0, y0, x1, y1`, a circle takes the center `x0, y0` and the radius `x1`, a triangle `x0, y0, x1, y1, x2, y2` and a quad all four points. `color` is 0 to 15. `pattern` is a `fillp` value used for this record only (0 leaves the current `fillp` as it is). `flags` is the sum of `SHAPE_OUTLINE` (1), an outline in the record's color after a filled shape, `SHAPE_PAPER` (2), a pass of the shape in color 0 (paper) with no pattern first, so the pattern does not let the background show through, and `SHAPE_HALO` (4), a halo of paper 2 pixels wide around the shape, drawn before the rest. A record with another kind is an error and nothing is drawn. A negative `n` is 0 records.

## Columns and grids

| Name | Notes |
|---|---|
| `terrain(h, p, n, pats, cam, [detail, m])` | A heightmap rendered as ground through one pinhole camera (ray marching). `cam` is the camera record below. |
| `planet(heights, surface, pats, cam)` | The same world from far, as a sphere. |
| `terrain_top(x)`, `terrain_dist(x)` | The top row and the depth of the drawn ground (or the nearest grid wall) in screen column x. |
| `cam_project(cam, gx, gz, h)` | Lua only: the screen point `sx, sy, depth` of a ground point (`nil` behind the camera). |
| `gridview(cells, mats, w, pats, portals, cam, [tex], [panels], [seen])` | Raycasted rooms on a cell grid with portals. `cells` is exactly `w*h*2` floats and `mats` exactly `w*h*6` bytes, so `h = #cells // (2 * w)`. Anything else is refused. `tex`: wall bitmaps (a material is a picture, not only a 4x4 pattern). `panels`: thin walls inside a cell at an offset, slid sideways (doors, push walls), 8 floats each. `seen`: set to 1 in the cells the rays entered. With `seen` given the call draws at column width 1 when `cam[CAM_CW]` is 0. `COL_FLAT` in `cam[CAM_FLAGS]`: floors and ceilings are the screen-fixed pattern of their material. |
| `gridspr(list, n, cam)` | Lua only, because the pictures come from a sheet: billboards cut by the grid. It reads the arrays given to the last `gridview` of the frame, so leave their contents as they are until the frame's last `gridspr`: with a portal record that is no longer valid nothing is drawn. |
| `grid_ray(cells, mats, w, portals, x, z, h, dx, dz, dh, maxs, [out], [panels])` | A gameplay ray through the same cells, portals and panels (`panels` as in `gridview`, nil: none). A ray that meets a panel returns the panel's face, the panel's cell and `u` along it. WASM: `grid_ray(cells, mats, w, portals, panels, args, out)`, `panels` length 0 for none. |
| `portal_transform`, `grid_project` | A point moved through portals, a point on the screen. Arguments in `ai/ai-advanced.md`, "Grid walls and portals". |

**The camera record** is `array(CAM_FIELDS, "f32")`, 41 floats, shared by `terrain`, `planet`, `gridview`, `gridspr` and `cam_project`. A field is read and written as `cam[NAME]`, for example `cam[CAM_EX]`. Every name is a global (Lua) or an enum constant (`tc_api.h`), and the names are the indices, in this order from 0: `CAM_EX`, `CAM_EZ`, `CAM_CELL`, `CAM_H`, `CAM_YAW_S`, `CAM_YAW_C`, `CAM_TILT_S`, `CAM_TILT_C`, `CAM_FOCAL`, `CAM_CX`, `CAM_CY`, `CAM_R`, `CAM_T0`, `CAM_STEP`, `CAM_REL`, `CAM_SUN_E`, `CAM_SUN_N`, `CAM_SUN_U`, `CAM_TMAX`, `CAM_CW`, `CAM_DTEX`, `CAM_DAMP`, `CAM_NIGHT`, `CAM_FLAGS`, `CAM_HAZE0`, `CAM_HAZEN`, `CAM_LAT`, `CAM_LON`, `CAM_AZ`, `CAM_BLOCK`, `CAM_HSCALE`, `CAM_HOFF`, `CAM_GW`, `CAM_GH`, `CAM_YSTEP`, `CAM_RECURSE`, `CAM_TEXMAT`, `CAM_TEXW`, `CAM_TEXH`, `CAM_TEXS`. The 41st is unused. The bits of `cam[CAM_FLAGS]` are `COL_RIDGE` 1, `COL_HAZE` 2, `COL_NEAREST` 4, `COL_REFINE` 8, `COL_EDGES` 16, `COL_FLAT` 32 and `COL_SOLID` 64. The faces a `grid_ray` hit names (the first result is the face plus 1) are `GRID_E` 0, `GRID_N` 1, `GRID_W` 2, `GRID_S` 3, `GRID_FLOOR` 4 and `GRID_CEIL` 5. A record shorter than 41 floats is read with zeros for the missing fields, a longer one is cut. What each field means, what a 0 does in each call, the array layouts and the costs are in `ai/ai-advanced.md`, "Column rendering" and "Grid walls and portals".

**Conventions of the grid calls.** Cell (x, z) is `cells[z * w + x]`: the row index is north, so row 0 is the south edge and a level written as text lines is flipped (`z = h - 1 - line`). A cell spans `[c, c + 1)` in both axes: the camera at 2.5 is in cell 2, and the position `(2.5, 4.5)` is the middle of cell (2, 4). `CAM_YAW_S`, `CAM_YAW_C` are the sine and cosine of the heading clockwise from north, forward = (east, north) = (sine, cosine) (`rspr` turns counter-clockwise). `cam[CAM_H]` is the eye's height above the datum, not above its cell's floor. `CAM_CX`, `CAM_CY` are screen pixels, absolute: `camera()` does not move the picture, `clip()` applies, and `drawmode`, `dither` and `fillp` do not apply (the calls write ink and paper). `dx, dz` of a ray are cells per unit of the ray's parameter, `dh` meters per unit (equal for 1 m cells). A wall drawn from a bitmap ignores the sun. The shade of a pattern wall, floor and ceiling comes from the sun. A panel's `axis` is the axis of its normal: axis 0 is the plane `x = cx + offset`.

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

In WASM the calls are `tex3(id, w, h, pix, len)`, `cam3(args, len)` with f32 `x, y, z, yaw, pitch, focal` or the `CAM_FIELDS` floats of a camera record, `mesh3(verts, len, faces, len, first, n, args, len)` with f32 `x, y, z, yaw`, and `draw3(bg, scale)`. Lengths are in bytes, and floats missing from the end of `args` are 0. `tex3` and `cam3` return 0, -1 for a bad argument, -2 for no memory. `mesh3` and `draw3` return -1 for a bad argument or without `cam3`.

**Speed.** Use `scale` 2 and keep a scene under about 1000 visible triangles (`mesh3` returns the visible faces). On an ESP32-S3 at 400x240, a scene of 548 triangles takes 22 ms at full size and 13 ms at `scale` 2, one of 1600 triangles 37 and 23 ms. Many small triangles cost more than large ones: give a distant house a box and a distant character a model of 50 to 100 triangles. A face out of view still costs about 3 us in `mesh3`, so split a large world into parts (`first`, `n`) and pass the parts near the camera.

**Memory.** On a board with PSRAM the first `cam3` takes 262 KB, which holds 3000 triangles. A 64 x 64 texture takes 5.5 KB. A board without PSRAM draws the same scenes with up to 256 triangles, for 26 KB. `draw3` returns the number of triangles that found no room, and `tiny9 check` names it.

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
- **WASM.** `gray(g, view, mode, lo, hi)`, `gray_show()`, `light(ambient, lamps)`, `reflect(row, wet, map, args)` and `smear(tmp, args)` take buffers (`engine/include/tc_api.h` has the lengths, `engine/tools/api.def` the fields). A byte of `g` is the gray 0 to 127 and bit 7 the mark, so a program with its own renderer writes there directly.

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

## Saves, settings and the system

| Name | Arguments | Returns | Where | Notes |
|---|---|---|---|---|
| `dget`, `dset` | `i`, `i, v` | number | Lua | 64 numbers, `i` = 0 to 63, in the first 256 bytes of the game's save. Each is stored as a 32-bit float: whole numbers are exact up to 16 777 216 (2^24), so keep a larger score or a bit mask in `save_put` (`string.pack("<i4", n)`) or in two slots. Call `dset` only when a value changes. `cartdata(id)` is accepted and does nothing. |
| `save_get` | `off, len` (Lua), `off, ptr, len` (WASM) | Lua: string or `nil, message`, WASM: 0 or -1 | both | The raw save area of the program. Do not mix with `dget` and `dset` in the same bytes. Its size is the board's (`save_kb`): 64 KB on the ESP32-S3 boards, 4 KB on `esp32c3-st7567`, and 1 KB on `esp32-ssd1306`, the smallest. A program that stays in the first 1024 bytes saves on every board. |
| `save_put` | `off, s` | Lua: `true` or `nil, message`, WASM: 0 or -1 | both | |
| `has` | `name` | boolean | both | Built-in parts give true: `sound music save algo` in both, `sheet array fx data` in Lua only. Of the `algo` functions, `life`, `noise`, `astar`, `distmap`, `raycast`, `fov`, `overlaps` and `flood` are Lua only. `mouse touch keyboard pointer mic modem wifi` give false. Do not test ordinary functions. `has("fast")` is for WASM programs (Lua gets false): 1 when a frame has time to spare, else 0. It is 1 on a board that runs the cart's machine code, and on the page when the program is compiled by the browser or the chip speed setting is off (`docs/cart.md`, "Programs too heavy for an interpreter"). It is 0 on a board that interprets the program, in `tiny9`, and on the page when the setting shows or keeps the speed of the chip. The answer is known in `init` and does not change while the program runs. Use it to choose how much work to do per frame. The rules of the game must not depend on it. |
| `difficulty` | none | index from 0 | both | The level the player chose in the menu, from the names of `-- difficulty:`. |
| `lang` | none | `"en"`, `"ru"`, `"uk"`, `"zh-Hans"`, `"es"`, `"pt"`, `"de"`, `"fr"`, `"ja"` | both | The language of the device. In WASM a string is written to a buffer. Use it only to choose between texts you wrote. |
| `controls` | `{A = "jump"}` or `s` | none | both | Replaces the text of the "How to play" screen while the game runs. `controls()` restores the cart's text (Lua only). |
| `hints` | `{A = "place", B = "delete"}, ["pin"]` | none | Lua | Labels of the buttons in the hint zone, for a program that declares the zone (`-- hints: yes`). `hints()` clears. A WASM module calls `hints_begin()`, `hint(key, label)` for each entry and `hints_show(flags)`. |
| `data_read` | `name, off, dst` | bytes copied, or -1 | WASM | Copies up to `dst_len` bytes of the body of the data cart `name` (a data cart of the program's own id, as the launcher lists it under the program, for example a BIOS installed once as `bios`) from byte `off` into `dst`. Returns the bytes copied: fewer at the end of the cart, 0 past it. -1 when no such cart exists, `off` is negative, the cart is a cart of blobs (`docs/cart.md`), its inflated body and its file together do not fit the data window, or the read from the store fails. The name `""` is the data cart the program was started with. A body stored raw (`pack.py --no-compress`) is read directly from flash and takes no memory. A ranged data cart (`pack.py --ranged`, flag 64 of `docs/cart.md`, set by the packers for a body that does not fit the cart file window) is never loaded whole: the program gets `cart_start(len)` with `len` = the size of the body and no `cart_buffer` call, and reads it with `data_read("", ...)`. A ranged body deflated in blocks (`docs/cart.md`, Blocks) is inflated one 64 KB block at a time, using at most 128 KB of the data window. A deflated body that is not ranged is inflated whole into the data window once. A read does not change the music that plays. |
| `engine` | none | whole number | Lua | The engine version the program runs on (`TC_ENGINE_VERSION`, 1 in release 1.0). A WASM module imports `engine_version()`. Use it to choose a path on a later engine. A function you call anyway needs no such check, because the packer writes the lowest engine version each cart needs (`docs/versioning.md`). |
| `menuitem` | `i, label, f` | none | Lua | A line in the system menu, 1 to 8. |
| `data` | `[name]` | blob | Lua | Read-only data of the cart, see `docs/cart.md`, Blobs. `data()` lists the names. It also finds the blobs of data carts made for this program (`docs/cart.md`, "Data carts for a Lua program"): one such blob is held at a time, and reading another makes the earlier one an error to use. A blob that does not fit the data window is an error ("no memory"). With a song or a module loaded the window is smaller, see `data_read`. |
| `require` | `name` | value | Lua | A part of a program of several files. |

The system menu and the settings (volume, music, sounds, invert, picture mode for a program that calls `blit_pal`, language, chip speed, difficulty), the "How to play" screen and "About this game" are drawn by the device. A game declares its help, difficulty, hint zone, shelf and made-with line in the leading comment lines or in the cart header (`-- how:`, `-- controls:`, `-- difficulty:`, `-- hints: yes`, `-- shelf:`, `-- made-with:`, see `docs/cart.md`).

## Not on Tiny9

These calls print one console line and do nothing: the PICO-8 memory map (`peek poke peek2 poke2 peek4 poke4 memcpy memset reload cstore` and `@x %x $x`), `save load folder ls info resume serial trace`, `#include`, `pal(c0, c1, 1)` and `pal(c0, c1, 2)`, `extcmd` except `pause reset go_back shutdown`, `stat(16..26)`, `stat(46..56)`, `stat(30..39)`, some P8SCII codes, and `sfx(n)` and `music(n)` with a bank number. `mouse()` does not exist.

## Constants

`BTN_LEFT` 0, `BTN_RIGHT` 1, `BTN_UP` 2, `BTN_DOWN` 3, `BTN_A` 4, `BTN_B` 5, `BTN_X` 6, `BTN_Y` 7, `BTN_START` 8, `BTN_SELECT` 9. `KBD_DIGITS` 1, `KBD_UPPER` 2. `BLIT_FLIP_X` 1, `BLIT_FLIP_Y` 2, `BLIT_ROT_90` 4, `BLIT_ROT_180` 8, `BLIT_ROT_270` 12, `BLIT_OPAQUE` 16. `PAL_BPP8` 0, `PAL_BPP4` 1, `PAL_BPP2` 2, `PAL_RGB565` 3, `PAL_BACKDROP` 32, `PAL_COLOR` 64, `PAL_PREFER_THRESHOLD` 256, `PAL_PREFER_TONES` 512, `PAL_PREFER_BAYER` 768, `PAL_PREFER_CONTRAST` 1024, `PAL_PREFER_ATKINSON` 1280. `PIC_THRESHOLD` 0, `PIC_TONES` 1, `PIC_BAYER` 2, `PIC_CONTRAST` 3, `PIC_ATKINSON` 4. `WAVE_SQ12` 0, `WAVE_SQ25` 1, `WAVE_SQ50` 2, `WAVE_SQ75` 3, `WAVE_TRI` 4, `WAVE_SAW` 5, `WAVE_NOISE` 6, `WAVE_TAB0` 7, `WAVE_TAB1` 8, `WAVE_TAB2` 9, `WAVE_TAB3` 10. `DRAW_INK` 0, `DRAW_XOR` 1, `DRAW_PAPER` 2. `ALIGN_LEFT` 0, `ALIGN_CENTER` 1, `ALIGN_RIGHT` 2. `HINTS_PIN` 2. `ICON_LR` 10, `ICON_UD` 11, `ICON_DPAD` 12. `PCM_RATE` 22050, `PCM_RING` 1024. `SCREEN_W`, `SCREEN_H`.

## WASM programs

A WASM program is a module that imports functions of the module `env` (only those of `api.def`, an unknown import makes the load fail) and exports `init`, `update` and `draw`, or `run` for a program with its own loop. `engine/include/tc_api.h` declares the imports and the constants for C. Build with `sh engine/tools/build_wasm_prog.sh src.c out.wasm` (`zig cc --target=wasm32-freestanding`, no libc). `examples/c-example/main.c` is a complete example with a data cart.

Limits:

- A module is at most 512 KB. Its memory is at most the board's Lua heap (`heap_kb`).
- One call may run 1 000 000 loop turns and function entries, then stops with the error "time budget". For Lua the budget is 2 000 000 VM instructions a call, which also counts the steps of pattern matching and the elements `table.move`, `table.insert` and `table.remove` shift. Work inside the engine's functions does not count.
- In both runtimes the engine may stop a program with the same error when one call of `init`, `update` or `draw` (`_init`, `_update`, `_draw`) keeps the chip busy for many seconds, whatever its count is.
- Accepted instructions: WebAssembly 1.0 (MVP), sign extension, saturating float-to-int conversion, `memory.copy` and `memory.fill`. Compile without anything newer (SIMD, threads, reference types, exceptions, tail calls, `memory.init`, blocks with parameters, several results). A module that is damaged or uses something else stops with "damaged module", the reason and the byte.
- A module can import functions only.
- On a board a module whose recursion would overflow the stack stops with the error "the engine stack is used up".
- WASM has no sheets, so `gridspr`, `sheetcols` and the other sheet functions do not exist there. A WASM program builds the `tex` bytes of `gridview` itself, column-major: `texw` columns of `ceil(texh / 8)` bytes, texel row 0 the most significant bit of a column's first byte, 1 = ink.
- The shell group `sys_*` is for the launcher only.
