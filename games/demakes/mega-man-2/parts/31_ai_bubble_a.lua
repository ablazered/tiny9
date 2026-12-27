E.bub = {}
local B = E.bub
local flr = flr

function B.rng() return flr(grnd(256)) end

function B.hb0(e) if not e.hbi then e.hbi = true if e.hb == 0 then e.hb = e.behavior end end end

function B.xsub(e) return flr(e.xv * 256) & 0xFF end

E.pal_request = nil
function B.palette(y) E.pal_request = y end

function B.kill(e, slot)
  if e.rec then e.rec.armed = false end
  E.free(slot)
end

local function scan(t, y)
  while y >= 0 do
    local o = E.ent[0x1F - y]
    if o and o.type == t and o.flags & 0x80 ~= 0 then return y, o end
    y = y - 1
  end
end
B.scan = scan

local function count_ok(t, count)
  local y = 0x0F
  while true do
    local f = scan(t, y)
    if not f then return true end
    count = count - 1
    if count == 0 then return false end
    y = f - 1
    if y == 0 then return false end
  end
end
B.count_ok = count_ok

local function coll_scan(e, slot, t)
  local y = 0x0F
  while true do
    local f, o = scan(t, y)
    if not f then break end
    if B.xsub(o) ~= 0 then B.kill(e, slot) return true end
    y = f - 1
    if y == 0 then break end
  end
  e.xv = flr(e.xv) + 1 / 256
  return false
end

function B.calc_vel(e, base)
  E.calc_entity_velocity(e, base & 255, base >> 8)
end

local SOLID = {[0] = 0, 1, 0, 1, 0, 1, 1, 1, 1}
local function solid(x, y) return SOLID[E.tile(x, y)] end
function B.vert(e, dx, dy)
  local up = e.yv >= 0
  local sy = flr(e.y) + (up and -dy or dy)
  local xi = flr(e.x)
  if solid(xi + dx, sy) | solid(xi - dx, sy) == 0 then return 0 end
  if up then e.y = flr(e.y) + 16 - (sy & 15) else e.y = flr(e.y) - (sy & 15) end
  if e.flags & 4 ~= 0 then e.yv = -1 + 0xC0 / 256 end
  return 1
end
function B.horiz(e, dx, dy)
  local right = e.flags & 0x40 ~= 0
  local sx = flr(e.x) + (right and dx + 1 or -dx - 1)
  if solid(sx, flr(e.y)) ~= 0 then
    if right then e.x = e.x - (sx & 15) else e.x = e.x + 16 - (sx & 15) end
  end
  return B.vert(e, dx, dy)
end

local function spawn_child(t, x, y, slot)
  local _, c = E.spawn(t, x, y, slot)
  if c then c.parent = 0 end
  return c
end
B.spawn_child = spawn_child

local SHRINK_DELAY = {0x19, 0x4A}
local function shrink(e)
  B.hb0(e)
  if e.state == 0 then
    e.frame = 0
    if e.parent ~= 0 then
      e.anim, e.parent = 0, 0
      e.state = SHRINK_DELAY[(B.rng() & 1) + 1]
      e.xv = 0
      e.yv = -1 + 0x3C / 256
    else
      e.parent, e.state, e.anim = 1, 0x14, 5
      if B.rng() & 3 ~= 0 then
        B.calc_vel(e, 0x020C)
      else
        E.face_player(e)
        e.xv, e.yv = 1 + 0xE3 / 256, 0xC7 / 256
      end
    end
  end
  e.state = e.state - 1
  if e.anim >= 4 then
    if e.anim == 4 then e.anim = 0 elseif e.anim == 7 then e.frame = 0 end
  end
  E.apply(e)
end
E.AI[0] = shrink
E.AI[1] = shrink

E.AI[2] = function(e, slot)
  B.hb0(e)
  if e.state == 0 then
    local count, y, create = 2, 0x0F, false
    while true do
      local f = scan(1, y)
      if not f then create = true break end
      count = count - 1
      if count == 0 then break end
      y = f - 1
      if y <= 0 then create = true break end
    end
    if create then spawn_child(1, e.x, e.y, slot) e.state = 0x31 else e.state = 0x62 end
  end
  e.state = e.state - 1
  E.apply_alt(e)
end

local function follower(e, slot, self_t, child_t, count, offs, timer, pal)
  B.hb0(e)
  if B.xsub(e) == 0 and coll_scan(e, slot, self_t) then return end
  e.x = flr(E.px) + (e.x - flr(e.x))
  if e.state == 0 then
    if count_ok(child_t, count) then
      local c = spawn_child(child_t, e.x, e.y, slot)
      if c then
        c.x = c.x + offs[(e.parent & 1) + 1]
        e.parent = (e.parent + 1) & 0xFF
      end
    end
    e.state = timer
  end
  e.state = e.state - 1
  if pal then B.palette(pal) end
end
E.AI[3] = function(e, slot) follower(e, slot, 3, 4, 3, {0x50, -56}, 0x4B, 0x17) end
E.AI[7] = function(e, slot) follower(e, slot, 7, 8, 2, {0x30, -0x20}, 0x5D) end

local M445_X = {0x17, 0x5E, 0xAD, 0xE3, 0xE3, 0xAD, 0x5E, 0x17}
local M445_Y = {0xF5, 0xE3, 0xAD, 0x5E, 0x5E, 0xAD, 0xE3, 0xF5}
E.AI[4] = function(e)
  B.hb0(e)
  if B.xsub(e) == 0 then
    local d = (flr(E.py) - flr(e.y)) & 0xFF
    if d < 3 or d >= 0xFE then E.face_player(e) else return E.apply(e) end
  end
  if e.state == 0 then
    e.state = 0x0B
    local p = e.parent
    local i = (p & 7) + 1
    e.xv = M445_X[i] / 256
    e.yv = (p >= 4 and p < 0x0C) and -M445_Y[i] / 256 or M445_Y[i] / 256
    e.parent = (p + 1) & 0x0F
  end
  e.state = e.state - 1
  E.apply(e)
end

local function destroy_all(e, slot, t)
  for i = 16, 31 do
    local o = E.ent[i]
    if o and o.type == t and o.flags & 0x80 ~= 0 then B.kill(o, i) end
  end
  B.kill(e, slot)
end
E.AI[5] = function(e, slot) destroy_all(e, slot, 3) end
E.AI[9] = function(e, slot) destroy_all(e, slot, 7) end

E.AI[8] = function(e)
  B.hb0(e)
  local t0 = B.vert(e, 0x0B, 8)
  local st = e.state
  if st == 0 then
    if t0 ~= 0 then
      e.state = 1
      e.yv = 3 + 0x76 / 256
      e.flags = e.flags | 4
      E.face_player(e)
    end
  elseif st == 3 then
    if t0 == 0 then e.state, e.xv, e.flags = 0, 0, e.flags | 4 end
  elseif t0 ~= 0 then
    if st == 2 then
      e.yv = -1 + 0xC0 / 256
      e.xv = 0xA3 / 256
      e.state = 3
      e.flags = e.flags & 0xFB
    else
      e.yv = 2
      e.state = st + 1
    end
  end
  E.apply(e)
end
