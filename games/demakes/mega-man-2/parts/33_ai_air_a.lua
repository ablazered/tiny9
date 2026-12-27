E.air = {}
local air = E.air
E.pal = E.pal or {ram = {}, anim = {}}

function air.sub(v) return flr(v * 256) & 255 end
function air.whole(v) return flr(v) end
function air.s8(b) return b >= 128 and b - 256 or b end
function air.setsub(v, s) return flr(v) + s / 256 end

local lastpx, lastdir = nil, 0x40
function air.player_flags()
  if E.pflags then return E.pflags end
  if lastpx and E.px ~= lastpx then lastdir = E.px > lastpx and 0x40 or 0 end
  lastpx = E.px
  return lastdir
end

local function find(t, y)
  for k = y, 0, -1 do
    local s = E.ent[k + 16]
    if s and s.type == t and s.flags & 0x80 ~= 0 then return k end
  end
end
air.find = find

function air.count_check(t, n)
  local y = 15
  while true do
    local f = find(t, y)
    if not f then return false end
    n = (n - 1) & 255
    if n == 0 then return true end
    y = f - 1
    if y == 0 then return true end
    if y < 0 then return false end
  end
end

air.exact_div = false
local function div16(a, b, c, d)
  if (a | b | c | d) == 0 then return 0, 0 end
  local r, q = 0, 0
  for _ = 1, 16 do
    local carry = q >> 7
    q = (q << 1) & 255
    local c0 = a >> 7
    a = ((a << 1) | carry) & 255
    local c1 = b >> 7
    b = ((b << 1) | c0) & 255
    r = ((r << 1) | c1) & 255
    local lo = b - c
    local hi = r - d - (lo < 0 and 1 or 0)
    if hi >= 0 then
      if air.exact_div then b = lo & 255 end
      r = hi & 255 q = q | 1
    end
  end
  return q, a
end

function air.calc(e, lo, hi)
  local dx = flr(E.px) - flr(e.x)
  local fb = 0x40
  if dx < 0 then dx = -dx fb = 0 end
  dx = dx & 255
  e.flags = (e.flags & 0xBF) | fb
  local dy = flr(E.py) - flr(e.y)
  local below = dy >= 0
  if dy < 0 then dy = -dy end
  dy = dy & 255
  local ylo, yhi
  if dy < dx then
    e.xv = hi + lo / 256
    local ql, qh = div16(0, dx, lo, hi)
    ylo, yhi = div16(0, dy, ql, qh)
  else
    ylo, yhi = lo, hi
    local ql, qh = div16(0, dy, lo, hi)
    local xl, xh = div16(0, dx, ql, qh)
    e.xv = xh + xl / 256
  end
  local v = yhi * 256 + ylo
  if below then v = (65536 - v + 1) & 0xFFFF end
  if v >= 32768 then v = v - 65536 end
  e.yv = v / 256
end
E.calc_entity_velocity = E.calc_entity_velocity or air.calc

E.AI[0x36] = function(e)
  if flr(E.px) < flr(e.x) then E.wind = -0xA3 / 256 end
  E.apply_alt(e)
end

local PIPI_FLAGS = {[0] = 0x83, 0xC3}
local PIPI_DX = {[0] = 248, 8}
E.AI[0x37] = function(e, slot)
  if air.sub(e.xv) == 0 then
    local y = 15
    while true do
      local f = find(0x37, y)
      if not f then break end
      if air.sub(E.ent[f + 16].xv) ~= 0 then E.free(slot) return end
      y = f - 1
      if y <= 0 then break end
    end
    e.xv = air.setsub(e.xv, 1)
  end
  e.x = E.px
  if e.state == 0 then
    e.state = 0xBB
    if not air.count_check(0x38, 1) and not air.count_check(0x3C, 2) then
      local _, c = E.spawn(0x38, e.x, e.y, slot)
      if c then
        c.parent = 0
        local d = air.player_flags() & 0x40 ~= 0 and 0 or 1
        c.flags = PIPI_FLAGS[d]
        c.x = E.win + PIPI_DX[d]
      end
    end
  end
  e.state = (e.state - 1) & 255
end

E.AI[0x38] = function(e, slot)
  if e.parent == 0 then
    local i, egg = E.spawn(0x3A, e.x, e.y, slot)
    if not egg then E.free(slot) return end
    egg.parent = slot
    e.parent = i - 15
  end
  local egg = E.ent[e.parent + 15]
  if e.state == 0 then
    local fl = e.flags
    local dx = E.face_player(e)
    e.flags = fl
    if egg then egg.y, egg.x = e.y + 0x10, e.x end
    if dx >= 0x30 then
      if e.anim == 2 then e.anim = 0 end
      goto physics
    end
    if egg then egg.flags = 0x87 end
    e.state = e.state + 1
    e.anim, e.frame = 2, 2
  end
  if e.anim == 3 then e.frame = 0 end
  ::physics::
  if E.apply(e) then
    if E.ent[e.parent + 15] then E.free(e.parent + 15) end
  end
end

E.AI[0x39] = function(e, slot)
  local y = 15
  while y >= 0 do
    local f = find(0x37, y)
    if not f then break end
    local s = E.ent[f + 16]
    if s.rec then s.rec.armed = false end
    E.free(f + 16)
    y = f - 1
  end
  if e.rec then e.rec.armed = false end
  E.free(slot)
end

local SOLID = {[1] = true, [3] = true, [5] = true, [6] = true, [7] = true}
function air.vert_tile(e, ox, oy)
  local up = e.yv >= 0
  local py = flr(up and e.y - oy or e.y + oy)
  if not (SOLID[E.tile(e.x + ox, py)] or SOLID[E.tile(e.x - ox, py)]) then return 0 end
  if up then e.y = flr(e.y) + ((py & 15) ~ 15) + 1 else e.y = flr(e.y) - (py & 15) end
  if e.flags & 4 ~= 0 then e.yv = -0.25 end
  return 1
end

local EGG_F  = {[0] = 0xC3, 0xC3, 0xC3, 0xC3, 0xC3, 0x83, 0x83, 0x83}
local EGG_YS = {[0] = 0x96, 0x7B, 0x1E, 0x6A, 0xF0, 0x00, 0xE6, 0x9E}
local EGG_YH = {[0] = 0xFE, 0x00, 0x01, 0x01, 0x01, 0x02, 0x01, 0x00}
local EGG_XS = {[0] = 0x6A, 0xF0, 0xA8, 0x6A, 0x7B, 0x00, 0x9E, 0xE6}
local EGG_XH = {[0] = 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x01}
local EGG_T  = {[0] = 0x0B, 0x21, 0x1C, 0x0B, 0x21, 0x10, 0x19, 0x19}
local function hatch(e, slot)
  local last
  for _ = 1, 2 do
    local _, c = E.spawn(0x3B, e.x, e.y, slot)
    if c then c.parent = 0 last = c end
  end
  if last then last.flags = 0xC4 end
  for t = 7, 0, -1 do
    local _, c = E.spawn(0x3C, e.x, e.y, slot)
    if not c then break end
    c.parent = 0
    c.flags = EGG_F[t]
    c.yv = air.s8(EGG_YH[t]) + EGG_YS[t] / 256
    c.xv = EGG_XH[t] + EGG_XS[t] / 256
    c.state = EGG_T[t]
  end
  E.free(slot)
end

local RX, RY
E.AI[0x3A] = function(e, slot)
  if e.flags & 4 == 0 then E.apply_alt(e) return end
  if air.vert_tile(e, 7, 7) ~= 0 then hatch(e, slot) return end
  local hit = false
  if e.flags & 1 ~= 0 then
    RX = RX or data("hb_range_x")
    RY = RY or data("hb_range_y")
    hit = abs(E.px - e.x) < RX:byte(e.hb + 1) and abs(E.py - e.y) < RY:byte(e.hb + 1)
  end
  E.apply(e)
  if hit then hatch(e, slot) end
end

E.AI[0x3C] = function(e)
  if e.parent == 0 then
    e.state = (e.state - 1) & 255
    if e.state == 0 then
      air.calc(e, 0x47, 0x01)
      e.parent = e.parent + 1
    end
  end
  E.apply(e)
end
