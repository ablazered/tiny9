E.fp = E.fp or {
  get = function(v) local n = flr(v * 256 + 0.5) return (n >> 8) & 0xFF, n & 0xFF end,
  make = function(w, s) return (w >= 128 and w - 256 or w) + s / 256 end,
}
local fp = E.fp

local SOLID = {[1] = true, [3] = true, [5] = true, [6] = true, [7] = true}

E.vert_coll = E.vert_coll or function(e, t01, t02)
  local down = flr(e.yv) < 0
  local py, px = flr(e.y), flr(e.x)
  local probe = down and py + t02 or py - t02
  local hit = (SOLID[E.tile(px + t01, probe)] or SOLID[E.tile(px - t01, probe)])
  if not hit then return 0 end
  e.y = down and py - probe % 16 or py + 16 - probe % 16
  if e.flags & 4 ~= 0 then e.yv = -0.25 end
  return 1
end

E.horiz_coll = E.horiz_coll or function(e, t01, t02)
  local right = e.flags & 0x40 ~= 0
  local probe = flr(e.x) + (right and t01 + 1 or -t01 - 1)
  if SOLID[E.tile(probe, flr(e.y))] then
    e.x = right and e.x - probe % 16 or e.x + 16 - probe % 16
  end
  return E.vert_coll(e, t01, t02)
end

local function div16(lo, hi, dlo, dhi)
  local q, rem = 0, 0
  if (lo | hi | dlo | dhi) == 0 then return 0 end
  for _ = 1, 16 do
    local c1 = (q >> 7) & 1;   q = (q << 1) & 0xFF
    local c2 = (lo >> 7) & 1;  lo = ((lo << 1) | c1) & 0xFF
    local c3 = (hi >> 7) & 1;  hi = ((hi << 1) | c2) & 0xFF
    rem = ((rem << 1) | c3) & 0xFF
    local d = hi - dlo
    local r = rem - dhi - (d < 0 and 1 or 0)
    if r >= 0 then rem, q = r, (q + 1) & 0xFF end
  end
  return (lo << 8) | q
end

E.calc_vel = E.calc_vel or function(e, spd)
  local dx = flr(E.px) - flr(e.x)
  local right = dx >= 0
  if not right then dx = -dx end
  e.flags = (e.flags & 0xBF) | (right and 0x40 or 0)
  local dy = flr(E.py) - flr(e.y)
  local below = dy >= 0
  if not below then dy = -dy end
  dx, dy = dx & 0xFF, dy & 0xFF
  local xr, yr
  if dy < dx then
    xr = spd
    local q = div16(0, dx, spd & 0xFF, spd >> 8)
    yr = div16(0, dy, q & 0xFF, q >> 8)
  else
    yr = spd
    local q = div16(0, dy, spd & 0xFF, spd >> 8)
    xr = div16(0, dx, q & 0xFF, q >> 8)
  end
  if below then yr = (1 - yr) & 0xFFFF end
  e.xv = fp.make(xr >> 8, xr & 0xFF)
  e.yv = fp.make(yr >> 8, yr & 0xFF)
end

E.find_scan = E.find_scan or function(t, y)
  while y >= 0 do
    local o = E.ent[16 + y]
    if o and o.type == t and o.flags & 0x80 ~= 0 then return y end
    y = y - 1
  end
end

E.find_count = E.find_count or function(t, n)
  local y = 15
  while true do
    local f = E.find_scan(t, y)
    if not f then return false end
    n = n - 1
    if n == 0 then return true end
    y = f - 1
    if y == 0 then return true end
  end
end

E.seed = E.seed or 0x4D
E.rng_get = E.rng_get or function()
  local f = (E.frame or 0)
  if E.rng_f ~= f then
    E.rng_f = f
    E.seed = ((((flr(E.px * 256) & 0xFF) ~ E.seed) + f) >> 1) & 0xFF
  end
  return E.seed
end
E.rng_set = E.rng_set or function(v) E.seed = v & 0xFF end

E.spawn_child = E.spawn_child or function(t, e, slot)
  local i, c = E.spawn(t, e.x, e.y, slot)
  if c then c.parent = 0 end
  return i, c
end

E.kill = E.kill or function(slot)
  local o = E.ent[slot]
  E.ent[slot] = nil
  if o and o.rec then o.rec.armed = false end
end

local function apply_hit(e)
  local hurt = false
  local old = E.hurt
  E.hurt = function(d, o) hurt = true old(d, o) end
  local dead = E.apply(e)
  E.hurt = old
  return dead, hurt
end

local BATTON_TIMER = {0x3E, 0x9C}
E.AI[0x16] = function(e)
  local s = e.state
  if s == 0 then
    local seed = E.rng_get() ~ 1
    E.rng_set(seed)
    e.state = BATTON_TIMER[(seed & 1) + 1]
    e.flags = 0x8B
    E.apply_alt(e)
  elseif s == 1 then
    e.flags = e.flags & 0xF7
    if e.anim == 8 then
      e.anim = 5
      E.calc_vel(e, 0x0083)
    end
    local _, hurt = apply_hit(e)
    if hurt then
      e.xv = 0
      e.yv = 2
      e.state = 0xFF
    end
  elseif s == 0xFF then
    if e.anim == 8 then e.anim = 5 end
    if E.vert_coll(e, 4, 8) ~= 0 then
      e.yv = 0
      e.flags = 0x8B
      e.state = 0x3E
    end
    E.apply(e)
  else
    e.state = s - 1
    e.anim, e.frame = 0, 0
    E.apply_alt(e)
  end
end

E.AI[0x18] = E.AI[0x18] or function(e) E.apply(e) end

-- Robbit: parent holds the phase (0: wait, 1: hop, 2 to 4: fire an aimed shot every 62 frames). state holds the timer.
local ROBBIT_ANIM = {[0] = 0, 2, 0, 0, 0}
E.AI[0x17] = function(e, slot)
  local yv0 = flr(e.yv)
  local ground = E.horiz_coll(e, 0x0C, 0x10)
  local skip = false
  if e.parent == 0 then
    if e.state ~= 0 then
      skip = true
    else
      local w = fp.get(e.xv)
      e.xv = fp.make(w, 0xC0)
      e.yv = 4 + 0xC0 / 256
      yv0 = 4
      E.face_player(e)
      e.parent = 1
      e.anim = 1
    end
  end
  if not skip then
    if e.parent == 1 then
      if yv0 < 0 and ground ~= 0 then
        e.xv = fp.make(fp.get(e.xv), 0)
        e.parent = 2
        e.state = 0x3E
        e.anim = 3
      end
    elseif e.state == 0 then
      E.face_player(e)
      local _, c = E.spawn_child(0x18, e, slot)
      if c then E.calc_vel(c, 0x020C) end
      e.state = 0x3E
      e.parent = e.parent + 1
      if e.parent == 5 then e.parent = 0 end
    end
  end
  e.state = (e.state - 1) & 0xFF
  if e.anim == ROBBIT_ANIM[e.parent] then e.frame = 0 end
  E.apply(e)
end
