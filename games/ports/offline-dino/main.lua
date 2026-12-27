-- name: Offline Dino
-- id: offline-dino
-- how: Hold Ⓐ: higher jump
--   ▼ in the air: fast fall
--   2 players: first ▲ ▼, second Ⓐ Ⓑ
-- controls: a/b/up=jump down=duck
-- screen: min 240x160
-- Port of components/neterror/resources/dino_game of Chromium (BSD, LICENSE).
-- One update is one frame of the original at 60 Hz (delta 1000/60 ms). Speeds are whole thousandths of a pixel a frame, so
-- the 0.001 a frame of offline.ts:62 is exact. All positions are pixels of the original's canvas, 150 high (constants.ts:21).
-- The art (A: rows of the pictures, G: runs of the ground) is in art.lua and art_small.lua, made by gen.py from the original sheet.
-- pack.sh makes two carts: lines that end with --BIG are only in the large one (from 240x160, full size), lines that start with
-- --SMALL only in the one for 128x64 (at most 4 KB, half size: S = 2, two pixels of the original in one).

-- type: picture (groups of 1..3 follow each other), width, height, y, multipleSpeed, minGap, minSpeed, boxes (offline_sprite_definitions.ts:142-190)
TYPES = {
  {10, 17, 35, {105}, 4000, 120, 0, {{0, 7, 5, 27}, {4, 0, 6, 34}, {10, 4, 7, 14}}},
  {13, 25, 50, {90}, 7000, 120, 0, {{0, 12, 7, 38}, {8, 0, 7, 49}, {13, 10, 10, 38}}},
  {8, 46, 40, {100, 75, 50}, 999000, 150, 8500, {{15, 15, 16, 5}, {18, 21, 24, 6}, {2, 14, 4, 3}, {6, 10, 4, 7}, {10, 8, 6, 9}}},
}
RUNBOX = {{22, 0, 17, 16}, {1, 18, 30, 9}, {10, 35, 14, 8}, {1, 24, 29, 5}, {5, 30, 21, 4}, {9, 34, 15, 4}}
DUCKBOX = {{1, 18, 55, 25}}
-- Animations: two pictures, then the number of frames each picture stays.
RUN, DUCK, JUMP = {3, 4, 5}, {6, 7, 8}, {1, 1, 1}
GROUND = 93
-- Per player: jump button mask, duck button mask and picture number offset.
MODES = {{{52, 8}}, {{4, 8}, {16, 32, 36}}}          -- one player: up, A, B and down; two: the d-pad and A, B  --BIG

function R() return rnd(1) end
function num(a, b) return flr(R() * (b - a + 1)) + a end

function pics(s)
  local r, p, i = split(s, "\n", false), {}, 1
  local hs = "47,47,47,47,47,47,47,40,40,35,35,35,50,50,50,14,40,40,40,40,9,9,13,13,13,13,13,13,13,13,13,13,13,13,11,32,47,47,47,47,47,47,47"  --BIG
--SMALL local hs = "24,24,24,24,24,24,24,20,20,18,18,18,26,26,26,7"
  for h in all(split(hs)) do
    add(p, sprite(pack(table.unpack(r, i, i + h - 1))))
    i += h
  end
  return p
end

function _init()
  S, W, H = 1, SCREEN_W, SCREEN_H  --BIG
  OY = (H - 150) * 5 // 6                            -- where the 150 rows of the original are on the screen  --BIG
  P = pics(A)  --BIG
--SMALL S, W, H, OY, P = 2, 256, 128, -10, pics(A)
  A = nil
  local g = split(G, ",")
  G = array(#g, "i16")
  for i = 1, #g do G[i - 1] = g[i] * U + (i % 3 == 1 and i > 3 and G[i - 4] or 0) end      -- In G, each x is relative to the x of the previous run.
  players = 1  --BIG
  menuitem(1, "1 or 2 players", front)  --BIG
  front()
end

function front()
  hist, clouds, lines = {}, {}, {0, 600, 0, 600}     -- The x positions of the two ground pieces and their positions in the picture.
  moonx, phase, light, stars = W - 50, 0, 0, {}
  blink, active, intro, state, last = 120, false, nil, "wait", btn()
  choose(players)  --BIG
--SMALL best, D = dget(0), {{x = 0, home = 0, m = {52, 8}, y = GROUND, v = 0, a = JUMP, f = 1, k = 0, pic = 1, prev = 0}}
  again()
end

function choose(n)  --BIG
  players, D = n, {}  --BIG
  best = dget(n - 1)                                 -- each mode has its own record  --BIG
  for m in all(MODES[n]) do  --BIG
    add(D, {x = #D * 50, home = #D * 50, m = m, y = GROUND, v = 0, a = JUMP, f = 1, k = 0, pic = 1, prev = 0})  --BIG
  end  --BIG
  if n == 2 then controls{up = "jump, first", down = "duck, first", A = "jump, second", B = "duck, second"} else controls() end  --BIG
end  --BIG

function again()
  since, far, part, meter, night, nightk, sweep, flashk = 0, 0, 0, 0, false, 0, 0, 0
  -- A screen narrower than 360 has a lower top speed, so that obstacles stay visible long enough.
  speed, top = mid(4000, 12 * W, 6000), W < 360 and 9000 or 13000  --BIG
--SMALL speed, top = 4000, 9000
  O = {}
  lines[1], lines[2] = 0, 600
  phase, light = 0, 0
end

function anim(t, dt, a)
  t.k += dt
  if a then t.a, t.f = a, 1 end
  if intro and dt > 0 and t.x - t.home < 50 then t.x += 1 end
  t.pic = t.a[t.f]
  if t.k >= t.a[3] then t.f, t.k = 3 - t.f, 0 end
  if t.drop and t.y == GROUND then t.drop = false duck(t, true) end
end

function duck(t, on)
  if on and t.a ~= DUCK then
    anim(t, 0, DUCK)
    t.duck = true
  elseif t.a == DUCK then
    anim(t, 0, RUN)
    t.duck = false
  end
end

function stand(t)
  t.y, t.v, t.jump, t.duck = GROUND, 0, false, false
  anim(t, 0, RUN)
  t.drop = false
end

function endjump(t)
  if t.high and t.v < -50000 then t.v = -50000 end
end

function fly(t)                                      -- v is in 1/10000 of a pixel.
  -- After a fast fall that ends exactly on the ground, a duck or run picture falls with a smaller time step.
  local q = t.a == DUCK and 2 / 15 or t.a == RUN and 0.2 or 1
  t.y += flr((t.v * q * (t.drop and 3 or 1) + 5000) / 10000)
  t.v += 6000 * q
  if t.y < GROUND - 30 or t.drop then t.high = true end
  if t.y < 30 or t.drop then endjump(t) end
  if t.y > GROUND then
    stand(t)
    t.landed = true
  end
end

function jump(t)
  snd("press")  --BIG
  anim(t, 0, JUMP)
  t.v, t.jump, t.high, t.drop = -100000 - speed, true, false, false
end

function keys(t)
  local b = btn()
  local up, down, was = b & t.m[1] ~= 0, b & t.m[2] ~= 0, t.prev
  if up and not t.jump and not t.duck then
    jump(t)
  elseif was & ~b & t.m[1] ~= 0 then
    endjump(t)
  end
  if down and t.jump and was & t.m[2] == 0 then
    t.drop, t.v = true, 10000
  elseif down and not t.jump and not t.duck then
    duck(t, true)
  elseif not down and was & t.m[2] ~= 0 then
    t.drop = false
    duck(t, false)
  end
  t.prev = b
end

function obstacle()
  local i, q
  repeat
    i = num(1, 3)
    q = TYPES[i]
  until not (hist[1] == i and hist[2] == i) and speed >= q[7]
  hist[2], hist[1] = hist[1], i
  local n = num(1, 3)
  if q[5] > speed then n = 1 end
  local o = {q = q, n = n, w = q[2] * n, x = W + q[2], y = q[4][#q[4] > 1 and num(1, 3) or 1], f = 0, k = 0, off = 0}
  if i == 3 then o.off = R() > 0.5 and 800 or -800 end
  local g = (o.w * speed + q[6] * 600 + 500) // 1000
  o.gap = num(g, (g * 3 + 1) // 2)
  o.box = q[8]
  if n > 1 then
    local a, b, c = table.unpack(q[8])
    o.box = {a, {b[1], b[2], o.w - a[3] - c[3], b[4]}, {o.w - c[3], c[2], c[3], c[4]}}
  end
  add(O, o)
end

function obstacles()
  local gone = 0
  for o in all(O) do
    o.x -= (speed + o.off) // 1000
    o.k += 1
    if o.k >= 10 then o.f, o.k = 1 - o.f, 0 end
    if o.x + o.w <= 0 then gone += 1 end
  end
  for i = 1, gone do deli(O, 1) end
  local l = O[#O]
  if not l then
    obstacle()
  elseif not l.next and l.x + l.w + l.gap < W then
    obstacle()
    l.next = true
  end
end

function hit(t, o)
  local tx, ty, ox, oy = t.x + 1, t.y + 1, o.x + 1, o.y + 1
  if not (tx < ox + o.w - 2 and tx + 42 > ox and ty < oy + o.q[3] - 2 and ty + 45 > oy) then return end
  for a in all(t.duck and DUCKBOX or RUNBOX) do
    for b in all(o.box) do
      local ax, ay, bx, by = tx + a[1], ty + a[2], ox + b[1], oy + b[2]
      if ax < bx + b[3] and ax + a[3] > bx and ay < by + b[4] and ay + a[4] > by then return true end
    end
  end
end

function scenery()
  local v = speed // 1000
  local a = lines[1] <= 0 and 1 or 2
  local b = 3 - a
  lines[a] -= v
  lines[b] = lines[a] + 600
  if lines[a] <= -600 then
    lines[a] += 1200
    lines[b] = lines[a] - 600
    lines[a + 2] = rnd(1) > 0.5 and 600 or 0
  end
  if night and light == 0 then phase = (phase + 1) % 7 end
  light = mid(0, light + (night and 0.035 or -0.035), 1)
  if light > 0 then
    moonx = moonx < -20 and W or moonx - 0.25
    for s in all(stars) do s[1] = s[1] < -20 and W or s[1] - 0.3 end
  else
    stars = {{rnd(W / 2), rnd(70)}, {W / 2 + rnd(W / 2), rnd(70)}}
  end
  for c in all(clouds) do
    c.x -= 1
    if c.x <= -46 then del(clouds, c) end
  end
  local c = clouds[#clouds]
  if not c or #clouds < 6 and W - c.x > c.gap and rnd(1) < 0.5 then cloud() end
end

function cloud()  --BIG
  local top = min(30, 40 - OY)  --BIG
  add(clouds, {x = W, y = flr(top + rnd(72 - top)), gap = 100 + rnd(301)})  --BIG
end  --BIG
--SMALL function cloud() add(clouds, {x = W, y = 30 + rnd(42), gap = 100 + rnd(301)}) end

function snd(n)  --BIG
  if n == "press" then  --BIG
    sfx{wave = "sq50", freq = 519, ms = 45, vol = 0.5, release = 5}  --BIG
  elseif n == "hit" then  --BIG
    sfx{wave = "sq50", freq = 64, ms = 45, vol = 0.8, release = 5}  --BIG
    tone_at(4, 64, 90, WAVE_SQ50, 200)  --BIG
  else  --BIG
    sfx{wave = "sq50", freq = 519, ms = 80, vol = 0.4, release = 5}  --BIG
    tone_at(5, 778, 230, WAVE_SQ50, 90)  --BIG
  end  --BIG
end  --BIG

function meters()
  if flashk > 0 then
    flashk -= 1
    return
  end
  meter = (far + (part > 0 and 1 or 0) + 20) // 40
  if meter > 0 and meter % 100 == 0 then
    flashk = 125                                     -- The score flashes 4 times: 250 ms off and 250 ms on.
    snd("score")  --BIG
  end
end

function nights()                                    -- Night starts every 700 points and lasts 12 s.
  if nightk > 720 then
    nightk, night = 0, false
  elseif nightk > 0 then
    nightk += 1
  elseif meter > 0 and meter % 700 == 0 then
    nightk, night = 1, true
  end
end

function tick()
  for t in all(D) do if t.jump and not t.dead then fly(t) end end
  since += 1
  local obs = since > 180
  if not active and D[1].landed then active, intro = true, 0 end
  if active and not intro then
    scenery()
    if obs then obstacles() end
  end
  local alive = 0
  for t in all(D) do
    if not t.dead and (O[1] and hit(t, O[1]) or D[2] and O[2] and hit(t, O[2])) then         -- one dinosaur: only the first obstacle, as in the original  --BIG
--SMALL if not t.dead and O[1] and hit(t, O[1]) then
      t.dead, t.pic = true, 5
      if t.duck then t.x += 1 end
      snd("hit")  --BIG
    end
    if t.dead then t.x -= #D > 1 and speed // 1000 or 0 else alive += 1 end
  end
  if alive == 0 then
    state, over, flashk = "over", 0, 0
    local d = far + (part > 0 and 1 or 0)
    meter = (d + 20) // 40
    if d > best then
      best = d
      dset(players - 1, best)  --BIG
--SMALL dset(0, best)
    end
    return
  end
  if active then
    part += speed
    far += part // 1000
    part = part % 1000
  end
  if speed < top then speed += 1 end
  meters()
  nights()
  for t in all(D) do if not t.dead then anim(t, 1) end end
  if intro then
    intro += 1
    if intro >= 24 then intro, since, x0 = nil, 0, D[1].x end
  end
end

function _update60()
  local b = btn()
  if state == "wait" then
    blink = blink > -20 and blink - 1 or 30 + flr(rnd(390))
    if b & ~last & 12 ~= 0 then choose(b & 4 ~= 0 and 1 or 2) end      -- up and down choose  --BIG
    if b & ~last & 0x130 ~= 0 then                   -- A, B, START  --BIG
--SMALL if b & ~last & 0x134 ~= 0 then
      state = "play"
      for t in all(D) do
        t.prev = b
        jump(t)
      end
    end
  end
  if state == "over" then
    over += 1
    -- The game restarts when a jump key goes up, at least 1200 ms after the crash. Enter restarts at once.
    local up = 0
    for t in all(D) do up |= t.m[1] end
    if over > 72 and last & ~b & up ~= 0 or b & ~last & 0x100 ~= 0 then
      again()
      for t in all(D) do
        t.dead, t.x = false, t.home + x0
        t.drop = t.drop and b & t.m[2] ~= 0
        stand(t)
        t.prev = b
      end
      state = "play"
      snd("press")  --BIG
    end
  end
  if state == "play" then
    for t in all(D) do if not t.dead then keys(t) end end
    tick()
  end
  sweep = mid(0, sweep + (night and 1 or -1), 90)
  last = b
end

function pic(n, x, y) spr(P[n], flr(x) // S, (flr(y) + OY) // S) end

function digits(s, x)  --BIG
  for i = 1, #s do  --BIG
    local c = ord(s, i) - 48  --BIG
    if c >= 0 then spr(P[23 + (c > 9 and (c == 24 and 10 or 11) or c)], x + (i - 1) * 11, 10) end  --BIG
  end  --BIG
end  --BIG

function hud()
  local f = string.format
  local s, hi = f("%05d", meter), f("HI %05d", (best + 20) // 40)
  if not active then s = "" end
  local show = flashk == 0 or (124 - flashk) % 31 >= 14
  if show then digits(s, W - 66) end                 -- distance_meter.ts:107, 147  --BIG
  if best > 0 then digits(hi, W - 166) end  --BIG
--SMALL if show then print(s, 98, 0, 7) end
--SMALL if best > 0 and state ~= "play" then print(hi, 46, 0, 7) end
end

function ground()
  for p = 1, 2 do
    local from = lines[p + 2]
    local dx = lines[p] - from
    local a, b = max(from, -dx), min(from + 600, W - dx)
    for i = 0, #G - 3, 3 do
      local x, e = G[i], G[i] + G[i + 2]
      if x >= b then break end
      if e > a then
        local y = (127 + OY + G[i + 1]) // S
        line((max(x, a) + dx) // S, y, (min(e, b) + dx - 1) // S, y, 7)
      end
    end
  end
end

function _draw()
  cls(0)
  if not active then clip(0, 0, (D[#D].home + 44) // S, SCREEN_H) end
  if intro then
    local q = 1 - intro / 24
    clip(0, 0, (44 + (W - 44) * (1 - q * q)) // S, SCREEN_H)
  end
  ground()
  if light > 0 then
    dither(light * 0.5)
    spr(P[({17, 18, 19, 20, 19, 18, 17})[phase + 1]], flr(moonx), 30 + OY, phase < 3)  -- PHASES, night_mode.ts:14  --BIG
--SMALL local x, y = moonx // 2 + 10, 20
--SMALL circfill(x, y, 10, 7)
--SMALL if phase ~= 3 then circfill(x + (phase - 3) * 4 + sgn(phase - 3) * -16, y, 10, 0) end
    dither(light)
    for i, s in ipairs(stars) do
      pic(20 + i, s[1], s[2])  --BIG
--SMALL pset(s[1] // 2, s[2] // 2, 7)
    end
    dither()
  end
  for c in all(clouds) do pic(16, c.x, c.y) end
  for o in all(O) do pic(o.q[1] + (o.off ~= 0 and o.f or o.n - 1), o.x, o.y) end
  for t in all(D) do
    pic((state == "wait" and blink < 0 and 2 or t.pic) + (t.m[3] or 0), t.x, t.y)  --BIG
--SMALL pic(state == "wait" and blink < 0 and 2 or t.pic, t.x, t.y)
  end
  clip()
  if state == "wait" then
    font(2)  --BIG
    print("No internet", 114, 86 + OY, 7)  --BIG
    font(0)  --BIG
    print("1 player\n2 players", 122, 105 + OY, 7)  --BIG
    print("►", 114, 95 + players * 10 + OY, 7)  --BIG
    print("Press Ⓐ to play", 114, 129 + OY, 7)  --BIG
    if players == 2 then print("▲ ▼", 21, 81 + OY, 7) print("Ⓐ Ⓑ", 71, 81 + OY, 7) end  --BIG
--SMALL print("No internet", 30, 45, 7)
--SMALL print("Press Ⓐ to play", 30, 55, 7)
  elseif state == "over" then
    local x = SCREEN_W // 2
    rectfill(x - 98, 39 + OY, x + 97, 55 + OY, 0)  --BIG
    spr(P[35], x - 95, 42 + OY)  --BIG
    if over > 72 then  --BIG
      rectfill(x - 19, 72 + OY, x + 21, 109 + OY, 0)  --BIG
      spr(P[36], x - 16, 75 + OY)  --BIG
    end  --BIG
--SMALL rectfill(x - 28, 17, x + 27, 27, 0)
--SMALL print("GAME OVER", x - 27, 18, 7)
--SMALL if over > 72 then print("Ⓐ", x - 3, 28, 7) end
  end
  hud()
  -- A 1-bit screen cannot fade, so the night moves in from the right.
  if sweep > 0 then
    local x = SCREEN_W * (90 - sweep) // 90
    drawmode("xor")
    if night then rectfill(x, 0, SCREEN_W, SCREEN_H, 7) else rectfill(0, 0, SCREEN_W - x, SCREEN_H, 7) end
    drawmode()
  end
end
