-- name: Star Hunter
-- id: star-hunter
-- Side-scrolling shooter. D-pad = fly, hold O (A) = fire, X (B) = bomb (2 per life).
-- The gun gets an extra barrel every 300 points. O restarts after game over.
-- how: Extra gun barrel per 300 points
--   Two bombs per life
-- controls: dpad=fly A=fire (hold) B=bomb

ship_img = sprite{"##..........", "####........", ".#####.#....", "###########.",
                  "###########.", ".#####.#....", "####........", "##.........."}
drone_img = sprite{"..######..", ".########.", "##o####o##", "##########", ".##.##.##.", "..#....#.."}
gun_img = sprite{"....########....", "..############..", ".##############.", "################",
                 "##oo########oo##", "################", ".##############.", "..####.##.####..", "....#..##..#...."}

stars = {}
for i = 1, 45 do add(stars, {x = rnd(SCREEN_W), y = rnd(SCREEN_H), s = 0.5 + rnd(2.5)}) end

function overlap(a, b)
  return rect_hit(a.x, a.y, a.w, a.h, b.x, b.y, b.w, b.h)
end

function _init()
  best = dget(0)
  ship = {x = 30, y = 110, w = 12, h = 8, cool = 0, inv = 60}
  shots, foes, ebul = {}, {}, {}
  score, lives, bombs, tick, over = 0, 3, 2, 0, false
end

function boom(x, y, n)
  emit("debris", x, y, n, {spread = 1, gravity = 0, life = 12})
end

function spawn()
  local level = 1 + tick \ 900
  if tick % max(14, 40 - level * 4) == 0 then
    local y = 20 + rnd(SCREEN_H - 50)
    add(foes, {kind = 1, x = SCREEN_W + 10, y = y, y0 = y, w = 10, h = 6, hp = 1, age = 0})
  end
  if tick % max(120, 300 - level * 20) == 150 then
    add(foes, {kind = 2, x = SCREEN_W + 10, y = 30 + rnd(SCREEN_H - 80), w = 16, h = 9, hp = 5, age = 0})
  end
end

function hit_ship()
  if ship.inv > 0 then return end
  lives -= 1
  boom(ship.x + 6, ship.y + 4, 20)
  sfx("explosion")
  shake(2, 10)
  ship.inv = 90
  if lives <= 0 then
    over = true
    if score > best then best = score dset(0, best) end
  end
end

function update_foes()
  for f in all(foes) do
    f.age += 1
    if f.kind == 1 then
      f.x -= 2
      f.y = f.y0 + sin(f.age / 40) * 30
    else
      f.x -= 0.7
      if f.age % 60 == 0 then
        local dx, dy = unit(ship.x - f.x, ship.y - f.y)
        add(ebul, {x = f.x, y = f.y + 4, w = 3, h = 3, dx = dx * 3, dy = dy * 3})
        sfx("blip")
      end
    end
    for s in all(shots) do
      if overlap(s, f) then
        del(shots, s)
        f.hp -= 1
        if f.hp <= 0 then
          boom(f.x + 6, f.y + 4, 10)
          score += f.kind * 10
          sfx("hit")
          break
        end
      end
    end
    if f.hp <= 0 or f.x < -20 then del(foes, f)
    elseif overlap(ship, f) then hit_ship() end
  end
  for b in all(ebul) do
    b.x += b.dx
    b.y += b.dy
    if b.x < -5 or b.y < -5 or b.y > SCREEN_H then del(ebul, b)
    elseif overlap(b, ship) then del(ebul, b) hit_ship() end
  end
end

function _update()
  tick += 1
  for s in all(stars) do
    s.x -= s.s
    if s.x < 0 then s.x, s.y = SCREEN_W, rnd(SCREEN_H) end
  end
  if over then
    if btnp(4) then _init() end
    return
  end
  ship.x = mid(0, ship.x + (btn(1) and 3 or 0) - (btn(0) and 3 or 0), SCREEN_W - ship.w)
  ship.y = mid(0, ship.y + (btn(3) and 3 or 0) - (btn(2) and 3 or 0), SCREEN_H - ship.h)
  ship.inv = max(0, ship.inv - 1)
  ship.cool -= 1
  if btn(4) and ship.cool <= 0 then
    ship.cool = 6
    local power = 1 + min(2, score \ 300)
    for k = 1, power do
      add(shots, {x = ship.x + 12, y = ship.y + 3, w = 6, h = 2, dy = (k - (power + 1) / 2) * 1.2})
    end
    sfx("shoot")
  end
  if btnp(5) and bombs > 0 then
    bombs -= 1
    shake(2, 12)
    sfx("explosion")
    for f in all(foes) do boom(f.x, f.y, 6) score += 5 end
    foes, ebul = {}, {}
  end
  spawn()
  for s in all(shots) do
    s.x += 8
    s.y += s.dy
    if s.x > SCREEN_W then del(shots, s) end
  end
  update_foes()
end

function _draw()
  cls(0)
  for s in all(stars) do pset(s.x, s.y, 7) end
  for f in all(foes) do spr(f.kind == 1 and drone_img or gun_img, f.x, f.y) end
  for s in all(shots) do rectfill(s.x, s.y, s.x + 5, s.y + 1, 7) end
  for b in all(ebul) do circfill(b.x, b.y, 2, 7) end
  if not over and (ship.inv == 0 or tick % 4 < 2) then spr(ship_img, ship.x, ship.y) end
  print("score " .. score .. "   best " .. best, 4, 4, 7)
  print("lives " .. lives .. "  bombs " .. bombs, 4, SCREEN_H - 14, 7)
  if over then gameover{score = score, best = best} end
end
