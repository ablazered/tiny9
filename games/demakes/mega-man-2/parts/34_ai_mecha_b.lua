-- Mecha enemy AI, part b. E.dark = {step, pal = 12 bytes (1-based), black} is nil until a step runs. Blackout types count steps in xvs.
local M = E.mecha
local ai, spawn, pack = M.ai, M.spawn, M.pack

local CHANGKEY_TIMER = {0x12, 0x1F, 0x1F, 0x3D}
local PAL = {
  0x0F, 0x2C, 0x10, 0x1C, 0x0F, 0x37, 0x27, 0x07, 0x0F, 0x28, 0x16, 0x07,
  0x0F, 0x1C, 0x00, 0x0C, 0x0F, 0x37, 0x27, 0x08, 0x0F, 0x17, 0x06, 0x08,
  0x0F, 0x0C, 0x0C, 0x0F, 0x0F, 0x37, 0x27, 0x08, 0x0F, 0x07, 0x07, 0x08,
  0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F,
  0x0F, 0x16, 0x07, 0x08, 0x0F, 0x37, 0x27, 0x08, 0x0F, 0x07, 0x07, 0x08,
  0x0F, 0x26, 0x16, 0x06, 0x0F, 0x37, 0x27, 0x08, 0x0F, 0x17, 0x06, 0x08,
  0x0F, 0x36, 0x26, 0x16, 0x0F, 0x37, 0x27, 0x07, 0x0F, 0x27, 0x16, 0x07,
}

E.AI[0x21] = ai(function(e, slot)
  if e.state == 0 then
    if not M.count_check(0x22, 3) then spawn(0x22, e, slot) end
    e.state = 0xDA
  end
  e.state = e.state - 1
  E.apply_alt(e)
end)

E.AI[0x22] = ai(function(e)
  if e.state == 0 then
    M.calc_vel(e, 0x00, 0x42)
    e.state = 0x10
  end
  e.state = e.state - 1
  E.apply(e)
end)

-- M.sub(e.xv) is the "started" flag, then the speed in 1/256. The sprite step must advance anim, or no flame is thrown.
E.AI[0x23] = ai(function(e, slot)
  local dec = true
  if M.sub(e.xv) == 0 then
    e.state = 0x6E
    e.xv = flr(e.xv) + 1 / 256
    e.flags = 0
    local many = M.count_check(0x23, 1)
    e.flags = 0x83
    if not many then spawn(0x26, e, slot) end
  elseif e.state ~= 0 then
    if e.anim == 2 then e.anim = 0 end
  elseif e.anim ~= 4 or e.frame ~= 0 then
    dec = false
  else
    local dx = flr(E.face_player(e)) & 0xFF
    local _, c = spawn(0x24, e, slot)
    if c then
      local seed = E.rng_get() & 0x1F
      E.rng_set(seed)
      local t = (dx - seed) & 0xFF
      c.xv = (t >> 5) + ((t << 3) & 0xFF) / 256
    end
    e.state = CHANGKEY_TIMER[(E.rng_get() & 3) + 1]
  end
  if dec then e.state = (e.state - 1) & 0xFF end
  if E.apply_alt(e) and not M.find_by_type(0x23) then spawn(0x28, e, slot) end
end)

local function set_timer(e) e.state = 7 end
local function pal_step(e, slot, a)
  local p = {}
  for i = 1, 12 do p[i] = PAL[a * 12 + i] end
  E.dark = {step = a, pal = p, black = p[2] == 0x0F}
  e.xvs = e.xvs + 1
  if e.xvs == 4 then E.free(slot) end
  set_timer(e)
end

E.AI[0x25] = ai(function(e, slot)
  e.xvs = e.xvs or 0
  if E.dark and E.dark.pal[2] == 0x0F then E.free(slot) set_timer(e) return end
  if M.find_by_type(0x23) or M.find_by_type(0x26) then set_timer(e) return end
  if e.state ~= 0 then e.state = e.state - 1 return end
  pal_step(e, slot, e.xvs)
end)
local function stepper(f)
  return ai(function(e, slot)
    e.xvs = e.xvs or 0
    if e.state ~= 0 then e.state = e.state - 1 return end
    pal_step(e, slot, f(e.xvs))
  end)
end
E.AI[0x26] = stepper(function(s) return s + 3 end)
E.AI[0x27] = stepper(function(s) return s ~ 3 end)
E.AI[0x28] = stepper(function(s) return (s ~ 3) + 3 end)

-- Gear: parent = index (slot - 16) of its Pierrobot ($FF: Pierrobot gone, 0: none yet). The Pierrobot's parent field is the gear slot.
local function pierro_of(e)
  local c = E.ent[16 + e.parent]
  if not c then e.parent = 0xFF end
  return c
end
E.AI[0x29] = ai(function(e, slot)
  if e.parent == 0 then
    e.state = (e.state + 1) & 0xFF
    if e.state == 0x3E then
      local i, c = spawn(0x2A, e, slot)
      if c then
        local _, _, y0 = World.band()
        c.y = y0 + 8 + (e.y - flr(e.y))
        c.parent = slot
        e.parent = i - 16
        e.state = 0
      end
    end
    E.apply_alt(e)
    return
  end
  local c = e.parent ~= 0xFF and pierro_of(e)
  if c then
    if e.state < 4 then
      if (M.ypx(e) - M.ypx(c)) & 0xFF >= 0x20 then E.apply_alt(e) return end
      c.yv = pack(2, 0xD4)
      e.state = e.state + 1
      if e.state ~= 4 then E.apply_alt(e) return end
      e.flags = 0x87
    end
    c.y = flr(e.y) - 0x20 + (c.y - flr(c.y))
    c.x = flr(e.x) + (c.x - flr(c.x))
    c.yv = pack(0, M.sub(c.yv))
  end
  local t03, t00 = M.horiz_coll(e, 0x0F, 0x0E)
  if e.state == 4 and t00 ~= 0 then
    E.face_player(e)
    e.xv = 1 + 0x47 / 256
    e.state = 5
  end
  if t03 ~= 0 then e.flags = e.flags ~ 0x40 end
  if E.apply(e) and e.parent ~= 0xFF then
    local d = E.ent[16 + e.parent]
    if d then d.parent = 0xFF d.yv = pack(2, 0xD4) end
  end
end)

E.AI[0x2A] = ai(function(e)
  if E.apply(e) and e.parent ~= 0xFF then
    local g = E.ent[e.parent]
    if g then g.xv = 0xA3 / 256 g.parent = 0xFF end
  end
end)

E.AI[0x2B] = ai(function(e, slot)
  if e.state == 0 then
    if not M.count_check(0x2C, 2) then spawn(0x2C, e, slot) end
    e.state = 0x7D
  end
  e.state = e.state - 1
  E.apply_alt(e)
end)

-- Fly Boy: parent holds the phase. 1: fall until landing, 2: wait for anim 9, 3: rise, then dive at Mega Man.
E.AI[0x2C] = ai(function(e)
  if e.parent == 0 then e.parent = 1 end
  if e.parent < 2 then
    e.anim, e.frame = 0, 0
    local down = flr(e.yv) < 0
    local _, t00 = M.horiz_coll(e, 0x08, 0x14)
    if not (down and t00 ~= 0) then E.apply(e) return end
    E.snd(0x39)
    e.yv, e.xv = 0, 0
    e.flags = e.flags & 0xFB
    e.parent = 2
  end
  if e.parent == 2 then
    if e.anim ~= 9 then E.apply(e) return end
    e.yv = flr(e.yv) + 0xE5 / 256
    e.state = 0x47
    e.parent = 3
  end
  if e.anim == 0x0B then e.anim = 9 end
  e.state = (e.state - 1) & 0xFF
  if e.state == 0 then
    e.flags = 0x87
    local dx = flr(E.face_player(e)) & 0xFF
    e.xv = ((dx >> 5) & 7) + ((dx << 3) & 0xFF) / 256
    e.yv = 3 + 0x76 / 256
    e.parent = 1
  end
  E.apply(e)
end)

E.AI[0x24] = E.AI[0x24] or function(e) E.apply(e) end
