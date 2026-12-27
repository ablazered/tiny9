local fp = E.fp

local PAL = {[0] = 0x08, 0x2C, 0x12, 0x08, 0x20, 0x20}
local XOFF = {-4, -4, 20, 28, 44, -12, 4, 12, 20, 36, -12, 4, 20, 44, 44, 4, 12, 20, 36, 36}
local YOFF = {-8, 16, 8, -16, -8, 0, -24, 16, -8, 8, 8, -8, 0, -24, 8, 0, -24, -8, -16, 8}

local function flame_burst(e, slot)
  e.anim, e.frame = 0, 0
  local w, s = fp.get(e.xv)
  if s == 0 then
    local t01 = (e.state & 3) * 5
    E.snd(0x2B)
    for _ = 1, 5 do
      local _, c = E.spawn_child(6, e, slot)
      if not c then break end
      c.timer = 0
      c.x = c.x + XOFF[t01 + 1]
      c.y = c.y + YOFF[t01 + 1]
      t01 = t01 + 1
    end
    e.state = (e.state + 1) & 0xFF
    if e.state == 8 then
      local y = E.find_scan(0x1A, 15)
      if y then E.kill(16 + y) end
      y = E.find_scan(0x1C, 15)
      if y then E.ent[16 + y].state = 0xFF end
      y = E.find_scan(0x2E, 15)
      while y do
        E.kill(16 + y)
        y = E.find_scan(0x2E, 15)
      end
      e.hit = 0x2E
      e.flags = (e.flags << 1) & 0xFF
      E.ent[slot] = nil
    end
    e.xv = fp.make(w, 8)
    s = 8
  end
  e.xv = fp.make(w, (s - 1) & 0xFF)
end

E.AI[0x19] = function(e, slot)
  if e.hp == 0 then return flame_burst(e, slot) end
  local y = (select(2, fp.get(e.yv)) == e.hp) and 2 or 5
  e.yv = flr(e.yv) + e.hp / 256
  E.pal = E.pal or {}
  for k = 0, 2 do E.pal[0x0F - k] = PAL[y - k] end
  local w, s = fp.get(e.xv)
  if s == 0 then
    e.anim, e.frame = 1, 0
    if e.state == 0 then
      local _, c = E.spawn_child(0x1B, e, slot)
      if c then c.y = c.y + 0x0C end
      e.state = 2
      w = (w - 1) & 0xFF
      e.xv = fp.make(w, s)
      if w ~= 0 then goto physics end
      s = (s + 1) & 0xFF
      e.xv = fp.make(w, s)
      if s ~= 0 then goto physics end
    end
    e.state = (e.state - 1) & 0xFF
  end
  if e.anim == 0 then
    local r = E.rng_get() & 3
    w = 3
    if r ~= 0 then
      w = 6
      if r & 1 == 0 then w = 9 end
    end
    e.xv = fp.make(w, 0)
  end
  ::physics::
  if E.apply_alt(e) then
    E.ent[slot] = e
    e.flags, e.type, e.state, e.hit = 0x80, 0x19, 0, 0
    e.xv = fp.make((fp.get(e.xv)), 0)
  end
end

E.AI[0x1A] = function(e)
  if e.state == 0 then
    e.state = 0x6E
    e.anim = 1
  end
  if e.anim == 0 then e.frame = 0 end
  e.state = (e.state - 1) & 0xFF
  E.apply_alt(e)
end

E.AI[0x1B] = function(e)
  e.yv = e.yv + 0x40 / 256
  E.apply(e)
end

local FR = {0x88, 0x68, 0x48,
            0xF0, 0x00, 0xF0, 0x00,
            0x00, 0x00, 0x20, 0x20}
E.friender_tile_data = E.friender_tile_data or {
  0x88,0x8A,0x84,0x86,0x89,0x8B,0x85,0x87, 0x84,0x86,0x8C,0x8E,0x85,0x87,0x8D,0x8F,
  0x84,0x86,0x74,0x76,0x85,0x87,0x75,0x77, 0x90,0x92,0x94,0x96,0x91,0x93,0x95,0x97,
  0x84,0x86,0x84,0x86,0x85,0x87,0x85,0x87, 0x6C,0x6E,0x70,0x72,0x6D,0x6F,0x71,0x73,
  0x78,0x7A,0x7C,0x7E,0x79,0x7B,0x7D,0x7F, 0x98,0x9A,0x9C,0x9E,0x99,0x9B,0x9D,0x9F,
  0x88,0x8A,0x84,0x86,0x89,0x8B,0x85,0x87, 0x84,0x86,0x84,0x86,0x85,0x87,0x85,0x87,
  0x84,0x86,0x84,0x86,0x85,0x87,0x85,0x87, 0x84,0x86,0x84,0x86,0x85,0x87,0x85,0x87,
  0x84,0x86,0x84,0x86,0x85,0x87,0x85,0x87, 0x84,0x86,0x84,0x86,0x85,0x87,0x85,0x87,
  0x84,0x86,0x84,0x86,0x85,0x87,0x85,0x87, 0x84,0x86,0x84,0x86,0x85,0x87,0x85,0x87}
local function sbyte(b) return b >= 128 and b - 256 or b end

E.AI[0x1C] = function(e, slot)
  local x0, _, y0 = World.band()
  local yrel = flr(e.y) - y0
  if (FR[World.screen_at(e.x, e.y) - 6 + 1] or 0) ~= yrel then
    e.flags = e.flags & 0xDF
    e.anim, e.frame = 0, 0
    E.apply(e)
    return
  end
  e.yv = fp.make(0, (select(2, fp.get(e.yv))))
  E.apply_alt(e)
  local a = e.anim
  local ty = ((yrel + sbyte(FR[4 + a] or 0)) & 0xE0) + y0
  local tx = (flr(e.x) + (FR[8 + a] or 0)) & 0xE0 | (flr(e.x / 256) * 256)
  local pat = a + (e.state == 0xFF and 4 or 0)
  e.bg = {x = tx, y = ty, pattern = pat, x0 = tx - (a & 2) * 16, y0 = ty - (a & 1) * 32}
  if E.draw_bg then E.draw_bg(e, tx, ty, pat, pat * 16) end
  if e.anim == 3 and e.state == 0 then
    local _, c = E.spawn_child(0x19, e, slot)
    local r = E.rng_get() & 3
    if c then
      c.state = 8
      local w = 3
      if r ~= 0 then
        w = w * 2
        if r & 1 == 0 then w = w + 3 end
      end
      c.xv = fp.make(w, (select(2, fp.get(c.xv))))
    end
    e.y = flr(e.y) + 0x14 / 256
    local _, c2 = E.spawn_child(0x1A, e, slot)
    if c2 then
      c2.x = c2.x + 0x2F
      c2.y = c2.y - 0x0C
    end
    e.state = e.state + 1
    e.flags = 0xA0
  end
end
