local function sxy(x, y) return (x - camx) * s + 150, (y - camy) * s + 120 end
to_screen = sxy
-- A plane is a repeating profile drawn as precut rectangles, which are cheaper than the polygon fill of the engine.
local STEP = 5
local N = 400 // STEP + 1
local K = 8
local BUCKETS = 16
local COPIES = 4
local RAMP, ONES = array(N, "f32"), array(N, "f32")
for i = 0, N - 1 do RAMP[i] = i ONES[i] = 1 end
local XS, YS = array(N, "f32"), array(N, "f32")
YS:fill(0.5)
local MAXREC = 600
local WREC, ONE2 = array(4 * MAXREC, "f32"), array(2 * MAXREC, "f32")
ONE2:fill(1)

local function decode(hex, n)
  local a = array(n, "f32")
  for i = 0, n - 1 do a[i] = tonumber(hex:sub(2 * i + 1, 2 * i + 2), 16) / 255 end
  return a
end

local function load_rects(hex, nrec, j0, m, per)
  -- f32 records: x0, top level, x1, bottom level (x in world units, level relative to the highest peak). bi[b]: first record of bucket b.
  local one, bi0, last = array(4 * nrec, "f32"), {}, -1
  for r = 0, nrec - 1 do
    local o = 12 * r
    local xa, xb = tonumber(hex:sub(o + 1, o + 4), 16), tonumber(hex:sub(o + 5, o + 8), 16)
    local ja, jb = tonumber(hex:sub(o + 9, o + 10), 16) + j0, tonumber(hex:sub(o + 11, o + 12), 16) + j0
    one[4 * r], one[4 * r + 1], one[4 * r + 2], one[4 * r + 3] = xa / 65536 * per, (jb + 1) / m, xb / 65536 * per, ja / m
    local b = xa * BUCKETS // 65536
    for q = last + 1, b do bi0[q] = r end
    last = b
  end
  for q = last + 1, BUCKETS do bi0[q] = nrec end
  local st, bi = array(4 * nrec * COPIES, "f32"), {}
  for c = 0, COPIES - 1 do
    st:copy(one, 0, 4 * nrec * c, 4 * nrec)
    if c > 0 then st:add(ONE2, c * per, 4 * nrec * c, 2 * nrec, 2, 0, 1) end
    for q = 0, BUCKETS - 1 do bi[c * BUCKETS + q] = c * nrec + bi0[q] end
  end
  bi[COPIES * BUCKETS] = COPIES * nrec
  return {s = st, bi = bi, base = j0 / m}
end

local function plane(name)
  local p, r = PLANES[name], RANGE_DATA[name]
  p.n, p.h = r.n, decode(r.h, r.n)
  p.body = load_rects(r.br, r.nbr, r.bj0, r.m, p.per)
  if r.cr then p.cap = load_rects(r.cr, r.ncr, r.cj0, r.m, p.per) end
  p.fw = array(N, "f32")
  return p
end
FAR, MID, HILL = plane("FAR"), plane("MID"), plane("HILL")
NEAR = {fw = array(N, "f32")}

local function edge(l)
  local k = s * (0.4 + 0.6 * l.f)
  l.k, l.xw0, l.rk = k, (-150) / k + camx * l.f + (l.ph or 0), l.range * k
  l.yb0 = (l.top + l.range - camy * l.f + (120 + l.dy) / k) * k
end

function skyline(l)
  local k = l.k
  XS:fill(l.xw0 / l.per * l.n + 0.5) XS:add(RAMP, STEP / k / l.per * l.n)
  sample(l.h, l.n, XS, YS, l.fw, 0, 1)
  l.fw:mul(-l.rk) l.fw:add(ONES, l.yb0)
end

local function draw_rects(l, st, c, bottom)
  local per, k = l.per, l.k
  local xr = l.xw0 - math.floor(l.xw0 / per) * per
  local b0 = math.floor(xr / per * BUCKETS)
  local b1 = math.min(COPIES * BUCKETS - 1, math.floor((xr + SCREEN_W / k) / per * BUCKETS))
  local i0 = st.bi[b0]
  local cnt = math.min(MAXREC, st.bi[b1 + 1] - i0)
  local cx = -xr * k
  WREC:fill(cx, 0, 4 * cnt)
  WREC:add(st.s, k, 0, 2 * cnt, 2, 4 * i0, 2)
  WREC:add(ONE2, l.yb0 - cx, 1, 2 * cnt, 2, 0, 1)
  WREC:add(st.s, -l.rk, 1, 2 * cnt, 2, 4 * i0 + 1, 2)
  drawlist("rectfill", WREC, cnt, 4, c)
  local top = l.yb0 - l.rk * st.base
  if top < bottom then rectfill(0, math.max(0, top), SCREEN_W - 1, bottom, c) end
end

local XY = array(2 * N, "f32")
for i = 0, N - 1 do XY[2 * i] = i * STEP end
local CHP = array(2 * (K + 3), "f32")

-- CM[i] is the largest y (the lowest point) over i .. i + 7.
local CA, CB, CM = array(N, "f32"), array(N, "f32"), array(N, "f32")
local NCH = (N - 2) // K + 1
local function prep(e, lows)
  CA:copy(e) CB:copy(e, 1, 0, N - 1) CA:op("max", CB)
  CB:copy(CA, 2, 0, N - 2) CB:op("max", CA)
  CM:copy(CB) CA:copy(CB, 4, 0, N - 4) CM:op("max", CA)
  local lo = -1e9
  for c = 1, NCH do
    local i0 = (c - 1) * K
    local a, b = CM[i0], CM[math.max(i0, i0 + math.min(K, N - 1 - i0) - 7)]
    if b > a then a = b end
    lows[c] = a
    if a > lo then lo = a end
  end
  return lo
end
NEAR.lows = {}

local function fill_profile(e, lows, c, bottom)
  -- The profile is filled in chunks because polyfill processes every edge on every row of the bounding box.
  XY:lerp(e, 1, 1, N, 2, 0, 1)
  for ch = 1, NCH do
    local i0 = (ch - 1) * K
    local m = math.min(K, N - 1 - i0)
    local lo = lows[ch]
    local x0, x1 = i0 * STEP, (i0 + m) * STEP
    if lo >= -1 then
      CHP:copy(XY, 2 * i0, 0, 2 * (m + 1))
      local j = 2 * (m + 1)
      CHP[j] = x1 CHP[j + 1] = lo CHP[j + 2] = x0 CHP[j + 3] = lo
      polyfill(CHP, c, m + 3)
    end
    if lo < bottom then rectfill(x0, math.max(0, lo), x1, bottom, c) end
  end
end

local LREC = array(4 * (N - 1), "f32")
local function outline(e, c)
  XY:lerp(e, 1, 1, N, 2, 0, 1)
  LREC:lerp(XY, 1, 0, N - 1, 4, 0, 2) LREC:lerp(XY, 1, 1, N - 1, 4, 1, 2)
  LREC:lerp(XY, 1, 2, N - 1, 4, 2, 2) LREC:lerp(XY, 1, 3, N - 1, 4, 3, 2)
  drawlist("line", LREC, N - 1, 4, c)
end

local HX, HR = array(2 * 41, "f32"), array(4 * 40, "f32")
for i = 0, 40 do HX[2 * i] = i * 2 * STEP end
local function skyline_line(e)
  HX:lerp(e, 1, 1, 41, 2, 0, 2)
  HR:lerp(HX, 1, 0, 40, 4, 0, 2) HR:lerp(HX, 1, 1, 40, 4, 1, 2)
  HR:lerp(HX, 1, 2, 40, 4, 2, 2) HR:lerp(HX, 1, 3, 40, 4, 3, 2)
  drawlist("line", HR, 40, 4, 7)
end

local function crest(e, c)
  outline(e, c)
  camera(0, -1) drawlist("line", LREC, N - 1, 4, c) camera()
end

local SPRAY = {}
for i = 1, 14 do
  local u = i / 14
  local spread = ((i * 0.618) % 1 - 0.5) * 6
  SPRAY[i] = {4 + u * 26, -(u * 10 + u * u * 6) + spread * u, 2.6 - u * 1.6}
end
local function spray(x, y, ang, k)
  local t = -ang / TAU                 -- rot turns counterclockwise on the screen, but ang is clockwise (y points down).
  drawmode("xor")
  for _, p in ipairs(SPRAY) do
    local px, py = -p[1] - 10, p[2] + 3
    local r = math.max(1, p[3] * k)
    local dx, dy = rot(px, py, t)
    local sx, sy = x + dx * k, y + dy * k
    rectfill(sx - r / 2, sy - r / 2, sx + r / 2, sy + r / 2, 7)
  end
  drawmode()
end
-- Crow units: the crow is 44 units long from beak to tail. x points forward, y points down and the origin is at the feet.

local function spline(src, steps)
  local n = #src // 2
  local out = {}
  for i = 0, n - 1 do
    local function P(j) j = (j % n) return src[2 * j + 1], src[2 * j + 2] end
    local x0, y0 = P(i - 1) local x1, y1 = P(i) local x2, y2 = P(i + 1) local x3, y3 = P(i + 2)
    for t = 0, steps - 1 do
      local u = t / steps
      local u2, u3 = u * u, u * u * u
      out[#out + 1] = 0.5 * (2 * x1 + (-x0 + x2) * u + (2 * x0 - 5 * x1 + 4 * x2 - x3) * u2 + (-x0 + 3 * x1 - 3 * x2 + x3) * u3)
      out[#out + 1] = 0.5 * (2 * y1 + (-y0 + y2) * u + (2 * y0 - 5 * y1 + 4 * y2 - y3) * u2 + (-y0 + 3 * y1 - 3 * y2 + y3) * u3)
    end
  end
  return out
end

local function f32(t)
  local a = array(#t, "f32")
  for i = 1, #t do a[i - 1] = t[i] end
  return a
end


