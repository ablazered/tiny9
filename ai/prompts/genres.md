# Genre notes: numbers and specifics, one block per genre

Open the block of your genre; skip the rest. Every number is a starting point tested at 30 fps on this engine unless a source is named; tune by playing. Each block: the moment to aim at, the numbers, the feel, and the tells (what makes this genre look generated).

## Timing and feel (any game with real-time control)
- Respond in the same frame as the press; never an animation or timer between a button and its change (Swink, *Game Feel*).
- Weight: `vx = vx * 0.72 + dir * 1.0`, clamped to 3.2 px per frame (90 % of top speed in 5 frames, stops in 8). Grid games, cursors and menus move one cell per press at once, but slide the drawing over 4 to 6 frames.
- Forgive: 3 frames of coyote time and of jump buffer, a hitbox 2 px smaller than the sprite on each side, 60 to 90 frames of blinking immunity after damage.
- Warn: at least 10 frames of a sign before danger (a closing ring, a blink, a rising tone `sfx{wave = "sq25", freq = 300, slide = 800, ms = 330, vol = 0.4}`).
- Squash and stretch on landing: a squashed frame (2 px wider, 2 px lower) for 3 frames. Permanence: what is destroyed leaves a mark that stays (up to 60, drop the oldest). Camera with lag: `cx += (aim - cx) * 0.15`. Count numbers up: `shown += ceil((score - shown) * 0.3)`. (Vlambeer, "The art of screenshake"; Jonasson and Purho, "Juice it or lose it".)
- Chains rise a semitone per step: `freq * 1.06 ^ min(n, 12)`.

## Camera and light (any game with a moving camera or a sun)
One world→screen transform for everything: whatever stands at the same depth scales and moves together (ground and the buildings on it, the rocket and its pad); perspective changes scale only with depth. One light vector for everything: the sun's screen position, cast shadows (away from the sun) and face shading all come from it. A day runs east to west: viewed facing south, the sun moves left to right and shadows sweep right to left.

## Platformer
**Moment:** a jump that lands exactly where meant, and a landing you feel. **Look:** silhouette or ink on paper; ground solid ink with a 1 px paper line on top and grass ticks every 4 px; platforms 4 px bars; 2 or 3 outline hills at 0.3 times the camera.
**Numbers:** tile 16 px; sprite 14x16, hitbox 10x14; run `vx = mid(-2.4, vx * 0.8 + dir * 0.6, 2.4)`; gravity 0.5, fall cap 8, jump `vy = -6.2` (rises 38 px, flies 60 px), so gaps of 3 tiles and steps of 2 tiles at most; coyote and buffer 3 frames; short hop when A is released.
```lua
-- solid[ty][tx] (indices from 0), MW x MH tiles; move x then y, each tested
function blocked(x, y, w, h)
  for ty = flr(y / 16), flr((y + h - 1) / 16) do
    for tx = flr(x / 16), flr((x + w - 1) / 16) do
      if tx < 0 or tx >= MW then return true end
      if ty >= 0 and ty < MH and solid[ty][tx] then return true end
    end
  end
  return false
end
-- per frame:
if btnp(4, -1) then p.buffer = 3 end
p.buffer = max(0, p.buffer - 1)
p.coyote = p.ground and 3 or max(0, p.coyote - 1)
if p.buffer > 0 and p.coyote > 0 then p.vy, p.buffer, p.coyote = -6.2, 0, 0 on_jump() end
if not btn(4) and p.vy < -2 then p.vy = -2 end
p.vy = min(p.vy + 0.5, 8)
p.x += p.vx
if blocked(p.x, p.y, p.w, p.h) then p.x -= p.vx p.vx = 0 end
p.y += p.vy
local was = p.ground
if blocked(p.x, p.y, p.w, p.h) then
  p.y -= p.vy
  while not blocked(p.x, p.y + sgn(p.vy), p.w, p.h) do p.y += sgn(p.vy) end
  p.vy = 0
end
p.ground = p.vy >= 0 and blocked(p.x, p.y + 1, p.w, p.h)
if p.ground and not was then on_land() end
```
Camera: `cam += (p.x + 30 * p.face - 200 - cam) * 0.1`, clamped to the level; `camera(flr(cam), 0)` for the world (call `particles()` inside it), `camera()` for the HUD.
**Feel:** jump chirp `sfx{wave = "sq50", freq = 300, slide = 900, ms = 110}` and a stretched frame; land: squash 3 frames, `emit("dust", p.x + 7, p.y + 16, 4)`, a soft thud; stomp: `vy = -4`, popup, `shake(2, 6)`, `freeze(1)`; death: `freeze(5)`, respawn at the checkpoint within 20 frames.
**Levels:** screen 1 is safe flat ground; each element is introduced safely, developed, combined, then tested before a checkpoint (Nintendo, as described by Game Maker's Toolkit); a checkpoint every 400 px, a death costs at most 15 s.
**Tools:** `gridmove` (a plain array of tiles) or `mapmove` (a sheet map) moves the player against solid tiles, `boxes_move` against moving platforms and crates, and `vec_collide` after `vec_step` lets particles and pickups land on the tiles.
**Tells:** a square player; floating platforms with no ground; dithered ground; a camera locked to the player; a silent jump.

## Shooter (side, fixed screen, twin-direction)
**Moment:** a wave melts under your fire and every kill answers. **Look:** line art or ink on paper; 60 fixed far stars at 0.25 px per frame, near streaks at 3 px; kills leave drifting debris.
**Numbers:** ship 24 to 30 px, hitbox 16x7; fodder 14 to 20 px, heavy 24 to 30; player shots 10x3 px, 9 px per frame, one every 6 frames while A is held (never require tapping); enemy shots round 4 px with a hollow center, 3 px per frame (outrunnable), aimed once with `atan2`.
**Structure:** waves of 15 to 20 s with 2.5 s of nothing dangerous; formations of 3 to 6 on a sine path `y = y0 + sin(age / 36) * 28`; a heavy charges 12 frames (closing ring, rising tone) before it fires and takes 5 or 6 hits; a boss every 4 waves; 3 lives; a bomb on B (2 per life). Gun upgrades at fixed scores, never random drops.
**Feel:** muzzle circle 2 frames, recoil 1 px; kill sound rises a semitone per kill within 24 frames.
**Tools:** keep bullets and ships as records in f32 arrays: `a:add` moves all of them in one call, `vec_step` adds drag, `segs_circles` finds the bullets that crossed a ship in this frame (a fast bullet cannot skip over it), `overlaps` tests body against body, and `rnd(t, weights)` picks the next enemy type.
**Tells:** 2 px bullets; enemies in straight lines; a random stream with no waves; an aimed shot with no warning; a dithered nebula.

## Puzzle (sokoban, falling blocks, 2048, match-3, sliding)
**Moment:** the click when a piece falls into place and the board answers with a chain. **Look:** each kind of piece has its own shape (circle, diamond, square, star, cross), not only its own pattern; rounded tiles with thick outlines.
**Numbers:** cells 16 to 24 px, the board 60 % or more of the screen height; sokoban up to 17x10 cells of 20 px; falling blocks: a 10x16 well of 14 px cells, fall interval in frames per row by level 24, 20, 16, 13, 10, 8, 6, 4, 3; lock delay 12 frames; a 7-piece bag; soft drop 2 frames per row.
**Feel:** every move slides over 4 to 6 frames while input stays open; a move ticks, a push thuds, an invalid move buzzes and shakes 2 px; a match pops (grows 4 px for 3 frames) and the chain sound rises; a line clear flashes 8 frames.
**Fairness:** undo on B (up to 50 states); hold B 30 frames to restart; never an unsolvable state (hand-made levels, generated backwards, or checked by search in `_init`); level 1 solved in 10 s, one new idea per level.
**Cyrillic words:** a Cyrillic letter is 2 bytes, so `sub(word, i, i)` cuts it in half; split into whole letters once:
```lua
function letters(word)
  local out = {}
  for _, c in utf8.codes(word) do add(out, utf8.char(c)) end
  return out
end
```
**Tells:** pieces that differ only by a letter or a dither; teleporting pieces; a small board in the middle of white; no undo.

## Board and card (chess, checkers, minesweeper, cards; a d-pad cursor)
**Moment:** pick up a piece, see where it can go, put it down with a click. **Look:** pieces as symbols, not small realistic drawings; ink, paper ring, ink outlines keep them readable on both square colors (Krystman, Pico Checkmate devlog).
**Numbers:** no mouse: a cursor from frame 1, one cell per `btnp`, A selects, B cancels; the cursor a 2 px frame 2 px outside the cell, blinking. 8x8 board of 28 px cells at x = 8, y = 8, side panel from x = 250. 3x3 boards: 56 px cells. Minesweeper 16x12 of 18 px. Cards 44x62 px. Connect Four 7x6 of 30 px, discs differ by fill, never by dither. Sea battle: two 10x10 grids of 18 px at x = 8 and x = 212, y = 40. Check `x0 + cols * cell <= 392` and `y0 + rows * cell <= 232`.
**Feel:** A lifts the piece 2 px and marks every legal target; a move slides 8 frames (`outQuad`); an illegal target buzzes; a captured piece flies to the panel; the computer "thinks" at least 20 frames, at most 2,000 evaluations per frame, beatable.
**Tells:** pieces as letters; mouse code; a board in a quarter of the screen; no move animation.

## Racing (road view or top-down)
**Moment:** the road rushing at you as you clip a bend at full speed. **Look:** line art or silhouette; ground mostly paper with stripes, never a dithered road.
**Numbers:** speed 0 to 4: A adds 0.12 per frame, release takes 0.06, B brakes 0.2; km/h `flr(speed * 40)`. Road view: `px` in -1..1, `px += dir * speed * 0.02 - curve * speed * 0.006`; off the road `speed *= 0.96` with shake and dust; bends `tcur = sin(pos / 900) * 1.2`, `curve += (tcur - curve) * 0.05`, road center shifted by `curve * (1 - s) ^ 2 * 140` with `s` 0 to 1 down the road; horizon y = 96; car 28x16 px; rivals width `70 * s`.
**Feel:** edge stripes every 8 units, posts every 20; engine `sfx{wave = "saw", freq = 90 + speed * 55, ms = 120, vol = 0.25}` every 6 frames; a crash: speed to 25 %, `shake(3, 8)`, 30 frames of immunity, never the end of the race; a 3, 2, 1, GO countdown; a lap 60 to 90 s, timer `m:ss.cc`, best lap saved.
**Tells:** a road that never curves; speed you cannot see; a rectangle car; a silent engine.

## RPG and adventure
**Moment:** a door opens on a new room and you know where to go. **Look:** woodcut (hatched walls, paper floors) or night (light around the player); one room per screen, 25x15 tiles of 16 px.
**Numbers:** player 14x14, 1.5 px per frame, four facings; an edge moves to the next room with a 6 to 12 frame `transition`; A acts on the thing in front, usable things show a bobbing `Ⓐ` within 24 px; fights: enemy 32x32 or larger, HP bars 40x6, a menu of up to 4 lines; player HP 30, attack 4 to 7, enemies 12 and 24 HP, 4 to 6 turns per fight.
**Feel:** the attacker lunges 8 px (`outBack`), damage pops up, the HP bar drains over 10 frames; a chest sparkles with a jingle; one ambient motion per room.
**Structure:** the goal readable in 5 s from the first room (an NPC's icon bubble, the locked door with its key icon); rooms, fight types, key items and endings as many as the game needs; save the room and flags with `dset` on entering. Speech: icon bubbles, not dialog text (short.md "No text"); a demake keeps the original's lines.
**Tells:** walls of text; an `@` player; fights with no animation; a map larger than the game.

## Arcade score chaser (dodgers, runners, catchers, snake, one button)
**Moment:** a near miss that pays, and "one more run" after a death you know was yours. **Look:** silhouette or chunky; one large shape dominates; speed shows as ground ticks and dust.
**Numbers:** player 20 to 40 px, obstacles 12 to 24; speed `2 + min(3, tick / 600)` px per frame; nothing dangerous for 75 frames; spawn from 6 hand-made chunks, never the same twice, always passable; the first run ends around 30 s.
**Score:** survival pays little (1 per second), risk pays: a near miss within 6 px +5, a pickup next to an obstacle 10, a multiplier to x5; every 10 points one new element and a background change; passing the best flashes BEST.
**Feel:** death `freeze(4)`, `shake(5, 12)`, the world at quarter speed 30 frames, the result 45 frames after the hit; A restarts at once.
**Tells:** impossible random walls; speed that never rises; a score that only counts seconds; the ai.md example game.

## Simulation, sandbox, physics (space, flight, city, building)
**Moment:** a thing you built from parts flies or fails for a reason you can read. **Look:** one big view framed by bands of numbers with units and the original's labels; one gauge per changing value (needle, bar, ball); numbers are fine here (short.md "No text").
**Numbers:** real units and the original's constants as floats (`600000.0`: int32 products wrap); physics at 1/30 s per step, 1, 2 or 4 steps per frame for warp 1x, 2x, 4x; higher warp moves on rails (a closed-form orbit or formula) in at most 40 sub-steps per frame, up to 100,000x, and drops to 1x before anything that needs physics (atmosphere, landing).
**Feel:** each part shows its stats where it is picked (mass, cost, thrust) and the totals change at once (delta-v and thrust-to-weight per stage); a failure leaves its cause (a log line, debris, a gauge in the red).
**Structure:** the original's career order (contracts, tech tree, currency earned by play); the first flight cannot fail badly.
**Tells:** numbers without units; a menu with no view; results that change with time warp.
