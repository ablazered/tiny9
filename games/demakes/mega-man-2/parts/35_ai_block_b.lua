local function hb_init(e) if not e.hbi then e.hbi, e.hb = true, e.behavior end end

local function room_y(y) local _, _, y0 = World.band() return flr(y) - y0 end

local function explode(e)
  e.type, e.flags, e.anim, e.frame, e.timer = 6, 0x80, 0, 0, 0
end

local BLOCKY_DEBRIS_Y_OFF = {[0] = -16, 16, 32}
local BLOCKY_DEBRIS_VEL_HI = {[0] = 3, 2, 1}
local BLOCKY_DEBRIS_VEL_LO = {[0] = 0x00, 0x40, 0x00}
local BLOCKY_FIRE_TIMER = {[0] = 1, 6, 0x0B}

local function blocky_fire(e, slot)
  E.check_horiz_tile_collision(e, 7, 8)
  if e.anim == 0x0F then e.anim = 0x0E end
  if e.state ~= 0 then
    e.state = e.state - 1
    if e.state == 0 then
      local _, _, y0 = World.band()
      for i = 2, 0, -1 do
        local ci, c = E.spawn(0x33, e.x, e.y, slot)
        if not c then break end
        c.y, c.flags = y0 + 0xE0, 0xA8
        c.state = BLOCKY_FIRE_TIMER[i]
        c.parent = slot
      end
    end
  end
  if e.parent == 4 then
    e.y = e.y - 0x20
    e.flags = 0x87
    e.xv = E.vel_pack(E.vel_hi(e.xv), 0x41)
    e.frame, e.anim, e.parent = 0, 0, 0
  end
  E.apply(e)
end

-- e.parent holds the phase: 0 start, 1 walking, 4 rebuilt by the pieces.
E.AI[0x31] = function(e, slot)
  hb_init(e)
  if e.parent == 0 then
    local ci, c = E.spawn(0x32, e.x, e.y, slot)
    if c then c.parent, c.state = 0, slot end
    e.parent = e.parent + 1
  end
  if e.flags & 8 ~= 0 then return blocky_fire(e, slot) end
  if E.tile(flr(e.x) - 7, flr(e.y) + 0x20) ~= 0 then
    e.x = e.x + 16 - ((flr(e.x) - 7) & 15)
  end
  E.check_vert_tile_collision(e, 7, 0x28)
  if e.anim == 0x0C then e.anim = 0 end
  local hp = e.hp
  if E.apply(e) then return end
  if e.hit ~= 0 or e.hp < hp then
    e.anim, e.frame = 0x0D, 0
    e.xv = 0
    e.state = 0x7E
    E.face_player(e)
    for i = 2, 0, -1 do
      local ci, c = E.spawn(0x33, e.x, e.y, slot)
      if not c then break end
      c.y = c.y + BLOCKY_DEBRIS_Y_OFF[i]
      c.xv = E.vel_pack(BLOCKY_DEBRIS_VEL_HI[i], BLOCKY_DEBRIS_VEL_LO[i])
      c.yv = 4
      c.parent = 0xFF
    end
    e.flags = 0x8F
  end
end

E.AI[0x33] = function(e, slot)
  hb_init(e)
  if e.parent >= 0x80 then
    if E.check_horiz_tile_collision(e, 7, 8) ~= 0 then
      if e.state == 0 then
        e.xv, e.yv = 0, 2
        e.state = e.state + 1
      else
        explode(e)
        return
      end
    end
    return E.apply(e)
  end
  local pe = E.ent[e.parent]
  if e.state ~= 0 then
    e.state = e.state - 1
    if e.state ~= 0 then return E.apply(e) end
    e.flags = 0x8B
    e.yv = 4
  end
  if pe and flr(e.y) < flr(pe.y) then
    pe.parent = pe.parent + 1
    E.free(slot)
    return
  end
  E.apply(e)
end

local NEO_TIMER = {[0] = 0x1F, 0x3E, 0x9B, 0x1F}
local NEO_SHOT_YV = {[0] = E.vel_pack(0x01, 0x25), E.vel_pack(0x00, 0x00), E.vel_pack(0xFE, 0xDB)}
local NEO_SHOT_XV = {[0] = E.vel_pack(0x01, 0xA3), E.vel_pack(0x02, 0x00), E.vel_pack(0x01, 0xA3)}

local function picopico_wily3(e)
  local run = true
  if e.state == 0 then
    if room_y(e.y) < 0x80 then run = false
    else e.state = e.state + 1 e.yv = E.vel_pack(3, E.vel_lo(e.yv)) end
  end
  if run and E.check_vert_tile_collision(e, 8, 0x10) ~= 0 then
    e.yv = E.vel_pack(0xFF, 0)
    e.xv = E.vel_pack(1, 0)
  end
  if e.anim == 5 then e.anim = 3 end
  E.apply(e)
end

-- Neo Metall. e.parent is the phase: 0 hiding with shield, 1 shooting, 2 jumping.
E.AI[0x34] = function(e, slot)
  hb_init(e)
  if (E.stage or 0) == 0x0A then return picopico_wily3(e) end
  E.check_horiz_tile_collision(e, 7, e.anim < 3 and 8 or 0x10)
  if e.parent == 0 then
    if E.face_player(e) < 0x40 then
      if e.state == 0 then
        e.anim = e.anim + 1
        e.parent = e.parent + 1
        e.flags = e.flags & 0xF7
        e.state = 0x3E
        return E.apply(e)
      end
      e.state = e.state - 1
    end
    e.frame, e.anim = 0, 0
    return E.apply(e)
  elseif e.parent < 2 then
    if e.anim == 2 then
      E.snd(0x25)
      for i = 2, 0, -1 do
        local ci, c = E.spawn(0x35, e.x, e.y, slot)
        if not c then break end
        c.yv, c.xv = NEO_SHOT_YV[i], NEO_SHOT_XV[i]
      end
      e.anim = 3
      e.y = e.y - 8
    end
    e.state = e.state - 1
    if e.state == 0 then
      E.face_player(e)
      e.xv = E.vel_pack(2, E.vel_lo(e.xv))
      e.state = 0x14
      e.parent = e.parent + 1
    end
  else
    e.state = e.state - 1
    if e.state == 0 then
      e.xv = E.vel_pack(0, E.vel_lo(e.xv))
      e.anim, e.parent = 0, 0
      e.state = NEO_TIMER[flr(grnd(256)) & 3]
      e.flags = e.flags | 8
    end
  end
  if e.anim == 5 then e.anim = 3 end
  E.apply(e)
end
