-- name: Lua Example
-- id: lua-example
-- how: Ⓐ start, play again
--   ★ stars: points
--   ♥ bombs: lose a life
--   Ⓑ dash: faster basket
-- controls: left/right=move B=dash A=start, play again
-- hints: yes
-- shelf: Examples
--
-- STARTER: a complete one-screen game in one file; copy it when you write a game and cannot run it.
-- Each section says what it shows and which API names it uses. Keep the order: layout, art, sound, state, events,
-- update, draw, loop. The header lines above are read by the console, which draws "How to play" itself:
-- never draw a help screen. Nothing below writes a screen size as a number, so the file runs on 400x240, 400x300, 384x168,
-- 128x64 and the sizes between (check: tiny9 check game.lua --board esp32s3-st7305-400x300 / esp32s3-st7305-384x168 / esp32c3-st7567-128x64).
-- Size matters on the smallest board (128x64: 112 KB Lua heap): keep the file about this size or smaller, see ROOMY.

----------------------------------------------------------------------------------------------------------------------
-- 1. LAYOUT from the display
-- Shows: sizes come from the display and the font, never from constants. With "-- hints: yes" the console keeps
-- 12 rows at the bottom for button labels, and height() is already 12 smaller (from _init on).
-- ROOMY is false on the 128x64 class. Its heap cannot hold sound, the effect library (transition, title{}, gameover{},
-- jingle, tween: about 16 KB, loaded on first use) and a game this size together; shake, flash, freeze, emit and popup
-- are in the core and cost nothing there. "not enough memory" in `tiny9 check --board esp32c3-st7567-128x64` means that.
-- API: width, height, text_width, min, max, mid
----------------------------------------------------------------------------------------------------------------------
local W, H = 400, 240         -- usable screen size, set in _init
local CH = 10                 -- height of a font 0 text cell (6 x 10)
local U = 1                   -- pixel unit of the art: 4 on 400x240, 3 on 384x168, 1 on 128x64
local ROOMY = true

local function centered(s, y) -- print a line in the middle of the screen width
  print(s, (W - text_width(s)) // 2, y, 7)
end

----------------------------------------------------------------------------------------------------------------------
-- 2. ART as text
-- Shows: a picture is a list of strings, one per pixel row ('#' ink, '.' transparent). Make them once, never in _draw.
-- On a 1-bit screen things differ by shape: a wide bowl (you), a spiky star (good), a round bomb with a fuse (bad).
-- API: sprite, rspr (scaled by U; its third argument turns the picture by a fraction of a full turn, 0 = not turned)
----------------------------------------------------------------------------------------------------------------------
local BASKET = sprite{
  "#.........#", "#.........#", "#.........#", ".#.......#.", ".#########.",
}
local STAR = sprite{
  "...#...", "..###..", "#######", ".#####.", "..###..", ".##.##.", ".#...#.",
}
local BOMB = sprite{
  "....##.", "...#...", "..###..", ".#####.", "#######", "#######", ".#####.",
}

----------------------------------------------------------------------------------------------------------------------
-- 3. MUSIC and SOUND
-- Shows: a tracker grid for the title (rows are steps, | separates 3 channels), a 3-track song for play (a noise track
-- is a drum), a sound by name and a sound made from numbers. Start a tune once on a state change, never every frame;
-- never build volume screens: the console menu has them.
-- API: music(text, loop), music{tempo, loop, tracks}, music_tempo, music(), sfx("name"), sfx{wave, freq, slide, ms, vol}
----------------------------------------------------------------------------------------------------------------------
local function title_music()
  music([[tracker
tempo 110  rows 4
inst 1 wave=sq50 vol=0.5 release=60
inst 2 wave=tri  vol=0.6
inst 3 wave=noise vol=0.4 release=30
pattern a
C-4 01 ... ... | C-2 02 ... ... | C-5 03 ... ...
E-4 01 ... ... | ... .. ... ... | ... .. ... ...
G-4 01 ... ... | G-2 02 ... ... | C-5 03 ... ...
=== .. ... ... | === .. ... ... | ... .. ... ...
]], true)
end

local function play_music()
  music{tempo = 128, loop = true, tracks = {
    {wave = "sq25",  vol = 0.25, notes = "o5 l8 cegecege dfafdfaf"},
    {wave = "tri",   vol = 0.45, notes = "o2 l4 cgcgdada"},
    {wave = "noise", vol = 0.15, release = 30, notes = "l8 crcrcrcr crcrcrcr"},
  }}
end

----------------------------------------------------------------------------------------------------------------------
-- 4. STATE
-- Shows: one `state` variable ("title" | "play" | "over"); everything the game remembers is set before the first
-- frame so _draw never reads nil; the best score comes from the save. Difficulty grows with the score, not with a level counter.
-- API: dget (0 when nothing was saved), rnd, add
----------------------------------------------------------------------------------------------------------------------
local state, tick = "title", 0
local items = {}                                  -- falling things {x, y, vy, bomb, a}
local score, best, lives = 0, 0, 3
local px, py = 0, 0                               -- the basket

local function new_run()
  items, score, lives, tick = {}, 0, 3, 0
  px, py = W / 2, H - 4 * U
end

local function spawn()                            -- faster and more bombs as the score grows
  add(items, {
    x = 4 * U + rnd(W - 8 * U), y = CH + 3 * U, a = rnd(1), bomb = rnd(1) < min(0.2 + score / 1500, 0.5),
    vy = H / 90 * (1 + score / 600) * (0.8 + rnd(0.4)),
  })
end

----------------------------------------------------------------------------------------------------------------------
-- 5. EVENTS with juice
-- Shows: every pickup, hit and end gets a sound and a burst of particles or a popup; a strong hit adds shake and a
-- freeze. Durations are in updates.
-- API: emit(kind,x,y,n), popup(text,x,y,frames), shake(px,frames), flash(frames), freeze(frames), dset
----------------------------------------------------------------------------------------------------------------------
local function catch_star(it)
  score = score + 10
  del(items, it)
  sfx("coin")
  emit("sparks", it.x, it.y, 8)
  popup("+10", it.x, it.y - 4 * U)
  if score % 100 == 0 then                        -- every 100 points: a custom sound, a flash, a faster song
    sfx{wave = "sq50", freq = 330, slide = 330, ms = 240}
    flash(4)
    music_tempo(128 + score // 10)
  end
end

local function hit_bomb(it)
  lives = lives - 1
  del(items, it)
  sfx("explosion")
  emit("explosion", it.x, it.y)
  shake(5, 10)
  freeze(3)                                       -- hit-stop: _update pauses for 3 updates, _draw keeps running
  if lives <= 0 then
    state = "over"
    music()                                       -- stop the song
    if score > best then
      best = score
      dset(0, best)                               -- write a save slot only when its value changes
    end
  end
end

----------------------------------------------------------------------------------------------------------------------
-- 6. PLAY update
-- Shows: input (btn: held, btnp: pressed this update), speeds that scale with the screen, a box test, deleting from a
-- list while walking it with all() (safe).
-- API: btn, BTN_*, all, del, abs
----------------------------------------------------------------------------------------------------------------------
local function update_play()
  local sp = max(2, W // 40) * (btn(BTN_B) and 2 or 1)           -- B dashes
  if btn(BTN_LEFT) then px = px - sp end
  if btn(BTN_RIGHT) then px = px + sp end
  px = mid(6 * U, px, W - 6 * U)
  if tick % max(10, 36 - score // 40) == 0 then spawn() end
  for it in all(items) do
    it.y = it.y + it.vy
    it.a = it.a + 0.02
    if abs(it.x - px) < 6 * U and abs(it.y - py) < 3 * U then
      if it.bomb then hit_bomb(it) else catch_star(it) end
    elseif it.y > H then
      del(items, it)
    end
  end
end

----------------------------------------------------------------------------------------------------------------------
-- 7. DRAW
-- Shows: cls(0) first (the screen is not cleared for you), art in color 7, a HUD from the font cell, a title and a
-- game over box laid out from W, H and the text width, big letters with font(2) and text_scaled, a paper box behind
-- text that sits on moving art. (title{} and gameover{} are ready-made screens, see ai.md; they need ROOMY.)
-- API: cls, rspr, line, rect, rectfill, print, font, text_scaled, text_width, sin
----------------------------------------------------------------------------------------------------------------------
local function draw_play()
  cls(0)
  for it in all(items) do rspr(it.bomb and BOMB or STAR, it.x + sin(it.a) * 2 * U, it.y, 0, U) end
  rspr(BASKET, px, py, 0, U)
  line(0, CH, W - 1, CH, 7)                       -- HUD rule
  print("★" .. score, 2, 1, 7)
  local hearts = string.rep("♥", lives)
  print(hearts, W - text_width(hearts) - 2, 1, 7)
end

local function draw_title()
  cls(0)
  font(2)
  local sc = max(1, W // 160)
  text_scaled("STAR CATCH", (W - text_width("STAR CATCH") * sc) // 2, H // 8, sc, 7)
  font(0)
  rspr(STAR, W * 0.22, H * 0.58, 0, U)            -- the three things of the game
  rspr(BOMB, W * 0.78, H * 0.58, 0, U)
  rspr(BASKET, W / 2, H * 0.62, 0, U)
  if best > 0 then centered("best " .. best, H - 2 * CH - 2) end
  if tick // 15 % 2 == 0 then centered("Ⓐ start", H - CH - 1) end       -- a blinking prompt
end

local function draw_over()
  draw_play()
  local x, y = W // 6, H // 2 - 2 * CH
  rectfill(x, y, W - x, y + 4 * CH, 0)            -- a paper box behind text that sits on moving art
  rect(x, y, W - x, y + 4 * CH, 7)
  font(2)
  centered("GAME OVER", y + 4)
  font(0)
  centered("★" .. score .. "  best " .. best, y + 22)
  centered("Ⓐ again", y + 22 + CH)
end

----------------------------------------------------------------------------------------------------------------------
-- 8. THE LOOP: _init, _update, _draw
-- Shows: state switching; a transition covers the screen, runs a function while it is covered, uncovers it;
-- hints{} gives the strip under the screen one label for each button that cannot be guessed (face buttons, hold
-- actions, mode switches; never the plain d-pad).
-- API: transition(kind, frames, f), transitioning, hints, btnp
----------------------------------------------------------------------------------------------------------------------
local function begin_play()                       -- runs while the screen is covered (at once when not ROOMY)
  new_run()
  state = "play"
  play_music()
end

local function go(kind)                           -- kinds: "iris" "fade" "wipe" "blinds" "dissolve"
  sfx("select")
  if ROOMY then transition(kind, 20, begin_play) else begin_play() end
end

function _init()
  W, H = width(), height()
  U = max(1, min(W // 100, H // 50))
  ROOMY = W >= 200
  best = dget(0)
  new_run()
  title_music()
end

function _update()
  tick = tick + 1
  if state == "play" then
    hints{B = "dash"}
    update_play()
    return
  end
  hints{A = state == "title" and "start" or "again"}
  if btnp(BTN_A) and not (ROOMY and transitioning()) then go(state == "title" and "iris" or "fade") end
end

function _draw()
  if state == "title" then draw_title()
  elseif state == "play" then draw_play()
  else draw_over() end
end
