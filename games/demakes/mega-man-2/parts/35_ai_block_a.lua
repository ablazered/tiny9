E.vel_hi = E.vel_hi or function(v) return flr(v) & 0xFF end
E.vel_lo = E.vel_lo or function(v) return flr((v - flr(v)) * 256 + 0.5) & 0xFF end
E.vel_pack = E.vel_pack or function(w, s) w = w & 0xFF return (w >= 128 and w - 256 or w) + (s & 0xFF) / 256 end

local function room_y(y) local _, _, y0 = World.band() return flr(y) - y0 end

local SOLID = {[0] = 0, 1, 0, 1, 0, 1, 1, 1, 1}

E.check_vert_tile_collision = E.check_vert_tile_collision or function(e, t1, t2)
  local px, py = flr(e.x), flr(e.y)
  local down = e.yv < 0
  local probe = down and py + t2 or py - t2
  if SOLID[E.tile(px + t1, probe)] + SOLID[E.tile(px - t1, probe)] == 0 then return 0 end
  if down then e.y = py - (probe & 15) else e.y = py + 16 - (probe & 15) end
  if e.flags & 4 ~= 0 then e.yv = E.vel_pack(0xFF, 0xC0) end
  return 1
end

E.check_horiz_tile_collision = E.check_horiz_tile_collision or function(e, t1, t2)
  local px, py = flr(e.x), flr(e.y)
  local right = e.flags & 0x40 ~= 0
  local probe = right and px + 1 + t1 or px - t1 - 1
  if SOLID[E.tile(probe, py)] == 1 then
    if right then e.x = e.x - (probe & 15) else e.x = e.x + 16 - (probe & 15) end
  end
  return E.check_vert_tile_collision(e, t1, t2)
end

E.cached_tile = E.cached_tile or function(x, y)
  local ry = room_y(y) & 0xFF
  for i = 16, 31 do
    local e = E.ent[i]
    if e and e.flags & 0x90 == 0x90
       and (flr(x) & 0xFF) & E.vel_hi(e.xv) == E.vel_hi(e.yv) and ry & E.vel_lo(e.xv) == E.vel_lo(e.yv) then
      return e.state
    end
  end
end

local function hb_init(e) if not e.hbi then e.hbi, e.hb = true, e.behavior end end

local function entity_store_timer(e, state)
  hb_init(e)
  e.state = state
  e.yv = E.vel_pack((flr(e.x) & 0xFF) & E.vel_hi(e.xv), (room_y(e.y) & 0xFF) & E.vel_lo(e.xv))
  return E.apply_alt(e)
end
E.AI[0x2F] = function(e) entity_store_timer(e, 0x08) end
E.AI[0x2D] = function(e) entity_store_timer(e, 0x01) end
E.AI[0x2E] = E.AI[0x2D]
E.AI[0x57] = E.AI[0x2D]

-- e.parent is the phase (0 waiting, 1 falling, 2 down). e.state is the time spent down.
E.AI[0x30] = function(e, slot)
  hb_init(e)
  if e.parent == 0 then
    if E.face_player(e) < 0x28 then
      e.flags = 0x87
      e.yv = E.vel_pack(0xFF, 0xC0)
      e.parent = 1
    end
    E.apply_alt(e)
    return
  end
  local hit = E.check_vert_tile_collision(e, 8, 8)
  if e.parent < 2 then
    if hit ~= 0 then
      E.snd(0x21)
      e.state = 0x2B
      e.parent = e.parent + 1
      local ci, c = E.spawn(0x52, e.x, e.y, slot)
      if c then c.parent, c.y, c.state = 0, c.y - 0x28, 0x2B end
    end
  elseif e.state ~= 0 then
    e.state = e.state - 1
    if e.state == 0 then e.yv, e.flags = E.vel_pack(0, 0x62), 0x83 end
  elseif hit ~= 0 then
    e.yv = E.vel_pack(E.vel_hi(e.yv), 0)
    e.parent = 0
  end
  E.apply(e)
end

E.AI[0x52] = function(e, slot)
  hb_init(e)
  e.state = (e.state - 1) & 0xFF
  if e.state == 0 then E.free(slot) return end
  E.apply_alt(e)
end

local function appear_block(e, T)
  hb_init(e)
  e.plat_y = e.plat_y or 0
  if e.parent == 0 then
    e.plat_y = T
    e.parent = 1
  elseif e.parent == 1 then
    if e.plat_y == 0 then
      e.flags = 0x90
      E.snd(0x3C)
      e.plat_y = 0x7D
      e.parent = 2
      e.frame, e.anim = 0, 0
    end
  else
    if e.anim == 5 then e.frame = 0 end
    e.state = 1
    e.yv = E.vel_pack((flr(e.x) & 0xFF) & E.vel_hi(e.xv), (room_y(e.y) & 0xFF) & E.vel_lo(e.xv))
    if e.plat_y == 0 then
      e.flags = 0xA0
      e.plat_y = 0x7D
      e.parent = e.parent - 1
    end
  end
  e.plat_y = (e.plat_y - 1) & 0xFF
  E.apply_alt(e)
end
E.AI[0x53] = function(e) appear_block(e, 0x7D) end
E.AI[0x54] = function(e) appear_block(e, 0xBB) end
E.AI[0x55] = function(e) appear_block(e, 0xFA) end

local STAGE_PAL = {0x0F, 0x39, 0x18, 0x12, 0x0F, 0x39, 0x18, 0x01, 0x0F, 0x39, 0x18, 0x01, 0x0F, 0x39, 0x18, 0x01,
                   0x0F, 0x39, 0x18, 0x01, 0x0F, 0x39, 0x18, 0x0F}
E.palette = E.palette or {}

E.AI[0x56] = function(e, slot)
  hb_init(e)
  local stage = E.stage or 0
  if stage == 0x0C then
    if (E.game_mode or 0) == 0 and E.AI[0x65] then return E.AI[0x65](e, slot) end
    if (E.game_mode or 0) ~= 0 then E.apply_alt(e) end
    return
  end
  if e.rec then e.rec.armed = false end
  E.free(slot)
  if stage == 0x0A then
    E.palette[0x0D], E.palette[0x0E], E.palette[0x0F] = 0x0F, 0x0F, 0x0F
  else
    local y = ((World.screen_at(e.x, e.y) - 0x0A) * 8) & 0xFF
    for i = 0, 7 do E.palette[8 + i] = STAGE_PAL[y + i + 1] end
  end
end
