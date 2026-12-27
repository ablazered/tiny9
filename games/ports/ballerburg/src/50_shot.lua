stones, lines, ball = {}, {}, nil

function wait(k) for i = 1, k do yield() end end
function boom_sound(r)
  sfx{wave = "noise", freq = min(11000, 90000 / (r + 8)), slide = -30, ms = 700, vol = 0.8, attack = 0, decay = 600, sustain = 0}
  sfx{wave = "sq50", freq = 65, slide = -20, ms = 260, vol = 0.5, decay = 240, sustain = 0}
end

function explode(x, y, w, h, d)
  shake(mid(2, d / 30, 6), 14)
  if d >= 100 then emit("explosion", x, y) end
  local acc = 0
  while d > 0 do
    acc += 5 / 3
    while acc >= 1 and d > 0 do
      add(lines, {x - w + rnd(2 * w), y - h + rnd(2 * h), x - w + rnd(2 * w), y - h + rnd(2 * h)})
      if #lines > 8 then deli(lines, 1) end
      if d % 32 == 0 then boom_sound(0) end
      acc -= 1 d -= 1
    end
    if d % 6 < 2 then throw_stones(x, y, 2, 0, -1) end
    yield()
  end
  lines = {}
end

function throw_stones(x, y, k, vx, vy)
  for i = 1, k do
    if #stones < 70 then add(stones, {x = x + rnd(6) - 3, y = y + rnd(6) - 3, vx = vx + rnd(2.4) - 1.2, vy = vy - rnd(1.6), s = rndi(3), t = 90}) end
  end
end
function move_stones()
  for s in all(stones) do
    s.vy += 0.07 s.x += s.vx s.y += s.vy s.t -= 1
    if s.t < 0 or s.y > H or (s.vy > 0 and s.t < 80 and solid(s.x, s.y)) then del(stones, s) end
  end
end

function crater(x, y, vx, vy)
  sheet(WORLD)
  local ink = scount(max(0, flr(x) - 3), max(0, flr(y) - 3), 7, 7)
  if x > 4 and x < W - 4 then target(WORLD) circfill(x, y, 3, 0) target() end
  throw_stones(x, y, ink \ 6, -vx * 0.25, -abs(vy) * 0.2 - 0.6)
end

function in_rect(n, x, y, w, h, m, px, py)
  local x0, y0 = rect_at(n, x, y, w, h)
  return px > x0 - m and px < x0 + w + m and py < y0 + h - 1 + m and py > y0 - 1 - m
end

function strike(x, y, bx)
  local stop = false
  for n = 0, 1 do
    local c = CASTLES[castle[n]]
    if rndi(2) == 1 and (n == 1 and bx > W - 1 - c.w or n == 0 and bx < c.w) and people[n] > 0 then people[n] -= 1 end
    for g in all(guns[n]) do
      if g.alive and g.x < x + 1.3 and g.x + 14 > x and g.y - 12 < y and g.y > y then
        g.alive = false
        blame(n, 6)
        explode(g.x + 6, g.y - 4, 8, 6, 50)
      end
    end
    for i = 0, 4 do
      local m = mines[n][i]
      if m and x > m.x - 1 and x < m.x + 20 and y < m.y + 1 and y > m.y - 29 then
        if x > m.x + 1 and x < m.x + 18 and y < m.y - 1 and y > m.y - 27 then
          mines[n][i] = nil
          explode(m.x + 9, m.y - 15, 10, 15, 120)
          target(WORLD) rectfill(m.x, m.y - 29, m.x + 18, m.y, 0) target()
          blame(n, 6)
        end
        stop = true
      end
    end
    local fl = flag[n]
    if fl and x > fl.x - 7 and x < fl.x + 7 and y > fl.y - 12 and y < fl.y then flag[n] = nil throw_stones(fl.x, fl.y - 5, 5, 0, -1) end
    if not dead[n] and in_rect(n, c.king[1], c.king[2], 19, 19, 0, x, y) then
      dead[n] = true over = {loser = n, why = "king"}
      local kx, ky = rect_at(n, c.king[1], c.king[2], 19, 19)
      flash(6, true)
      explode(kx + 9, ky + 9, 11, 13, 40)
      target(WORLD) circfill(kx + 9, ky + 9, 11, 0) target()
      explode(kx + 9, ky + 9, 11, 13, 200)
      return true
    end
    for k = 1, 3 do
      local s, r = STORES[k], c[STORES[k].key]
      local w, h = r[3] * s.cw + 1, r[4] * s.ch + 1
      if in_rect(n, r[1], r[2], w, h, 2, x, y) then
        if k == 1 then gold[n] -= min(200, gold[n]) elseif k == 2 then powder[n] = 0 else balls[n] -= min(2, balls[n]) end
        local x0, y0 = rect_at(n, r[1], r[2], w, h)
        blame(n, k == 2 and 4 or 6)
        explode(x0 + w \ 2, y0 + h \ 2, w \ 2 + 1, h \ 2 + 1, k == 2 and 160 or 60)
        draw_store(n, k)
        stop = true
        break
      end
    end
  end
  return stop
end
function blame(n, line)
  if n ~= me then say(me, KING[2]) else say(n, KING[line]) end
  hit_line = {n, line}
end

function shoot(i, vx, vy)
  local g = guns[me][i]
  local n = me
  powder[n] = max(0, powder[n] - g.pow) balls[n] -= 1
  draw_store(n, 2) draw_store(n, 3)
  local x, y = muzzle(g, n)
  last_shot[n] = {ang = g.ang, pow = g.pow}
  hit_line = nil
  boom_sound(0) shake(2, 5)
  emit("smoke", x, y, 5)
  local path, steps, hit = {}, 0, false
  trail[n] = path
  ball = {x = x, y = y}
  local lx, ly = x, y
  while true do
    for k = 1, 2 do
      lx, ly = x, y
      x += vx * U y -= vy * U
      vy -= GRAV vx += (idiv(wind, 2) - vx) / 5000
      steps += 1
      if steps % 5 == 0 then add(path, x) add(path, y) end
      if x <= 2 or x >= W - 2 or y >= H - 3 then ball = nil break end
      if steps > 2 then
        local skip = steps < 14 and g
        -- Test two points, because a single point can fly along a joint between bricks.
        if solid(x, y, skip) or solid(x, y + 1, skip) then hit = true break end
      end
    end
    if hit or not ball then break end
    ball.x, ball.y = x, y
    if steps % 4 == 0 then
      tone(2 * 125000 / max(30, 1000 + 2 * y / U), 50, WAVE_SQ50, 70)
    end
    yield()
  end
  ball = nil
  if hit then
    boom_sound(24) shake(3, 8)
    local bx = x
    x, y = lx, ly
    for c = 1, 4 do
      crater(x, y, vx, vy)
      if strike(x, y, bx) then break end
      x += vx * U y -= vy * U
      wait(3)
    end
  end
  wait(20)
  if hit_line and not over and hit_line[1] ~= n then say(hit_line[1], KING[hit_line[2]]) wait(50) end
end

function collapse(n)
  local w = edge(n)
  local x0, top = n == 0 and 0 or W - w - 1, by[n] - 80
  sheet(TMP, 112, 88) sheetop("copy", x0, top, w + 1, 80, 0, 0, WORLD)
  guns[n] = {} flag[n] = nil
  local col = {}
  sheet(TMP)
  for i = 0, w \ 4 do
    local top = 0
    while top < 76 and scount(i * 4, top, 4, 2) == 0 do top += 2 end
    col[i] = {d = 0, v = 0, wait = rndi(30), stop = max(0, 80 - top - 4 - rndi(11))}
  end
  for f = 1, 130 do
    local moved = false
    for i = 0, w \ 4 do
      local c = col[i]
      if f > c.wait and c.d < c.stop then
        c.v += 0.05 c.d = min(c.stop, c.d + c.v) moved = true
        local d = flr(c.d)
        target(WORLD) rectfill(x0 + i * 4, top, x0 + i * 4 + 3, by[n] - 1, 0)
        sheet(TMP) sspr(i * 4, 0, 4, 80 - d, x0 + i * 4, top + d) target()
        if rndi(40) == 0 then throw_stones(x0 + i * 4, top + d + 30, 2, 0, -1) end
      end
    end
    if f % 3 == 0 then emit("dust", x0 + rndi(w), by[n] - rndi(6), 2) end
    if f % 24 == 1 then boom_sound(20 + rndi(10)) shake(3, 14) end
    yield()
    if not moved then break end
  end
end
