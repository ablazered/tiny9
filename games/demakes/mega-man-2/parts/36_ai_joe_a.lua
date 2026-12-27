E.joe = {}
local J = E.joe

local SOLID = {[1] = true, [3] = true, [5] = true, [6] = true, [7] = true}

function J.rng() return flr(grnd(256)) end
function J.sv(w, s) return (w >= 128 and w - 256 or w) + s / 256 end
function J.hb0(e) if not e.hbi then e.hbi = true if e.hb == 0 then e.hb = e.behavior end end end

function J.child(t, e, slot)
  local i, c = E.spawn(t, e.x, e.y, slot)
  if c then c.parent = 0 c.hb = c.behavior end
  return i, c
end

function J.find(t, y)
  for k = y, 0, -1 do
    local s = E.ent[k + 16]
    if s and s.type == t and s.flags & 0x80 ~= 0 then return k end
  end
end

function J.count(t, n)
  local y = 15
  while true do
    local f = J.find(t, y)
    if not f then return false, n end
    n = (n - 1) & 255
    if n == 0 then return true, n end
    y = f - 1
    if y == 0 then return true, n end
    if y < 0 then return false, n end
  end
end

function J.div16(a, b, c, d)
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
    if hi >= 0 then r = hi & 255 q = q | 1 end
  end
  return q, a
end

function J.vert(e, t01, t02)
  local up = flr(e.yv) >= 0
  local py, x = flr(e.y), flr(e.x)
  local ty = up and py - t02 or py + t02
  if not (SOLID[E.tile(x + t01, ty)] or SOLID[E.tile(x - t01, ty)]) then return 0 end
  if up then e.y = py + ((ty & 15) ~ 15) + 1 else e.y = py - (ty & 15) end
  if e.flags & 4 ~= 0 then e.yv = -0.25 end
  return 1
end

function J.horiz(e, t01, t02)
  local right = e.flags & 0x40 ~= 0
  local probe = flr(e.x) + (right and t01 + 1 or -t01 - 1)
  if SOLID[E.tile(probe, flr(e.y))] then
    if right then e.x = e.x - (probe & 15) else e.x = e.x + ((probe & 15) ~ 15) + 1 end
  end
  return J.vert(e, t01, t02)
end

local MOLE_TYPE = {[0] = 0x49, 0x48, 0x49, 0x48, 0x49, 0x48}
local MOLE_DX = {[0] = 0x18, 0x58, 0x50, 0x20, 0x28, 0x60}
local MOLE_Y = {[0] = 0x10, 0xD0, 0x10, 0xD0, 0x10, 0xD0}
E.AI[0x47] = function(e, slot)
  if e.act == nil then e.act, e.cnt = flr(e.xv * 256) & 255, flr(e.xv) & 255 end
  if e.act == 0 then
    local y = 15
    while true do
      local f = J.find(0x47, y)
      if not f then break end
      if E.ent[f + 16].act ~= 0 then E.free(slot) return end
      y = f - 1
      if y <= 0 then break end
    end
    e.act = 1
  end
  e.x = E.px
  if e.state == 0 then
    e.state = 0x3E
    local n = 6
    local _, n1 = J.count(0x48, n)
    local carry = J.count(0x49, n1)
    if not carry then
      local t1, t2 = e.cnt * 2, 2
      local _, _, y0 = World.band()
      while true do
        local _, c = J.child(MOLE_TYPE[t1], e, slot)
        if not c then break end
        c.x = c.x + MOLE_DX[t1]
        c.y = y0 + MOLE_Y[t1]
        t1, t2 = t1 + 1, t2 - 1
        if t2 == 0 then
          e.cnt = e.cnt + 1
          if e.cnt == 3 then e.cnt = 0 end
          break
        end
      end
    end
  end
  e.state = (e.state - 1) & 255
end

local MS = {[0] = {fwd = J.sv(0x00, 0x41), rev = J.sv(0x00, 0xE5)}, [4] = {fwd = J.sv(0xFF, 0xBF), rev = J.sv(0xFF, 0x1B)}}
local function mole_shot(e, t01, probe_dy)
  J.hb0(e)
  local tile = E.tile(e.x, e.y + probe_dy)
  local v = MS[t01]
  if e.parent == 0 then
    if tile == 0 then
      e.yv = v.fwd
      e.parent = e.parent + 1
      e.state = 0x4B
    end
  else
    local reverse = e.state == 0
    if not reverse then
      e.state = e.state - 1
      reverse = e.state == 0
    end
    if reverse then e.yv = v.rev end
    if tile ~= 0 then e.yv = v.fwd end
  end
  E.apply(e)
end
E.AI[0x48] = function(e) mole_shot(e, 0, -0x0C) end
E.AI[0x49] = function(e) mole_shot(e, 4, 0x0C) end

E.AI[0x4A] = function(e, slot)
  local y = 15
  while y >= 0 do
    local f = J.find(0x47, y)
    if not f then break end
    E.free(f + 16)
    y = f - 1
  end
  E.free(slot)
end

local CF = {[0] = 0x23, 0x18, 0x30, 0xE6, 0x04, 0x0C, 0x0C, 0x00, 0xF4, 0xFF, 0x1F, 0x60, 0x18, 0xD4, 0x02, 0x00, 0x08, 0x00, 0xF8, 0xFF}
local function cannon_fire(e, slot, x)
  local tb = ((J.rng() & CF[x]) + CF[1 + x]) & 255
  local q0E, q0F = J.div16(0, tb, 0, CF[2 + x])
  E.snd(0x25)
  local _, c = J.child(0x4D, e, slot)
  if not c then return end
  c.yv = J.sv(CF[4 + x], CF[3 + x])
  c.xv = J.sv(q0F, q0E)
  c.y = c.y - CF[5 + x]
  if c.flags & 0x40 == 0 then x = x + 2 end
  local off = CF[6 + x] + CF[7 + x] * 256
  if off >= 32768 then off = off - 65536 end
  c.x = c.x + off
end

E.AI[0x4B] = function(e, slot)
  J.hb0(e)
  if e.cnt == nil then e.cnt = flr(e.xv * 256) & 255 end
  if e.parent ~= 0 then
    if e.anim == 5 then
      e.frame = 0
      if e.state == 0 then
        cannon_fire(e, slot, 0)
        e.cnt = (e.cnt - 1) & 255
        if e.cnt == 0 then
          e.parent = e.parent - 1
          return E.apply_alt(e)
        end
        e.state = 0x1F
      end
      e.state = (e.state - 1) & 255
    end
    return E.apply_alt(e)
  end
  if e.anim ~= 0 then return E.apply_alt(e) end
  e.frame = 0
  if e.state == 0 then
    cannon_fire(e, slot, 0x0A)
    e.cnt = (e.cnt + 1) & 255
    if e.cnt == 6 then
      e.parent = e.parent + 1
      return E.apply_alt(e)
    end
    e.state = 0x1F
  end
  e.state = (e.state - 1) & 255
  E.apply_alt(e)
end
E.AI[0x4C] = E.AI[0x4B]