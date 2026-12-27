-- name: Captcha the Flak
-- id: captcha-the-flak
-- how: Tick every square that fits
--   Marks on the time bar: changes
--   Edge of a burst: bonus points
--   Out of time: your ticks are sent
--   Repeat the bursts in their order
--   Crooked word: press its letters
--   Three mistakes end the game
-- controls: dpad=move a=tick b=verify
-- screen: min 128x64
-- shelf: Featured

-- The picture is drawn on a grid of half the display on large screens (screen() doubles it), so letters and pictures
-- have the same pixel. Lines between "--[big" and "--big]" are left out of the 128x64 cart (pack.sh).
-- kinds of a picture: 1 night sky, 2 moon, 3 flag, 4 gun, 5 searchlight, 6 flower, 7 plane, 8 burst
-- rules: 1 flak, 2 planes, 3 all without flak, 4 one big picture, 5 until none are left, 6 maybe none: skip,
-- 7 repeat the order of the bursts, 8 a crooked word, letter by letter

-- polygons on a 28x28 square, "|" between polygons
SHAPES = {
  [3] = "7,3,9,3,9,25,7,25|10,4,16,6,23,4,23,14,16,16,10,14|4,24,15,24,15,28,4,28",
  [4] = "3,23,25,23,25,28,3,28|8,23,12,15,18,15,20,23|3,4,6,2,16,16,12,19",
  [5] = "3,28,8,28,28,8,28,0,17,0",
  [6] = "13,15,15,15,15,28,13,28|14,25,19,19,23,19,21,23",
  [7] = "3,15,22,12,26,14,22,16,4,18|12,14,17,14,11,26,8,26|13,13,17,13,15,4,12,4|3,15,6,15,4,8,2,8",
}
WORDS = {"Select all\nthe flak", "Select all\nthe planes", "All except\nthe flak", [6] = "Flak, or\njust skip"}
--[big
if width() >= 256 then WORDS = {WORDS[1], WORDS[2], "Select all\nWITHOUT flak", "Squares with\nany flak", "Click until\nno flak left", "Pick the flak\nor just skip", "Repeat the\nbarrage"} end
LEXICON = split("FLAK,TANK,BOMB,MINE,JEEP,RADAR,SIREN,MEDIC,ALARM,BUNKER,TRENCH,CONVOY,ROCKET", ",")
--big]

function layout()
  SW, SH = width(), height()
  tiny = SW < 256
  --[big
  if not tiny then
    SW, SH = SW // 2, SH // 2
    screen(SW, SH)
  end
  --big]
  flat = SH < 100
  HH = flat and 0 or 28
  GS = flat and SH - 1 or min(SH - 34, SW - 106)
  GX, GY = flat and 0 or 3, flat and 0 or (SH - GS - HH) // 2 + HH
  PX = GX + GS + (tiny and 2 or 6)
  PW = SW - PX - (tiny and 0 or 3)
  BX, BW = tiny and PX or PX + 2, tiny and PW or 43
  BY = tiny and SH - 12 or SH - (flat and 17 or 25)
  grid(3)
end

shapes = {}
function grid(n)
  N, C = n, GS // n
  Q = shapes[n]
  if Q then return end
  Q = {}
  shapes[n] = Q
  for k, t in pairs(SHAPES) do
    Q[k] = {}
    for p in all(split(t, "|")) do
      local r = split(p, ",")
      for i = 1, #r do r[i] = r[i] * C // 28 end
      add(Q[k], r)
    end
  end
end

function snd(n) if not tiny then sfx(n) end end

stars = {}
function star(r, a)
  local s = stars[r * 4 + a]
  if not s then
    s = {}
    for k = 0, 21 do
      local q = r * (k % 2 == 0 and 0.88 + (k * 7 + a * 5) % 5 * 0.07 or 0.42 + (k + a) % 3 * 0.05)
      add(s, cos(k / 22 + a / 9) * q)
      add(s, sin(k / 22 + a / 9) * q)
    end
    stars[r * 4 + a] = s
  end
  return s
end
function burst(x, y, r, a, bare)
  local s, p = star(r, a), {}
  for i = 1, #s, 2 do p[i], p[i + 1] = x + s[i], y + s[i + 1] end
  polyfill(p, 0)
  if r > 4 then
    circfill(x, y, r * 0.3, 7)
    circfill(x, y, r * 0.1, 0)
    for k = 1, bare and 0 or 7 do
      local d = r * (1.1 + (k * 3 + a) % 4 * 0.09)
      pset(x + cos(k / 7 + a / 5) * d, y + sin(k / 7 + a / 5) * d, 0)
    end
  end
end

-- z is how far a burst is open, from 0 to 1
function pic(k, x, y, i, z)
  local m = C // 2
  for q = 1, 5 do pset(x + (q * 37 + i * 53) % C, y + (q * 61 + i * 29) % C, 0) end
  if k == 8 then
    burst(x + m, y + m, max(2, flr(C * 0.37 * z)), (clk // 9 + i) % 2)
  elseif k == 2 then
    circfill(x + m, y + m, C * 0.28, 0)
    circfill(x + m + C * 0.16, y + m - C * 0.1, C * 0.24, 7)
  elseif k > 2 then
    camera(-x, -y)
    if k == 5 then fillp(0x5a5a) end
    for p in all(Q[k]) do polyfill(p, 0) end
    fillp()
    if k == 6 then
      local r = C * 0.13
      for q = 0, 5 do circfill(m + cos(q / 6) * r * 1.5, C * 0.36 + sin(q / 6) * r * 1.5, r, 0) end
      circfill(m, C * 0.36, r, 7)
    end
    camera()
  end
end

--[big
function in_order() return rule > 6 end
function next_in_order(c) return SEQ[step + 1] == (c.ch or c.i) end
function sequence()
  SEQ, step, heard = {}, 0, 0
  for c in all(cells) do c.k, c.on, c.n, c.ch, c.g = 1, nil, nil, nil, 0 end
  if rule == 7 then
    while #SEQ < min(6, 3 + wave // 9) do
      local i = rndi(9) + 1
      if count(SEQ, i) == 0 then add(SEQ, i) end
    end
  else
    word = rnd(LEXICON)
    local abc, old = "", word
    for i = 1, #word do add(SEQ, sub(word, i, i)) end
    local more = {O = "Q", M = "N", N = "M", E = "F", F = "E", I = "L", B = "R", R = "B", C = "G", K = "X", A = "H", V = "Y", D = "O"}
    for l in all(SEQ) do abc ..= l end
    for l in all(SEQ) do
      local m = more[l]
      if m and #abc < 9 and not string.find(abc, m, 1, true) then abc ..= m end
    end
    while #abc < 9 do
      local n = rndi(26) + 1
      local m = sub("ABCDEFGHIJKLMNOPQRSTUVWXYZ", n, n)
      if not string.find(abc, m, 1, true) then abc ..= m end
    end
    local free = {}
    for c in all(cells) do add(free, c) end
    for i = 1, 9 do deli(free, rndi(#free) + 1).ch = sub(abc, i, i) end
  end
end
function boom(i)
  snd({wave = "noise", freq = 420, slide = -300, ms = 200, vol = 0.5})
  snd({wave = "tri", freq = 220 * 2 ^ (({0, 2, 4, 7, 9, 12, 14, 16, 19})[i] / 12), ms = 260, vol = 0.8})
end
function barrage()
  local d = max(11, 20 - wave // 3)
  heard += 1
  for c in all(cells) do if not c.n then c.k = 1 end end
  local q = (heard - 1) // d + 1
  if q > #SEQ then return true end
  if (heard - 1) % d == 0 then boom(SEQ[q]) end
  if (heard - 1) % d < d - 4 then cells[SEQ[q]].k = 8 end
end
function press(c)
  if c.n then return end
  step += 1
  c.on = true
  if SEQ[step] ~= (c.ch or c.i) then
    c.bad, bad = true, 2
    if rule == 7 then for i, q in ipairs(SEQ) do cells[q].n = i cells[q].k = 8 end end
    finish()
    return
  end
  c.n = step
  if rule == 7 then c.k = 8 boom(c.i) else snd({wave = "sq25", freq = 500 + step * 120, ms = 40, vol = 0.4}) end
  if step == #SEQ then bad = nil state, wait = "check", 12 end
end
--big]

--[big
-- A square with less than 30% burst is never an error. A tick on such a square is a bonus.
function edge(c) return c.a > 0 and c.a < 0.3 end
--big]

-- nil means that both answers are right: the square is changing, or it holds the edge of a big burst
function wanted(c)
  if c.g > 0 or c.load then return nil end
  --[big
  if rule == 4 then
    if edge(c) then return nil end
    return c.a > 0
  end
  --big]
  if rule == 3 then return c.k ~= 8 end
  return c.k == (rule == 2 and 7 or 8)
end

function decoy()
  if rule == 6 then return rnd({1, 2, 6, 6, 6, 3}) end
  return rnd({1, 1, 2, 3, 4, 5, 6})
end
function many(k)
  local n = 0
  for c in all(cells) do if c.k == k then n += 1 end end
  return n
end

function board()
  grid(rule == 4 and 4 or 3)
  cells = {}
  for i = 1, N * N do add(cells, {k = decoy(), g = 0, a = 0, age = 99, i = i}) end
  local function put(k, n)
    while n > 0 do
      local c = rnd(cells)
      if c.k < 7 and c.k ~= 3 then c.k = k n -= 1 end
    end
  end
  for i = 1, 9 do if cells[i].k == 3 then cells[i].k = 1 end end
  rnd(cells).k = 3
  left = 0
  if rule == 2 then
    put(7, wave < 9 and 2 or 3)
    put(8, 2)
  elseif rule == 6 then
    if rnd(1) < 0.4 then put(8, 1) end
  elseif rule < 4 then
    put(8, 3 + rndi(rule == 3 and 3 or 2))
    if wave > 2 then put(7, 1) end
  end
  --[big
  if rule == 5 then
    put(8, 3)
    left = 2 + min(3, wave // 6)
  elseif rule == 4 then
    big = {}
    for i = 1, 2 + rndi(2) do
      local r = flr(GS * (0.15 + rnd(0.07)))
      local function at() return mid(r, (rndi(N) + 0.22 + rnd(0.56)) * C, GS - r) end
      local b = {x = at(), y = at(), r = r}
      local free = true
      for o in all(big) do if dist(o.x, o.y, b.x, b.y) < o.r + r then free = false end end
      if free then
        add(big, b)
      end
    end
  elseif in_order() then
    sequence()
  end
  --big]
end

--[big
-- The area is counted in drawn pixels because the screen is free in _update. draw_grid leaves a square under 2% black (empty).
function area(j)
  rectfill(0, 0, GS, GS, 7)
  for b in all(big) do burst(b.x, b.y, b.r, 0, true) end
  for i = 1, N do
    local n = 0
    for y = j * C + 1, j * C + C - 1 do
      for x = (i - 1) * C + 1, i * C - 1 do if pget(x, y) == 0 then n += 1 end end
    end
    n /= (C - 1) * (C - 1)
    local c = cells[j * N + i]
    c.a = n < 0.02 and 0 or n
    local d = 999
    for b in all(big) do
      local e = dist(b.x, b.y, (i - 0.5) * C, (j + 0.5) * C)
      if e < d then d, c.up = e, b.y > (j + 0.5) * C end
    end
  end
end
--big]

ORDER = {1, 1, 2, 1, 4, 3}
--[big
if width() >= 256 then ORDER = {1, 1, 2, 7, 4, 1, 8, 3, 5, 6} end
--big]
function next_wave()
  wave += 1
  local old = rule
  rule = ORDER[wave] or rnd({1, 1, 2, 3, 4, 5, 6})
  if tiny and rule // 2 == 2 then rule -= 3 end
  --[big
  while not ORDER[wave] and not tiny and rule == old do rule = rnd({1, 1, 2, 3, 4, 5, 6, 7, 8}) end
  --big]
  board()
  cx, cy = 1, 1
  local f = wave < 21 and 1.08 - wave * 0.04 or 0.28 * 0.985 ^ (wave - 20)
  full = flr(({330, 330, 330, 330, 480, 190, 260, 420})[rule] * f)
  --[big
  if in_order() then full = max(full, 30 + 34 * #SEQ) end
  --big]
  tm = full
  -- times of the picture changes, as time left
  marks = {}
  --[big
  again = nil
  --big]
  if wave > 1 and rule < 4 then
    local gap = flr(max(30, 84 - wave * 3) * (rule == 2 and 1.3 or 1))
    for t = full - gap, 61, -gap do add(marks, t) end
  end
  --[big
  fog = wave > 7 and rule < 4 and wave % 3 == 2 and 75 or 0
  --big]
  state, wait = "intro", old ~= rule and rule < 8 and 42 or 14
end

function new_game()
  wave, score, lives, streak, rule = 0, 0, 3, 0, 0
  err = {0, 0, 0, 0}
  --[big
  nits, seen = 0, 0
  say = "Unusual traffic from your bunker"
  song(not tiny)
  --big]
  next_wave()
end

--[big
function song(on)
  if on ~= playing then
    playing = on
    if on then music(data("flak.xm"), true) else music() end
  end
end
--big]

function _init()
  layout()
  if tiny then collectgarbage("incremental", 130) end
  tt, clk, best, state = 0, 0, dget(0), "title"
  wave, rule, px, py, marks = 1, 1, GX + GS / 2, SH, {}
  --[big
  sheet(1, data("logo"), 256, 48)
  say, fog = "", 0
  --big]
  board()
end

-- c.o is the picture before the change. c.g counts the frames in which both answers are right.
GR = 18
function change(c, k)
  c.o, c.k, c.g, c.age = c.k, k, GR, 0
end

function event()
  local free, n = {}, many(8)
  for old = 1, 0, -1 do
    for c in all(cells) do
      if c.i ~= cy * N + cx + 1 and c.k ~= 3 and c.age > old * 60 then
        if rule == 2 then
          for p in all(cells) do
            if p.k == 7 and c.k ~= 7 and p.i ~= cy * N + cx + 1 and p.age > old * 60
              and abs((p.i - 1) % 3 - (c.i - 1) % 3) < 2 and abs((p.i - 1) // 3 - (c.i - 1) // 3) < 2 then add(free, {c, p}) end
          end
        elseif c.k == 8 and n > 2 or c.k < 7 and n < 5 then
          add(free, {c})
        end
      end
    end
    if #free > 0 then break end
  end
  local e = rnd(free)
  if not e then return end
  local c, p = e[1], e[2]
  c.from = nil
  if p then
    change(p, 1)
    change(c, 7)
    c.from = p.i
  elseif c.k == 8 then
    change(c, decoy())
  else
    change(c, 8)
    snd({wave = "noise", freq = 300, slide = -200, ms = 160, vol = 0.35})
  end
end


-- bad: 1 missed, 2 wrong picture, 3 flag, 4 out of time
function verify()
  bad = nil
  for c in all(cells) do
    local w = wanted(c)
    c.bad = w ~= nil and w ~= (c.on == true)
    if c.bad then bad = c.on and (c.k == 3 and rule ~= 4 and 3 or 2) or bad or 1 end
  end
  state, wait = "check", 12
end
function finish()
  state, rt = "result", 0
  ok = not bad
  if ok then
    streak = min(5, streak + 1)
    gain = (100 + 100 * max(0, tm) // full) * streak
    score += gain
    wait = 20
    --[big
    say = rnd({"Human. Probably.", "Looks human", "Suspiciously fast", "No robot is this nervous"})
    if rule == 4 then edges() end
    --big]
    snd("coin")
  else
    if tm <= 0 then bad = 4 end
    err[bad] += 1
    streak = 0
    lives -= 1
    wait = rule == 4 and 88 or 54
    --[big
    say = "Please try again"
    --big]
    snd("hurt")
  end
end

--[big
function edges()
  local found, all_, sum = 0, 0, 0
  for c in all(cells) do
    if edge(c) then
      all_ += 1
      if c.on then
        found += 1
        c.nth, c.pts = found, flr(100 - c.a * 320)
      end
    end
  end
  local full_ = found > 0 and found == all_
  for c in all(cells) do
    if c.nth then
      sum += c.pts
    end
  end
  if full_ then sum *= 2 end
  score += sum
  nits += found
  seen += all_
  wait = 44 + found * 8
  if full_ then say = "Every last edge! x2" elseif found > 0 then say = "Edges: +" .. sum end
end
--big]

function over()
  human = flr(99 - 96 * 0.9 ^ (wave - lives - 2))
  --[big
  local m = 1
  for i = 2, 4 do if err[i] > err[m] then m = i end end
  rest = ({"mole", "bomber", "flagpole", "snail"})[m]
  if nits > 5 and nits > seen * 0.7 then rest = "pedant" end
  --big]
  record = score > best
  if record then
    best = score
    dset(0, best)
  end
  state, wait = "over", 20
  --[big
  if not tiny then
    song(false)
    jingle(record and "win" or "lose")
  end
  --big]
end

function _update()
  tt += 1
  if state == "title" then
    if tt % 40 == 0 then
      local c = rnd(cells)
      change(c, c.k == 8 and decoy() or 8)
    end
    if not boxed and (btnp(4) or btnp(5)) then
      boxed = tt
      snd("select")
    end
    if boxed and tt > boxed + 12 then
      boxed = nil
      new_game()
    end
  elseif state == "over" then
    wait -= 1
    if wait < 0 and btnp(4) then new_game() end
    return
  end
  if state ~= "check" and state ~= "result" then
    clk = tt
    for c in all(cells) do
      c.age += 1
      c.g = max(0, c.g - 1)
    end
  end
  if state == "intro" then
    --[big
    if rule == 4 and wait > 9 and wait < 14 then area(wait - 10) end
    --big]
    wait -= 1
    if wait < 0 then
      state = "play"
      --[big
      if rule == 7 then state = "listen" end
      music_vol(-1, rule == 7 and 90 or 256)
      --big]
    end
  --[big
  elseif state == "listen" then
    if barrage() then state = "play" end
  --big]
  elseif state == "check" then
    wait -= 1
    if wait < 0 then finish() end
  elseif state == "result" then
    wait -= 1
    rt += 1
    --[big
    for c in all(cells) do if c.nth and rt == 12 + c.nth * 8 then snd({wave = "tri", freq = 1000 + c.nth * 160, ms = 140, vol = 0.7}) end end
    --big]
    if wait < 0 or wait < 30 and btnp(4) then
      if lives > 0 then next_wave() else over() end
    end
  elseif state == "play" then
    turn()
  end
end

function turn()
  tm -= 1
  --[big
  fog = max(0, fog - 1)
  --big]
  if tm < 90 and tm % 15 == 0 then snd({wave = "sq25", freq = 880, ms = 25, vol = 0.3}) end
  if btnp(0, 7, 3) then cx = max(0, cx - 1) end
  if btnp(1, 7, 3) then cx = min(N, cx + 1) end
  if btnp(2, 7, 3) then cy = max(0, cy - 1) end
  if btnp(3, 7, 3) then cy = min(N - 1, cy + 1) end
  local c = cx < N and cells[cy * N + cx + 1]
  local a = btnp(4, -1)
  if tm <= 0 or btnp(5, -1) or a and not c then
    --[big
    if in_order() then
      if tm <= 0 then
        bad = 4
        finish()
      elseif rule == 7 then
        again, heard = true, 0
      else
        sequence()
        snd("select")
      end
      return
    end
    if rule == 5 then
      for q in all(cells) do if q.load and tm > 0 then say = "Still loading..." snd("blip") return end end
    end
    --big]
    verify()
    snd("select")
    return
  end
  --[big
  if again and barrage() then again = nil end
  if in_order() then
    if a and not again then press(c) end
    return
  end
  --big]
  if a then
    --[big
    if rule == 5 then
      if c.load then return end
      if c.k == 8 then
        c.load, c.k = 24, decoy()
        if left > 0 and rnd(1) < 0.7 then c.k = 8 left -= 1 end
        snd({wave = "noise", freq = 500, slide = -300, ms = 120, vol = 0.5})
      else
        c.on, c.bad = true, true
        bad = c.k == 3 and 3 or 2
        finish()
      end
      return
    end
    --big]
    c.on = not c.on
    snd({wave = "sq25", freq = c.on and 1200 or 700, ms = 20, vol = 0.4})
    --[big
    if c.on and rule == 4 and edge(c) then snd({wave = "tri", freq = 1760, ms = 180, vol = 0.7}) end
    --big]
  end
  --[big
  for q in all(cells) do
    if q.load then
      q.load -= 1
      if q.load < 0 then q.load = nil end
    end
  end
  --big]
  if tm == marks[1] then
    deli(marks, 1)
    event()
  end
end

function tickmark(x, y)          -- Adjacent lines are used, because a line 2 pixels wide has round ends.
  circfill(x + 5, y + 5, 5, 7)
  line(x + 2, y + 5, x + 4, y + 7, 0)
  line(x + 4, y + 7, x + 8, y + 3, 0)
  line(x + 2, y + 6, x + 4, y + 8, 0)
  line(x + 4, y + 8, x + 8, y + 4, 0)
end

function draw_grid()
  local W = C * N
  rectfill(GX, GY, GX + W, GY + W, 7)
  clip(GX, GY, W, W)
  --[big
  if rule == 4 and big then
    camera(-GX, -GY)
    for b in all(big) do burst(b.x, b.y, b.r, 0) end
    camera()
    for c in all(cells) do
      local x, y = GX + (c.i - 1) % N * C, GY + (c.i - 1) // N * C
      if c.a == 0 then rectfill(x, y, x + C, y + C, 7) end
    end
  end
  --big]
  for c in all(cells) do
    local x, y = GX + (c.i - 1) % N * C, GY + (c.i - 1) // N * C
    if rule ~= 4 then
      local z = 1 - c.g / GR
      if c.from and c.g > 0 then
        local fx, fy = GX + (c.from - 1) % N * C, GY + (c.from - 1) // N * C
        pic(7, flr(fx + (x - fx) * z), flr(fy + (y - fy) * z), 1, 1)
      elseif c.g > 0 and c.k ~= 8 and c.o == 8 then
        pic(8, x, y, c.i, 1 - z)
      --[big
      elseif c.ch then
        font(2)
        print(c.ch, x + (C - 7) // 2 + (c.n and 3 or 0), y + (C - 15) // 2 + (c.n and 2 or 0), 0)
        font(0)
      elseif c.load then
        for q = 0, 7 do if q > (clk // 3) % 8 - 3 and q <= (clk // 3) % 8 then circfill(x + C / 2 + cos(q / 8) * C / 5, y + C / 2 + sin(q / 8) * C / 5, 1, 0) end end
      --big]
      else
        pic(c.k, x, y, c.i, c.k == 8 and c.g > 0 and z or 1)
      end
    end
  end
  --[big
  if fog > 0 then
    dither(min(0.8, fog / 60))
    rectfill(GX, GY, GX + W, GY + W, 7)
    dither()
  end
  --big]
  for i = 1, N - 1 do
    line(GX + i * C, GY, GX + i * C, GY + W, 0)
    line(GX, GY + i * C, GX + W, GY + i * C, 0)
  end
  for c in all(cells) do
    local x, y = GX + (c.i - 1) % N * C, GY + (c.i - 1) // N * C
    if c.on and (rule ~= 4 or state ~= "result" or c.bad) then
      for k = 0, 2 do rect(x + k, y + k, x + C - k, y + C - k, 0) end
      --[big
      if c.n then
        circfill(x + 6, y + 6, 6, 7)
        print(c.n, x + 4, y + 2, 0)
      elseif not in_order() then
      --big]
      tickmark(x, y)
      --[big
      end
      --big]
    end
    --[big
    if c.n and not c.on then
      rectfill(x + 1, y + 1, x + 8, y + 10, 0)
      print(c.n, x + 3, y + 1, 7)
    end
    --big]
    if state == "result" then
      if c.bad and (wait // 6 % 2 == 0 or wait < 24 and rule ~= 4) then
        if c.on then
          for k = 0, 2 do
            line(x + 5 + k, y + 5, x + C - 7 + k, y + C - 5, 0)
            line(x + 5 + k, y + C - 5, x + C - 7 + k, y + 5, 0)
          end
        else
          drawmode("xor")
          rectfill(x + 1, y + 1, x + C - 1, y + C - 1, 7)
          drawmode()
        end
      end
  --[big
      if rule == 4 and (edge(c) or c.bad) and rt > (ok and 6 or 36) then
        local t = c.nth and rt >= 12 + c.nth * 8 and "+" .. c.pts or flr(c.a * 100 + 0.5) .. "%"
        local ly = c.up and y + 1 or y + C - 10
        rectfill(x + 1, ly, x + 2 + text_width(t), ly + 9, 0)
        print(t, x + 2, ly, 7)
      end
  --big]
    end
  end
  clip()
end

ARROW = sprite{"oo.......", "o#o......", "o##o.....", "o###o....", "o####o...", "o#####o..", "o######o.", "o####ooo.", "o#oo##o..", "oo..o##o.", "....o##o.", ".....oo.."}
function pointer()
  local x, y
  if cx < N then
    x, y = GX + cx * C + C * 0.6, GY + cy * C + C * 0.5
  else
    x, y = BX + BW * 0.7, BY + 5
  end
  px += (x - px) * 0.5
  py += (y - py) * 0.5
  spr(ARROW, px, py)
  if cx < N then
    x, y = GX + cx * C, GY + cy * C
    for k = 1, 2 do
      for a = 0, 1 do
        for b = 0, 1 do
          local u, v = x + (a == 0 and k or C - k), y + (b == 0 and k or C - k)
          line(u, v, u + (a == 0 and 5 or -5), v, 0)
          line(u, v, u, v + (b == 0 and 5 or -5), 0)
        end
      end
    end
  end
end

--[big
function crooked(x, y, w)
  local n = 9 * #word
  sheet(2, 64, 16)
  target(2)
  cls(0)
  font(2)
  for i = 1, #word do print(sub(word, i, i), (i - 1) * 9, 0, 7) end
  font(0)
  target()
  drawmode("paper")
  local x0 = x + (w - n) // 2
  sheet(2)
  for i = 0, n - 1 do sspr(i, 0, 1, 16, x0 + i, y + 3 + flr(2 * sin(i / 47 + wave / 7) + 0.5)) end
  sheet(0)
  drawmode()
  local ly
  for i = -8, n + 8 do
    local v = y + 11 + flr(4 * sin(i / 90 + wave / 5))
    line(x0 + i, ly or v, x0 + i, v, 0)
    ly = v
  end
end
--big]
MFLAK = sprite{"o#o#o#o", "oo###oo", "o##o##o", "oo###oo", "o#o#o#o"}
MPLANE = sprite{"ooo#ooo", "oo##ooo", "o#####o", "oo##ooo", "ooo#ooo"}
function head()
  local s = WORDS[rule]
  if tiny then
    if state == "result" then s = ok and "Human" .. "\n+" .. gain or "Please\ntry again" end
  end
  local x, w, y = flat and PX or GX, flat and PW or C * N, flat and 0 or GY - HH
  rectfill(x, y, x + w, y + 20, 7)
  --[big
  if rule == 8 then crooked(x, y, w) else
  --big]
  print(s, x + (tiny and 1 or 4), y + 1, 0)
  --[big
  end
  --big]
  local y2 = y + 24
  if tm > 90 or tm // 4 % 2 == 0 or state ~= "play" then rectfill(x, y2 - 1, x + w * max(0, tm) / full, y2, 7) end
  for t in all(marks) do
    if tm - t > 30 or tm // 3 % 2 == 0 or state ~= "play" then spr(rule == 2 and MPLANE or MFLAK, x + w * t / full - 3, y + 21) end
  end
end

function button()
  local none = true
  for c in all(cells) do if c.on then none = false end end
  local s = none and rule ~= 5 and "SKIP" or "VERIFY"
  --[big
  if in_order() then s = rule == 7 and "REPLAY" or "RELOAD" end
  --big]
  local d = state == "check" and 1 or 0
  rectfill(BX, BY + d, BX + BW - 1, BY + (tiny and 11 or 15) + d, 7)
  if state == "check" then
    for q = 0, 7 do if (q - tt // 2) % 8 < 4 then circfill(BX + BW / 2 + cos(q / 8) * 4, BY + (tiny and 6 or 8) + sin(q / 8) * 4, 1, 0) end end
  else
    print(s, BX + (BW - 6 * #s) // 2 + 1, BY + (tiny and 1 or 3), 0)
  end
  --[big
  if not tiny then button_icon(BTN_B, BX + BW + 4, BY + 3) end
  --big]
end

function draw_play()
  draw_grid()
  head()
  local hearts = string.rep("♥", lives)
  if tiny then
    print(wave .. " " .. hearts, PX, 27, 7)
    print(score, PX, 38, 7)
  --[big
  else
    local y = 26
    if not flat then
      local t = "CAPTCHA THE"
      print(t, PX + (PW - text_width(t)) // 2, 2, 7)
      logo(3, PX + PW // 2, 14)
      y = 44
    end
    print("Wave " .. wave, PX + 2, y, 7)
    print(hearts, PX + PW - 18, y, 7)
    print(tostr(score), PX + 2, y + 10, 7)
    if streak > 1 then print("x" .. streak, PX + PW - 12, y + 10, 7) end
    textbox(state == "check" and "Verifying..." or say, PX + 2, y + (flat and 21 or 24), PW - 2, "left", 7)
  --big]
  end
  button()
  if state == "intro" then
    if wait > 14 then splash() end
  elseif state == "play" then
    pointer()
  end
end

function splash()
  local W, o = C * N, C
  rectfill(GX, GY, GX + W, GY + W, 7)
  C = GS // 2
  local x, y = GX + W // 2 - C // 2, GY + W // 2 - C // 2
  if rule == 2 then
    local q = Q[7]
    Q[7] = {}
    for p in all(q) do
      local r = {}
      for v in all(p) do add(r, v * C / o) end
      add(Q[7], r)
    end
    pic(7, x, y, 1, 1)
    Q[7] = q
  else
    if rule == 6 then dither(0.5) end
    pic(8, x, y, 1, 1)
    dither()
  end
  if rule == 7 then
    for k = 1, 3 do circ(x + C // 2, y + C // 2, C * (0.4 + k * 0.13), 0) end
  end
  if rule == 4 then
    line(GX, GY + W // 2, GX + W, GY + W // 2, 0)
    line(GX + W // 2, GY, GX + W // 2, GY + W, 0)
  end
  if rule == 3 then for k = 0, 3 do line(x + k, y, x + C - 3 + k, y + C, 0) end end
  C = o
end

--[big
LOGO = {{0, 0, 98, 14}, {0, 14, 31, 10}, {0, 24, 89, 21}}
function logo(i, x, y)
  local l = LOGO[i]
  sheet(1)
  sspr(l[1], l[2], l[3], l[4], x - l[3] // 2, y)
  sheet(0)
end
--big]

function draw_title()
  draw_grid()
  local x = PX + PW // 2
  local y = flat and 1 or max(3, SH // 2 - 54)
  if tiny then
    print("CAPTCHA\nTHE FLAK", PX, 1, 7)
    print("best\n" .. best, PX, 23, 7)
  --[big
  else
    logo(1, x, y)
    logo(2, x, y + 20)
    logo(3, x, y + 35)
  --big]
  end
  y = flat and SH - (tiny and 21 or 24) or y + 64
  --[big
  if not flat then
    rectfill(GX, GY - HH, GX + C * N, GY - 4, 7)
    print(best > 0 and "Best score\n" .. best or "Prove you are\non our side", GX + 4, GY - HH + 2, 0)
  end
  --big]
  rect(PX, y, PX + PW - 1, min(SH - 1, y + 24), 7)
  rect(PX + 3, y + 5, PX + 13, y + 15, 7)
  if boxed then tickmark(PX + 3, y + 5) end
  --[big
  if not tiny then button_icon(BTN_A, PX + PW - 17, y + 7) end
  --big]
  print(tiny and "I'm no\nbomber" or "I am not\na bomber", PX + 18, y + (tiny and 1 or 2), 7)
end

--[big
FIG = {104, 0, 23, 128, 0, 18, 147, 0, 23, 171, 0, 23, 195, 0, 22, 218, 0, 23, 104, 24, 23, 128, 24, 20, 149, 24, 24, 174, 24, 23, 198, 24, 37}
function verdict(y)
  local t, w = {human // 10, human % 10, 10}, 2
  if human < 10 then deli(t, 1) end
  for d in all(t) do w += FIG[d * 3 + 3] + 1 end
  local x = (SW - w) // 2
  sheet(1)
  for d in all(t) do
    sspr(FIG[d * 3 + 1], FIG[d * 3 + 2], FIG[d * 3 + 3], 24, x, y)
    x += FIG[d * 3 + 3] + 2
  end
  sheet(0)
end
--big]

function draw_over()
  local function mid_text(t, y) print(t, (SW - text_width(t)) // 2, y, 7) end
  if tiny then
    mid_text("You are", 4)
    font(2)
    mid_text(human .. "% human", 18)
    font(0)
    mid_text(score .. "  Ⓐ again", 48)
  --[big
  else
    local y = SH // 2 - 40
    mid_text("Verification complete. You are", y)
    verdict(y + 15)
    mid_text("human and " .. 100 - human .. "% " .. rest, y + 41)
    mid_text((record and "New best " or "Score ") .. score .. (record and "" or "   Best " .. best), y + 55)
    mid_text("Ⓐ try again", flat and SH - 11 or SH - 14)
  --big]
  end
end

function _draw()
  cls(0)
  if state == "title" then draw_title() elseif state == "over" then draw_over() else draw_play() end
end
