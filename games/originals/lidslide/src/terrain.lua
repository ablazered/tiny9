-- The hills follow the generator of Sergey Tikhonov's Tiny Wings remake (github.com/haqu/tiny-wings, Terrain.mm, MIT license, Copyright (c) 2011 Sergey Tikhonov). A crow is 44 units long. y points down.

TX, TY, TK = {}, {}, {}               -- Key points. TK is the kind of the segment from each point: 0 half cosine (zero slope at both ends), 1 straight line.
CHASMS = {}                           -- {x0, x1, depth, kind}: no ground between x0 and x1 (river, gap, jump)
WIRES = {}                            -- {x0, y0, x1, y1, sag}
DECOR = {}
HOUSES = {}                           -- {xl, xr, ridge x, ridge y, base y}: a house whose roof is the slope
VILLAGES = {}
SECTIONS = {}

VILLAGE_EVERY = 37500
-- Per land. wire, chasm (river), roofs: chance per hill. jump: hills between big jumps (0: none). size: hill size.
LANDS = {
  {name = "Meadow", hint = "", wire = 0, chasm = 0, roofs = 0, jump = 0, size = 0.85},
  {name = "Fir wood", hint = "land on the wires", wire = 0.35, chasm = 0, roofs = 0, jump = 24, size = 1.0},
  {name = "Roofs", hint = "ride down the roofs", wire = 0.2, chasm = 0, roofs = 0.1, jump = 24, size = 1.0},
  {name = "Frozen river", hint = "glide over the river", wire = 0.15, chasm = 0.25, roofs = 0.03, jump = 20, size = 1.1},
  {name = "High pass", hint = "keep the wings open", wire = 0.15, chasm = 0.2, roofs = 0.03, jump = 12, size = 1.35},
  {name = "Night ridge", hint = "the last land", wire = 0.25, chasm = 0.2, roofs = 0.04, jump = 12, size = 1.55},
}
LAND_FROM = {0, 50000, 85000, 115000, 145000, 170000}
function land_at(x)
  local l = 1
  for i = 2, #LAND_FROM do if x >= LAND_FROM[i] then l = i end end
  return l
end
function villages_before(x)
  local n = 0
  for _, v in ipairs(VILLAGES) do if x >= v then n += 1 end end
  return n
end

local MAX_SLOPE = 1.05
local DESCENT_K = 70
local RISE_PER_DROP = 2.2             -- Maximum height of a crest as a multiple of the drop of the descent before the crest.
local gx, gy, rng, next_village, hills_to_jump, last_drop = 0, 0, 1, 0, 0, 100
function village_ahead(x)
  for _, v in ipairs(VILLAGES) do if v > x then return v end end
  return next_village
end


local function rand()
  -- A separate generator (xorshift32) leaves the sequence of rnd to the game.
  rng = rng ~ (rng << 13) rng = rng ~ (rng >>> 17) rng = rng ~ (rng << 5)
  return (rng & 0xffffff) / 16777216
end
local function rr(a, b) return a + (b - a) * rand() end

local function point(x, y) TX[#TX + 1] = x TY[#TY + 1] = y TK[#TK + 1] = 0 gx, gy = x, y end
local function straight() TK[#TK] = 1 end

local function hill(wu, rise, wd, drop)
  drop = math.max(drop, 0.35 * rise)
  wu = math.max(wu, math.pi / 2 * rise / MAX_SLOPE)
  wd = math.max(wd, math.pi / 2 * math.abs(drop) / MAX_SLOPE)
  point(gx + wu, gy - rise)
  point(gx + wd, gy + drop)
  last_drop = drop
end

local function grow(d) return 1 + math.min(0.6, d / 250000) end
local function pull() return -gy * 0.35 end

-- The descent is as wide as the crow's flight over it, so the player can steer the landing.
local function shape(land, sc)
  local r = math.max(60 * sc, math.min(rr(95, 170) * sc + 0.5 * math.max(gy, 0), RISE_PER_DROP * last_drop))
  return rr(1, 1.45) * 330 * sc, r
end
local function descent_width(d) return rr(1, 1.45) * DESCENT_K * math.sqrt(d) end

local function firs(x0, x1, density)
  local x = x0 + rr(40, 200)
  while x < x1 do
    if rand() < density then
      for i = 0, math.floor(rr(0, 3.99)) do
        local fx = x + i * rr(26, 40)
        if fx < x1 and not chasm_at(fx) and not on_roof(fx) then DECOR[#DECOR + 1] = {"fir", fx, rr(0.7, 1.4), ground(fx)} end
      end
    end
    x += rr(260, 700)
  end
end

local function wire(land)
  if rand() >= land.wire then return end
  local n2 = #TX - 1
  local a, v, b = TX[n2 - 2], TX[n2 - 1], TX[n2]
  if n2 > 3 and TK[n2 - 2] == 0 and not chasm_at(a + 1) and not chasm_at(v) then
    local xa, xb = a + (v - a) * 0.4, b - (b - v) * 0.4
    local ya = TY[n2 - 2] + (TY[n2] - TY[n2 - 2]) * (xa - a) / (b - a) + 14
    local yb = TY[n2 - 2] + (TY[n2] - TY[n2 - 2]) * (xb - a) / (b - a) + 14
    if ground(xa) - ya > 10 and ground(xb) - yb > 10 then WIRES[#WIRES + 1] = {xa, ya, xb, yb, 0.03} end
  end
end

local function fall_over(w, vx, vy)
  local x, y = 0, 0
  while x < w do
    vy += vy > 0 and 0.072 or 0.1
    x += vx y += vy
  end
  return y * 1.15 + 20
end

local function river_hill(wu, r, d, sc)
  point(gx + math.max(wu, math.pi / 2 * r / MAX_SLOPE), gy - r)
  local w = rr(110, 170) * math.min(sc, 1.15)
  local bank = fall_over(w, 3.5, 0)
  CHASMS[#CHASMS + 1] = {gx + 20, gx + w, bank + 120, "river"}
  point(gx + w, gy + bank)
  point(gx + descent_width(d), gy + d)
  last_drop = d
end

-- Each ridge is low enough below the previous eave for a lid at the slowest speed to cross the gap.
local function roof_descent(wd, d, n, sc)
  local cx, cy = gx, gy
  local function f(x) return cy + d * (1 - math.cos(math.pi * (x - cx) / wd)) / 2 end
  local pitch = 0.86 * wd / n
  local x = cx + 0.14 * wd
  point(x, f(x))
  for i = 1, n do
    local rx, ry = gx, gy
    local w = i < n and 0.68 * pitch * rr(0.9, 1.1) or cx + wd - rx
    straight()
    point(rx + w, math.max(ry + 10, f(rx + w)))
    HOUSES[#HOUSES + 1] = {rx - w, rx + w, rx, ry, gy}
    if i < n then
      local gap = math.min(pitch - w, 80 * sc)
      CHASMS[#CHASMS + 1] = {gx + 1, gx + gap, 90 * sc, "gap"}
      point(gx + gap, math.max(f(gx + gap), gy + 0.0414 * (gap / 3.2) ^ 2 + 12))
    end
  end
  last_drop = gy - cy
end

local function roof_hill(land, sc)
  local wu, r = shape(land, sc)
  local d = math.max(r + pull(), 0.35 * r)
  local wd = descent_width(d)
  point(gx + math.max(wu, math.pi / 2 * r / MAX_SLOPE), gy - r)
  roof_descent(wd, math.max(d, 0.25 * wd), math.floor(wd * 0.86 / (215 * sc) + 0.5), sc)
end

local function village(sc, L)
  SECTIONS[#SECTIONS + 1] = {gx, "roofs", 0}
  for _ = 1, rand() < 0.5 and 1 or 2 do roof_hill(LANDS[L], sc) end
end

local function hills(n, sc, L)
  local land = LANDS[L]
  local x0 = gx
  SECTIONS[#SECTIONS + 1] = {x0, "hills", L}
  for i = 1, n do
    if i > 1 and rand() < land.roofs then
      roof_hill(land, sc)
    else
      local wu, r = shape(land, sc)
      local d = math.max(r + pull(), 0.35 * r)
      if i > 1 and rand() < land.chasm then
        river_hill(wu, r, d, sc)
      else
        hill(wu, r, descent_width(d), d)
        wire(land)
      end
    end
  end
  hills_to_jump -= n
  firs(x0, gx, 0.45)
end

local function big_jump(sc)
  SECTIONS[#SECTIONS + 1] = {gx, "jump", 0}
  hill(600 * sc, 240 * sc, 950 * sc, 400 * sc)
  straight()
  point(gx + 300 * sc, gy - 250 * sc)
  local cx, cy = gx, gy
  local w = rr(220, 300) * math.min(sc, 1.4)
  local rim = fall_over(w, 3.5 / math.sqrt(1 + 0.83 ^ 2), -3.5 * 0.83 / math.sqrt(1 + 0.83 ^ 2))
  CHASMS[#CHASMS + 1] = {cx + 30, cx + w, rim + 150, "jump"}
  point(cx + w, cy + rim)
  point(gx + 1500 * sc, gy + 340 * sc + pull())
  last_drop = 340 * sc
  hills_to_jump = LANDS[land_at(gx)].jump
  firs(cx + w, gx, 0.5)
end

function terrain_reset(seed)
  TX, TY, TK, CHASMS, WIRES, DECOR, HOUSES, VILLAGES, SECTIONS = {}, {}, {}, {}, {}, {}, {}, {}, {}
  SEG.i = 1
  rng = seed * 2654435 + 1
  gx, gy, last_drop = -2000, 0, 100
  next_village = VILLAGE_EVERY
  point(-2000, 0)
  point(0, 0)
  hills_to_jump = 0
  hills(4, 0.85, 1)
  hills_to_jump = LANDS[1].jump
end

function terrain_extend(to)
  while gx < to do
    local L = land_at(gx)
    local land = LANDS[L]
    local sc = land.size * grow(gx)
    if gx >= next_village then
      VILLAGES[#VILLAGES + 1] = gx
      next_village = gx + VILLAGE_EVERY * (1 + 0.1 * #VILLAGES)
      hills(1, sc, L)
      village(sc, L)
      hills(1, sc, L)
    elseif land.jump > 0 and hills_to_jump <= 0 then
      hills(2, sc, L)
      big_jump(sc)
    else
      hills(math.floor(rr(3, 6.99)), sc, L)
    end
  end
end

SEG = {i = 1}
function find_seg(x)
  local seg = SEG.i
  if x < TX[seg] then
    local lo, hi = 1, seg
    while lo < hi - 1 do local m = (lo + hi) // 2 if TX[m] <= x then lo = m else hi = m end end
    seg = lo
  end
  while seg < #TX - 1 and TX[seg + 1] <= x do seg += 1 end
  SEG.i = seg
  return seg
end
function chasm_at(x)
  for i = #CHASMS, 1, -1 do
    local c = CHASMS[i]
    if x >= c[1] and x <= c[2] then return c end
    if c[2] < x - 4000 then break end
  end
end
function ground(x)
  local i = find_seg(x)
  local x0, x1, y0, y1 = TX[i], TX[i + 1], TY[i], TY[i + 1]
  local u = (x - x0) / (x1 - x0)
  if TK[i] == 1 then return y0 + (y1 - y0) * u end
  return y0 + (y1 - y0) * (1 - math.cos(math.pi * u)) / 2
end
function ground_slope(x)
  local i = find_seg(x)
  local x0, x1, y0, y1 = TX[i], TX[i + 1], TY[i], TY[i + 1]
  if TK[i] == 1 then return (y1 - y0) / (x1 - x0) end
  local u = (x - x0) / (x1 - x0)
  return (y1 - y0) * math.pi / 2 * math.sin(math.pi * u) / (x1 - x0)
end
function on_roof(x) return TK[find_seg(x)] == 1 end
function section_kind(x)
  for i = #SECTIONS, 1, -1 do if SECTIONS[i][1] <= x then return SECTIONS[i][2] end end
  return "?"
end
function terrain_check()
  local climbs, rims = 0, 0
  for i = 2, #TY - 1 do
    if TY[i] < TY[i - 1] - 1 and TY[i + 1] < TY[i] - 1 and not chasm_at(TX[i] - 1) then climbs += 1 end
  end
  for _, c in ipairs(CHASMS) do
    if c[4] ~= "gap" then
      local j = find_seg(c[2] + 1)
      if TY[j + 1] < TY[j] then rims += 1 end
    end
  end
  return climbs, rims, #CHASMS
end
