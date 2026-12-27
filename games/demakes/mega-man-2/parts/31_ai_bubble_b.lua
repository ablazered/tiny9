local B = E.bub
local flr = flr

E.AI[0x0A] = function(e, slot)
  B.hb0(e)
  local t2
  if e.state == 0 then
    t2 = 0x0C
    if e.anim >= 2 then e.anim = 0 end
    if e.hp ~= 0x14 then
      local c = B.spawn_child(0x0B, e.x, e.y, slot)
      if c then c.flags = (c.flags | 4) ~ 0x40 end
      e.y = e.y + 8
      e.xv = 1 + 0x47 / 256
      e.hb = 3
      e.anim = 3
      e.state = e.state + 1
    end
  else
    t2 = 4
    if e.anim >= 5 then e.anim = 3 end
  end
  local sx = flr(e.x) + (e.flags & 0x40 ~= 0 and 0x0C or -0x0C)
  local sy = flr(e.y)
  if E.tile(sx, sy) & 1 ~= 0 or E.tile(sx, sy + t2) & 1 == 0 then e.flags = e.flags ~ 0x40 end
  E.apply(e)
end

local function physics_only(e) B.hb0(e) E.apply(e) end
E.AI[0x0B] = physics_only
E.AI[0x0E] = physics_only

local KEROG_X_SUB = {0x15, 0x8D, 0xA2}
local KEROG_X_HI = {0x04, 0x02, 0x01}
E.AI[0x0C] = function(e, slot)
  B.hb0(e)
  local function phys() E.face_player(e) return E.apply_alt(e) end
  if e.anim < 9 then
    if B.count_ok(0x0D, 1) then
      e.anim, e.frame = 9, 0
      phys()
      return phys()
    end
  elseif e.anim == 0x0A and e.frame == 0 then
    for i = 3, 1, -1 do
      local c = B.spawn_child(0x0D, e.x, e.y, slot)
      if not c then break end
      c.xv = KEROG_X_HI[i] + KEROG_X_SUB[i] / 256
    end
  else
    return phys()
  end
  if e.anim == 8 then e.anim = 0 end
  return phys()
end

E.AI[0x0D] = function(e)
  B.hb0(e)
  e.frame = 0
  local t0 = B.horiz(e, 3, 4)
  if e.parent == 0 then
    if t0 ~= 0 then
      e.state = 0x3E
      e.anim = e.anim + 1
      e.xv = 0
      e.parent = 1
    end
  else
    e.state = (e.state - 1) & 0xFF
    if e.state == 0 then
      e.anim = e.anim - 1
      e.parent = 0
      E.face_player(e)
      e.xv = 1 + 0xE6 / 256
      e.yv = 4 + (e.yv - flr(e.yv))
    end
  end
  E.apply(e)
end

E.AI[0x10] = function(e)
  B.hb0(e)
  if e.state == 0 then e.anim, e.state = 1, 0x70 end
  if e.anim >= 4 then e.frame = 0 end
  e.state = e.state - 1
  E.apply_alt(e)
end
E.AI[0x11] = function(e, slot)
  B.palette(2)
  B.kill(e, slot)
end

local FISH_TIMER = {0x1F, 0x2E, 0x7D}
E.AI[0x71] = function(e)
  B.hb0(e)
  local dx = E.face_player(e)
  local function alt() return E.apply_alt(e) end
  if e.state == 0 then
    if dx < 0x38 then
      e.parent = FISH_TIMER[B.rng() % 3 + 1]
      e.state = 1
    end
    return alt()
  end
  if e.state < 2 then
    if dx >= 0x38 then
      e.state = e.state - 1
      if e.state == 0 then return alt() end
    end
    e.parent = (e.parent - 1) & 0xFF
    if e.parent ~= 0 then return alt() end
    e.yv, e.flags = 2, 0x83
    e.state = e.state + 1
  end
  local _, _, y0 = World.band()
  local ry = flr(e.y) - y0
  if e.yv < 0 then
    if ry >= 0xE0 then e.state, e.flags = 0, 0xA0 end
  elseif ry < 0x80 then
    e.yv, e.flags = -1 / 256, 0x87
  end
  return E.apply(e)
end
