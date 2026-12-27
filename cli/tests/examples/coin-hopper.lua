-- name: Coin Hopper
-- id: coin-hopper
-- Side-scrolling platformer. Left/Right = run, O (A) or Up = jump (hold for a higher jump).
-- Collect every coin. Stomp the crawlers from above; touching them from the side costs a life.
-- how: Stomp crawlers from above
--   Side touch: lose a life
--   Hold jump: higher jump
-- controls: left/right=run A=jump up=jump

TS = 10
MW, MH = 90, 24

-- {tile x, tile y, width in tiles}
plats = {
  {0, 22, 24}, {28, 22, 20}, {52, 22, 38},
  {8, 18, 6}, {17, 14, 5}, {25, 18, 5}, {32, 14, 6}, {41, 17, 5},
  {48, 13, 5}, {56, 17, 6}, {65, 14, 6}, {73, 17, 5}, {80, 13, 7}, {60, 10, 5},
}

img_idle = sprite{"..####..", ".######.", ".#.##.#.", ".######.",
                  "..####..", "#.####.#", ".#....#.", "##....##"}
img_run = sprite{"..####..", ".######.", ".#.##.#.", ".######.",
                 "..####..", ".######.", "..#..#..", ".##..##."}
img_coin1 = sprite{"..##..", ".#..#.", "#.##.#", "#.##.#", ".#..#.", "..##.."}
img_coin2 = sprite{"..##..", "..##..", "..##..", "..##..", "..##..", "..##.."}
img_bug = sprite{"..####..", ".######.", "##o##o##", "########", ".#.##.#.", "#......#"}

solid = array(MW * MH, "u8")
for pl in all(plats) do
  for j = pl[2], (pl[2] == 22 and MH - 1 or pl[2]) do
    solid:fill(1, j * MW + pl[1], pl[3])
  end
end

function blocked(x, y, w, h)
  return x < 0 or x + w - 1 >= MW * TS or gridbox(solid, MW, x, y, w, h, TS) > 0
end

function respawn()
  p = {x = 20, y = 200, w = 8, h = 8, vx = 0, vy = 0, face = 1, ground = false}
end

function _init()
  best = dget(0)
  lives, score, tick, state = 3, 0, 0, "play"
  coins, bugs = {}, {}
  for pl in all(plats) do
    for k = 0, pl[3] - 1, 2 do add(coins, {x = (pl[1] + k) * TS + 2, y = (pl[2] - 2) * TS + 2}) end
    if pl[3] >= 6 and pl[1] > 20 then
      add(bugs, {x = (pl[1] + 1) * TS, y = pl[2] * TS - 6, dir = 1, lo = pl[1] * TS, hi = (pl[1] + pl[3]) * TS - 8})
    end
  end
  total = #coins
  respawn()
end

function finish(new_state)
  state = new_state
  if score > best then best = score dset(0, best) end
end

function hurt()
  lives -= 1
  sfx("hurt")
  if lives <= 0 then finish("lose") else respawn() end
end

function _update()
  tick += 1
  if state != "play" then
    if btnp(4) then _init() end
    return
  end
  local dir = 0
  if btn(0) then dir -= 1 end
  if btn(1) then dir += 1 end
  p.vx = dir * 2.4
  if dir != 0 then p.face = dir end
  if p.ground and (btnp(4) or btnp(2)) then p.vy = -7 sfx("jump") end
  if p.vy < -2 and not (btn(4) or btn(2)) then p.vy = -2 end
  p.vy = min(p.vy + 0.45, 8)
  -- Each axis moves separately. gridmove is not used because it moves whole pixels and these speeds are fractions.
  if not blocked(p.x + p.vx, p.y, p.w, p.h) then p.x += p.vx end
  p.ground = false
  if blocked(p.x, p.y + p.vy, p.w, p.h) then
    p.ground = p.vy > 0
    p.vy = 0
  else
    p.y += p.vy
  end
  if p.y > SCREEN_H + 20 then hurt() end
  for c in all(coins) do
    if abs(c.x - p.x) < 8 and abs(c.y - p.y) < 8 then
      del(coins, c)
      score += 10
      sfx("coin")
    end
  end
  for b in all(bugs) do
    b.x += b.dir * 0.8
    if b.x < b.lo or b.x > b.hi then b.dir = -b.dir end
    if abs(b.x - p.x) < 8 and abs(b.y - p.y) < 7 then
      if p.vy > 0 and p.y < b.y - 2 then
        del(bugs, b)
        p.vy = -4.5
        score += 25
        sfx("hit")
      else
        hurt()
      end
    end
  end
  if #coins == 0 then finish("win") sfx("powerup") end
end

function _draw()
  cls(0)
  camera(mid(0, p.x - SCREEN_W / 2, MW * TS - SCREEN_W), 0)
  for i = 0, 11 do circfill(i * 90 + 20, 235, 40 + (i % 3) * 14, 1) end
  for pl in all(plats) do
    local bottom = pl[2] == 22 and SCREEN_H or (pl[2] + 1) * TS - 1
    rectfill(pl[1] * TS, pl[2] * TS, (pl[1] + pl[3]) * TS - 1, bottom, 5)
    line(pl[1] * TS, pl[2] * TS, (pl[1] + pl[3]) * TS - 1, pl[2] * TS, 7)
  end
  for c in all(coins) do spr((tick \ 8) % 2 == 0 and img_coin1 or img_coin2, c.x, c.y) end
  for b in all(bugs) do spr(img_bug, b.x, b.y, b.dir < 0) end
  spr((p.vx != 0 and (tick \ 4) % 2 == 0) and img_run or img_idle, p.x, p.y, p.face < 0)
  camera()
  print("score " .. score .. "\ncoins " .. (total - #coins) .. "/" .. total .. "\nlives " .. lives, 4, 4, 7)
  print("best " .. best, SCREEN_W - 70, 4, 7)
  if state != "play" then
    gameover{name = state == "win" and "ALL COINS!" or "GAME OVER", score = score, best = best}
  end
end
