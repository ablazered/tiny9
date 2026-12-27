
local function pick(c) return c end
local function solid(w, h, inside)
  local function on(x, y) return x >= 0 and y >= 0 and x < w and y < h and inside(x, y) end
  return shape(w, h, function(x, y)
    if not on(x, y) then return "." end
    return (on(x - 1, y) and on(x + 1, y) and on(x, y - 1) and on(x, y + 1) and (x + y) % 4 ~= 0) and "o" or "#"
  end)
end
function part_rows(p)
  local k, W = p.k, SZW[p.sz or 2]
  if k == "pod" then
    local h = p.sz == 3 and 24 or 15
    return shape(W, h, function(x, y, w, hh)
      local t = y / (hh - 1)
      local half = (w / 2) * (0.42 + 0.58 * t)
      local d = mabs(x - (w - 1) / 2)
      if d > half then return "." end
      if y >= 4 and y <= 6 + (p.sz == 3 and 3 or 0) and d < half - 2 and (x + 1) % 4 ~= 0 then return "o" end
      if y == hh - 3 then return "o" end
      if y == 1 then return "o" end
      return "#"
    end)
  elseif k == "can" then
    local h = p.sz == 3 and 20 or 13
    return shape(W, h, function(x, y, w, hh)
      local d = mabs(x - (w - 1) / 2)
      local half = w / 2 - (y < 3 and 2 or 0)
      if d > half then return "." end
      if y >= 3 and y <= hh - 4 and d > 1 and d < half - 1 and y % 4 ~= 2 then return (x % 3 == 0) and "#" or "o" end
      return "#"
    end)
  elseif k == "probe" then
    if p.shape == "ball" then
      return shape(10, 12, function(x, y)
        if y >= 9 then return (x == 2 or x == 7) and "#" or "." end
        local dx, dy = x - 4.5, y - 4.5
        local r = dx * dx + dy * dy
        if r > 21 then return "." end
        if r < 4 then return "o" end
        return "#"
      end)
    end
    local h = p.sz == 3 and 10 or 7
    return shape(W, h, function(x, y, w, hh)
      local d = mabs(x - (w - 1) / 2)
      local cut = p.shape == "okto" and (y == 0 or y == hh - 1) and 2 or p.shape == "hecs" and mabs(y - (hh - 1) / 2) or 0
      if d > w / 2 - cut then return "." end
      if y == flr(hh / 2) and d < w / 2 - 2 then return "o" end
      if p.shape == "ring" and y > 1 and y < hh - 2 and d < w / 2 - 4 then return "o" end
      return "#"
    end)
  elseif k == "tank" then
    local h = p.h
    return shape(W, h, function(x, y, w, hh)
      if p.orange then
        if (y == 2 or y == hh - 3) and x > 0 and x < w - 1 then return "o" end
        if y > 4 and y < hh - 5 and x == 2 then return "o" end
        return "#"
      end
      if x == 0 or x == w - 1 or y <= 1 or y >= hh - 2 then return "#" end
      if x == w - 3 or (y % 8 == 4 and hh > 10) then return "#" end
      return "o"
    end)
  elseif k == "eng" then
    local b = p.bell
    local mh = ({2, 3, 3, 4, 4, 10, 6, 4, 6, 7, 8})[b]
    local bh = ({4, 5, 6, 12, 10, 12, 10, 10, 12, 16, 18})[b]
    local bw = ({6, 8, 14, 10, 12, 10, 14, 24, 20, 26, 34})[b]
    local w = max(W, bw)
    return shape(w, mh + bh, function(x, y, ww, hh)
      local d = mabs(x - (ww - 1) / 2)
      if y < mh then
        if d > W / 2 - (y == 0 and 0 or 1) then return "." end
        if b == 6 and y > 1 and y < mh - 1 and y % 2 == 0 then return "o" end
        return (y == mh - 1 and d < W / 2 - 2) and "o" or "#"
      end
      local t = (y - mh) / max(1, bh - 1)
      local half = (bw / 2) * (0.35 + 0.65 * t)
      if b == 8 then half = (bw / 2) * (0.6 + 0.4 * t) end
      if d > half then return "." end
      if t > 0.2 and mabs(x - (ww - 1) / 2 + half * 0.45) < 0.8 then return "o" end
      if y == mh + bh - 1 and d < half - 1 then return "o" end
      return "#"
    end)
  elseif k == "srb" then
    return shape(W, p.h + 5, function(x, y, w, hh)
      local d = mabs(x - (w - 1) / 2)
      if y >= hh - 5 then return d <= 2 + (y - (hh - 5)) * 0.6 and "#" or "." end
      if y < 3 then return d < w / 2 - (2 - y) and "#" or "." end
      if x == 0 or x == w - 1 then return "#" end
      if (x + y) % 6 < 3 then return "#" end
      return "o"
    end)
  elseif k == "wheel" then
    return shape(W, 5, function(x, y, w)
      if y == 2 and x % 3 == 1 and x > 0 and x < w - 1 then return "o" end
      return "#"
    end)
  elseif k == "adapt" then
    local Wt = SZW[p.sz2]
    return shape(W, p.sz == 4 and 14 or 10, function(x, y, w, hh)
      local half = (Wt + (w - Wt) * y / (hh - 1)) / 2
      local d = mabs(x - (w - 1) / 2)
      if d > half then return "." end
      if d < half - 2 and y > 1 and y < hh - 2 and y % 3 == 0 then return "o" end
      return "#"
    end)
  elseif k == "girder" then
    return shape(8, p.h, function(x, y)
      if x == 0 or x == 7 then return "#" end
      if (x - y) % 7 == 0 or (x + y) % 7 == 0 then return "#" end
      return "."
    end)
  elseif k == "dec" or k == "sep" then
    return shape(W, k == "sep" and 6 or 4, function(x, y, w, hh)
      if y == flr(hh / 2) then return (k == "sep" and x % 3 == 0) and "#" or "o" end
      return "#"
    end)
  elseif k == "rdec" then
    return shape(4, 10, function(x, y) return (x == 1 and y > 1 and y < 8) and "o" or "#" end)
  elseif k == "cone" then
    local h = flr(W * 1.1)
    return shape(W, h, function(x, y, w, hh)
      local half = (w / 2) * ((y + 1) / hh) ^ 0.6
      local d = mabs(x - (w - 1) / 2)
      return d <= half and "#" or "."
    end)
  elseif k == "fin" then
    local h = p.fin > 1.3 and 16 or 12
    return shape(7, h, function(x, y, w, hh)
      local edge = (y / hh) * w
      if x < edge then return y > hh - 3 and x > 4 and "." or "#" end
      return "."
    end)
  elseif k == "chute" then
    local w = max(6, W - 4)
    return shape(w, 6, function(x, y, ww, hh)
      local d = mabs(x - (ww - 1) / 2)
      if d > ww / 2 - (5 - y) * 0.5 then return "." end
      return y == 3 and "o" or "#"
    end)
  elseif k == "rchute" then
    return shape(6, 9, function(x, y) if y < 2 then return (x > 0 and x < 5) and "#" or "." end return y == 5 and "o" or "#" end)
  elseif k == "leg" then
    local L = p.crash > 15 and 18 or p.crash > 11 and 14 or 10
    return shape(8, L, function(x, y, w, hh)
      if y >= hh - 2 then return x >= 2 and "#" or "." end
      local cx = 1 + y * 5 / hh
      return mabs(x - cx) < 1.2 and "#" or (x == 0 and y < 4) and "#" or "."
    end)
  elseif k == "shield" then
    return shape(W + 2, 5, function(x, y, w, hh)
      local d = mabs(x - (w - 1) / 2)
      if y == 4 and d > w / 2 - 3 then return "." end
      return y == 1 and "o" or "#"
    end)
  elseif k == "ant" then
    local h = p.big and 16 or 12
    return shape(5, h, function(x, y, w, hh)
      if y < 3 and p.big then return "#" end
      if y == hh - 1 then return "#" end
      return x == 2 and "#" or "."
    end)
  elseif k == "sci" then
    local e = p.exp
    if e == "goo" then return shape(8, 10, function(x, y) if y == 0 or y == 9 then return "#" end if x > 1 and x < 6 and y > 2 and y < 7 then return "o" end return "#" end) end
    if e == "temp" then return shape(4, 9, function(x, y) return (y < 7 and x == 1) and "#" or (y >= 6 and "#" or ".") end) end
    if e == "pres" then return shape(6, 6, function(x, y) local dx, dy = x - 2.5, y - 2.5 return dx * dx + dy * dy < 7 and ((dx * dx + dy * dy < 2) and "o" or "#") or "." end) end
    if e == "seis" then return shape(8, 5, function(x, y) return (y == 2 and x > 1 and x < 6) and "o" or "#" end) end
    if e == "grav" then return shape(7, 9, function(x, y) return mabs(x - 3) + mabs(y - 4) <= 4 and ((mabs(x - 3) + mabs(y - 4) < 2) and "o" or "#") or "." end) end
    return shape(9, 7, function(x, y) if y == 3 and x > 1 and x < 7 then return "o" end return (x + y) % 9 == 0 and "o" or "#" end)
  elseif k == "scibay" then
    return shape(W, 12, function(x, y, w, hh)
      if x == 0 or x == w - 1 or y == 0 or y == hh - 1 then return "#" end
      if mabs(x - y * (w - 1) / (hh - 1)) < 1 or mabs(x - (w - 1) + y * (w - 1) / (hh - 1)) < 1 then return "#" end
      return "o"
    end)
  end
  return {"####", "####"}
end
-- Built during loading, a few per frame, because one call must not run too long.
LOADQ = {}
SMALLER = {}
for p in all(PART) do
  add(LOADQ, function()
    local rows = part_rows(p)
    p.rows = rows
    p.w, p.hh = #rows[1], #rows
    if p.radial then p.spr = sprite(outlined(rows)) p.sprf = sprite(outlined(hflip(rows))) smaller(p, false) smaller(p, true) end
  end)
  if not p.radial then
    add(LOADQ, function() p.spr = sprite(outlined(p.rows)) smaller(p, false) end)
    add(LOADQ, function() p.sprf = sprite(outlined(hflip(p.rows))) smaller(p, true) end)
  end
end
function smaller(p, flip)
  local h = halved(flip and hflip(p.rows) or p.rows)
  SMALLER[flip and p.sprf or p.spr] = {sprite(outlined(h)), sprite(outlined(halved(h)))}
end

FLAG = sprite(outlined({
  "#.............",
  "##############",
  "#ooooooooooooo",
  "#oooo##oooooo#",
  "#ooo####ooooo#",
  "#oo##oo##oooo#",
  "#ooo####ooooo#",
  "#oooo##oooooo#",
  "##############",
  "#.............", "#.............", "#.............", "#.............", "#.............",
  "#.............", "#.............", "#.............", "#.............", "##............"}))
CANOPY = sprite(outlined(shape(36, 12, function(x, y, w, h)
  local dx = (x - 17.5) / 18
  local top = (1 - dx * dx) * 11
  if 11 - y > top then return "." end
  if y > 8 and ((x % 6) < 3) then return "o" end
  if (x % 6) == 0 then return "o" end
  return "#"
end)))
SEMICANOPY = sprite(outlined(shape(10, 14, function(x, y, w, h)
  local d = mabs(x - 4.5)
  if d > 1 + y * 0.3 then return "." end
  return (y % 4 == 1) and "o" or "#"
end)))
TREE = sprite(outlined(shape(9, 14, function(x, y)
  if y >= 10 then return x == 4 and "#" or "." end
  local half = (y + 1) * 0.45
  return mabs(x - 4) <= half and ((x + y) % 4 == 0 and "o" or "#") or "."
end)))
SMOKE_R = {6, 9, 13, 18, 25, 34}
SMOKE = {}
local GRAIN = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5}
for i, r in ipairs(SMOKE_R) do
  SMOKE[i] = {}
  for age = 1, 3 do
    add(LOADQ, function()
      local w = 2 * r + 1
      local dense, dark = 3.6 - age, 0.36 - age * 0.05
      SMOKE[i][age] = sprite(shape(w, w, function(x, y)
        local dx, dy = (x - r) / r, (y - r) / r
        local d2 = dx * dx + dy * dy
        if d2 >= 1 then return "." end
        local lump = msin(dx * 5.1 + i * 1.7) * msin(dy * 4.3 + i * 2.3 + dx * 2)
        local v = (1 - msqrt(d2) + 0.13 * lump - 0.05) * dense
        if v < (GRAIN[(y % 4) * 4 + x % 4 + 1] + 0.5) / 16 then return "." end
        local tone = dark + 0.42 * dy + 0.16 * dx - 0.22 * lump
        return tone > (GRAIN[((y + 1) % 4) * 4 + (x + 2) % 4 + 1] + 0.5) / 16 and "#" or "o"
      end))
    end)
  end
end
add(LOADQ, function()
  GLARE = sprite(shape(57, 41, function(x, y)
    local dx, dy = (x - 28) / 28, (y - 20) / 20
    local v = 1 - msqrt(dx * dx + dy * dy)
    return v * 2.4 > (GRAIN[(y % 4) * 4 + x % 4 + 1] + 0.5) / 16 and "o" or "."
  end))
end)
-- a puff of radius r px (up to 34), age 1..3
function smoke_puff(x, y, r, age)
  local i = 1
  while i < #SMOKE_R and SMOKE_R[i] < r do i += 1 end
  spr(SMOKE[i][age], flr(x) - SMOKE_R[i], flr(y) - SMOKE_R[i])
end
CLOUD = sprite(outlined(shape(60, 18, function(x, y)
  local function blob(cx, cy, r) local dx, dy = (x - cx) / r, (y - cy) / (r * 0.7) return dx * dx + dy * dy end
  local v = math.min(blob(16, 11, 12), blob(30, 8, 14), blob(45, 11, 12))
  if v > 1 then return "." end
  if v > 0.78 then return "#" end
  if y > 13 and x % 4 == 0 then return "#" end
  return "o"
end)))
CRATER = sprite(shape(30, 7, function(x, y)
  local dx, dy = (x - 14.5) / 15, (y - 3) / 3.5
  local r = dx * dx + dy * dy
  if r > 1 then return "." end
  if r > 0.7 then return "#" end
  if dy > 0.2 and x % 2 == 0 then return "#" end
  return "o"
end))

function boom(x, y, k, s, ink)
  s, ink = s or 1, ink or 7
  local core = 7 - ink
  if k == 1 then circfill(x, y, 4 * s, ink)
  elseif k == 2 then
    local p = {}
    for i = 0, 15 do local r = (i % 2 == 0 and 15 or 6) * s add(p, x + cos(i / 16) * r) add(p, y + sin(i / 16) * r) end
    polyfill(p, ink) circfill(x, y, 3 * s, core)
  elseif k == 3 then
    circfill(x, y, 13 * s, ink) circfill(x, y, 6 * s, core)
    for i = 0, 7 do rectfill(x + cos(i / 8) * 19 * s, y + sin(i / 8) * 19 * s, x + cos(i / 8) * 19 * s + 1, y + sin(i / 8) * 19 * s + 1, ink) end
  elseif k == 4 then
    circ(x, y, 15 * s, ink) circ(x, y, 14 * s, ink)
    for i = 0, 7 do line(x + cos(i / 8 + 0.06) * 18 * s, y + sin(i / 8 + 0.06) * 18 * s, x + cos(i / 8 + 0.06) * 23 * s, y + sin(i / 8 + 0.06) * 23 * s, ink) end
    dither(0.5) circfill(x, y, 9 * s, ink) dither()
  elseif k == 5 then
    dither(0.5) circfill(x, y, 14 * s, ink) dither(0.25) circfill(x + 3 * s, y - 4 * s, 9 * s, ink) dither()
    for i = 0, 5 do pset(x + cos(i / 6 + 0.1) * 21 * s, y + sin(i / 6 + 0.1) * 21 * s, ink) end
  elseif k == 6 then
    dither(0.25) circfill(x, y - 3 * s, 11 * s, ink) dither()
    for i = 0, 3 do pset(x + cos(i / 4 + 0.2) * 24 * s, y + sin(i / 4 + 0.2) * 24 * s, ink) end
  end
end
ICON_F = sprite{"..###..", ".#...#.", "#..#..#", "#.###.#", "#..#..#", ".#...#.", "..###.."}
ICON_S = sprite{"#.....#", ".#.#.#.", "..###..", "###o###", "..###..", ".#.#.#.", "#.....#"}
ICON_R = sprite{".#...#.", "###.###", "#######", ".#####.", "..###..", "...#...", "......."}
function icon(img, x, y) rectfill(x - 1, y - 1, x + 7, y + 7, 0) spr(img, x, y) end
function dspr(img, x, y, t, s)
  local sx = type(s) == "table" and s[1] or s or 1
  local sy = type(s) == "table" and s[2] or sx
  if mabs(t or 0) < 0.0033 and mabs(sx) > 0.9 and mabs(sx) < 1.1 and sy > 0.9 and sy < 1.1 then spr(img, flr(x - img.w / 2 + 0.5), flr(y - img.h / 2 + 0.5), sx < 0)
  else rspr(img, x, y, t, s) end
end
-- Pictures have a 1 px ring. Below scale 1 the ring disappears, so the engine's ring pass is added.
function hspr(img, x, y, t, s)
  local sc = mabs(type(s) == "table" and s[2] or s or 1)
  if sc >= 0.95 then
    if type(s) == "number" and s >= 1.1 and mabs(t or 0) < 0.0033 and pspr(img, x, y, s, false) then return end
    dspr(img, x, y, t, s) return
  end
  if type(s) == "number" and mabs(t or 0) < 0.0033 and pspr(img, x, y, sc, true) then return end
  sprite_outline(true) dspr(img, x, y, t, s) sprite_outline(false)
end
-- Cache of scaled pictures in sheet 2, as rspr is slow. At most PS_NEW renders per frame, else the nearest step within PS_NEAR is used.
PS = {w = 512, h = 512, x = 0, y = 0, row = 0, new = 0, c = {}}
PS_NEW, PS_NEAR, PS_STEP, PS_BUSY = 2, 4, 24, FRAME_BUSY
function ps_frame() PS.new = 0 end
function ps_open() if not PS.made then sheet(2, PS.w, PS.h + 192) sheet(0) PS.made = true end end
local function ps_make(img, k, ring, a)
  local q = 2 ^ (k / PS_STEP)
  local w, h = flr(img.w * q) + 4, flr(img.h * q) + 4
  if a ~= 0 then w = flr(math.sqrt(img.w * img.w + img.h * img.h) * q) + 4 h = w end
  if w > 256 or h > 256 then return nil end
  ps_open()
  if PS.x + w > PS.w then PS.x, PS.y, PS.row = 0, PS.y + PS.row, 0 end
  if PS.y + h > PS.h then PS.x, PS.y, PS.row, PS.c = 0, 0, 0, {} return nil end
  local e = {PS.x, PS.y, w, h}
  sheet(2) sheetop("fill", e[1], e[2], w, h, 0) sheet(0)
  target(2) PS.making = true
  if ring then sprite_outline(true) end
  rspr(img, e[1] + w / 2, e[2] + h / 2, a / PS_TURN, q)
  if ring then sprite_outline(false) end
  target() PS.making = false
  PS.x, PS.row, PS.new = PS.x + w, max(PS.row, h), PS.new + 1
  return e
end
PS_TURN = 128
function ps_near(c, k, a)
  for d = 1, PS_NEAR do local e = c[k - d * PS_TURN * 2] or c[k + d * PS_TURN * 2] if e then return e end end
  if a ~= 0 then return c[k - 2] or c[k + 2] end
end
-- exact: only this step is used, because parts of one craft at neighboring steps come apart.
function pspr(img, x, y, sc, ring, t, exact)
  if not (sc > 0.01 and sc < 64) then return false end
  local a = t and flr((t % 1) * PS_TURN + 0.5) % PS_TURN or 0
  local ks = (mlog(sc, 2) * PS_STEP + 0.5) // 1
  -- A picture with its own 1 px ring is not shrunk from scale 0.95 up, because a step under 1 drops a row of the ring.
  if not ring and ks < 0 and sc >= 0.95 then ks = 0 end
  local k = (ks * PS_TURN + a) * 2 + (ring and 1 or 0)
  local c = PS.c[img]
  if not c then c = {} PS.c[img] = c end
  local e = c[k]
  -- A picture without a ring is rendered on the second request for a step, so an easing camera does not render steps that are used once.
  local ask = c.ask
  if not ask then ask = {} c.ask = ask end
  local again = ring or (ask[k] and ask[k] ~= gframe)
  if not e and not ring then ask[k] = gframe end
  if not e and not exact and (stat(1) or 1) > PS_BUSY then e = ps_near(c, k, a) end
  if not e and again and PS.new < PS_NEW then e = ps_make(img, ks, ring, a) c = PS.c[img] or c if e then c[k] = e end end
  if not e and not exact then e = ps_near(c, k, a) end
  if not e then return false end
  sheet(2) sspr(e[1], e[2], e[3], e[4], (x - e[3] / 2 + 0.5) // 1, (y - e[4] / 2 + 0.5) // 1) sheet(0)
  return true
end
SQ, SQN = {}, 0
function sq_add(img, x, y, t, s)
  local sm = type(s) == "number" and s < 0.95 and SMALLER[img]
  if sm then
    local k = s < 0.475 and 2 or 1
    local img2 = sm[k]
    s = s * (img.w - 2) / (img2.w - 2)
    img = img2
  end
  SQN += 1
  local q = SQ[SQN]
  if not q then q = {} SQ[SQN] = q end
  q[1], q[2], q[3], q[4], q[5] = img, x, y, t, s
end
RING_PASS = false
function sq_draw(apart)
  if apart then
    RING_PASS = false
    for i = 1, SQN do
      local q = SQ[i]
      local t, sc = q[4] or 0, q[5]
      local hw, hh = q[1].w * sc / 2, q[1].h * sc / 2
      rect(q[2] - hw - 1, q[3] - hh - 1, q[2] + hw, q[3] + hh, 0)
      if not ((sc < 0.95 or t >= 0.0033 or t <= -0.0033 or sc > 1.1) and pspr(q[1], q[2], q[3], sc, false, t, true)) then dspr(q[1], q[2], q[3], t, sc) end
    end
    SQN = 0
    return
  end
  RING_PASS = true
  for i = 1, SQN do
    local q = SQ[i]
    local t, sc = q[4] or 0, q[5]
    if type(sc) == "number" then
      if sc < 0.95 and not pspr(q[1], q[2], q[3], sc, true, t, true) then sprite_outline(true) dspr(q[1], q[2], q[3], t, sc) sprite_outline(false) end
    elseif mabs(sc[2]) < 0.95 then sprite_outline(true) dspr(q[1], q[2], q[3], t, sc) sprite_outline(false) end
  end
  RING_PASS = false
  for i = 1, SQN do
    local q = SQ[i]
    local t, sc = q[4] or 0, q[5]
    if not (type(sc) == "number" and (sc < 0.95 or t >= 0.0033 or t <= -0.0033 or sc > 1.1) and pspr(q[1], q[2], q[3], sc, false, t, true)) then
      dspr(q[1], q[2], q[3], t, sc)
    end
  end
  SQN = 0
end
local HX, HY = {1, -1, 0, 0}, {0, 0, 1, -1}
function ringed_draw(fn, ...)
  local dt = dither
  dither = function() end
  drawmode("paper")
  for d = 1, 4 do camera(HX[d] + CAMOX, HY[d] + CAMOY) fn(...) end
  camera(CAMOX, CAMOY) drawmode() fillp() dt()
  dither = dt
  fn(...)
end
function bspr(img, x, y, sc)
  if sc >= 1.1 and pspr(img, x, y, sc, false) then return end
  if sc >= 0.95 then dspr(img, x, y, 0, sc) else hspr(img, x, y, 0, sc) end
end

SICON = {
  eng = sprite{"..####..", "..####..", ".######.", "..#..#..", ".##..##.", ".#....#.", "##....##", "########"},
  srb = sprite{"..####..", ".######.", ".#o##o#.", ".##o##o.", ".#o##o#.", ".######.", "..#..#..", ".##..##."},
  dec = sprite{"........", "########", "#o#o#o##", "........", "########", "##o#o#o#", "........", "........"},
  chute = sprite{"..####..", ".######.", "########", "#..##..#", ".#.##.#.", "..####..", "...##...", "..####.."},
}
SICON.rdec, SICON.sep, SICON.rchute = SICON.dec, SICON.dec, SICON.chute
