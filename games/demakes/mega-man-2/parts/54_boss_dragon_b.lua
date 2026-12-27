local D = E.dragon

local function game_mode() return E.time_stopped and 1 or 0 end
local function current_stage()
  if E.boss_stage then return E.boss_stage end
  return E.boss and E.boss.id or 0
end

function D.shared_velocity(e)
  local b = E.boss
  e.xv = b.xv
  e.flags = b.work1
  local gone = E.apply(e)
  if b.id == 0x08 or e.type == 0x69 then
    e.flags = 0x8B
  else
    e.flags = e.flags | 0x23
  end
  return gone
end

function D.shared_ai(e)
  local b = E.boss
  if not b then return E.apply(e) end
  e.yv = b.yv
  return D.shared_velocity(e)
end
E.wily4_enemy_shared_ai = E.wily4_enemy_shared_ai or D.shared_ai
E.wily4_shared_velocity = E.wily4_shared_velocity or D.shared_velocity

E.AI[0x63] = function(e, slot)
  if current_stage() == 0x08 then
    e.plat_height = 0x10
    e.plat_y = e.y - 0x08
    if game_mode() ~= 0 then E.apply_alt(e) return end
    if E.apply(e) then e.plat_height = 0 end
    return
  end
  e.plat_height = 0x58
  e.plat_y = e.y - 0x18
  if game_mode() ~= 0 then E.apply_alt(e) return end
  D.shared_ai(e)
end

local WILY4_TIMER = {0x40, 0x01, 0x20, 0x28, 0xFF}
local WILY4_Y     = {0x98, 0x98, 0x48, 0x78}

local function init_boss(e)
  E.scroll_screen_lo = E.scroll_screen_hi
  E.current_screen = (E.current_screen or 0) + 1
  e.hp = 0x07
  local b = E.boss
  if not b or b.phase == 0 then
    b = E.boss_init(0x08)
    b.flags = 0
    E.boss, E.ent[1] = b, b
    E.boss_state_flag, E.boss_defeating = 0, false
  end
  b.id = 0x08
  b.phase = 0x01
  E.col_update.hi, E.col_update.lo = 0x17, 0xE0
  b.ai_state, b.hp, b.work2, b.action_timer = 0, 0, 0, 0
  b.work1 = 0xB8
  for x = 0x0F, 0, -1 do E.pal.ram[x] = 0x0F end
  e.state = e.state + 1
  e.parent = 0x18
  D.scan(0x63, function(c) D.set_xvel_whole(c, 1) end)
end

E.AI[0x64] = function(e, slot)
  if e.state >= 0x80 then return end
  if e.state == 0 then return init_boss(e) end
  E.conveyor_type = 0x01
  E.platform_facing = 0x00
  E.scroll_lock_lo = 0x00
  E.scroll_lock_hi = 0x01
  if e.state == 1 then
    e.parent = (e.parent - 1) & 0xFF
    if e.parent ~= 0 then return end
    e.parent = 0x40
    local _, c = E.spawn(0x63, e.x, e.y, slot)
    if c then
      D.set_xvel_whole(c, 1)
      c.state = 1
    end
    e.hp = (e.hp - 1) & 0xFF
    if e.hp == 0 then e.state = e.state + 1 end
    return
  end
  e.parent = (e.parent - 1) & 0xFF
  if e.parent ~= 0 then return end
  local t = WILY4_TIMER[e.hp + 1]
  e.parent = t
  if t >= 0x80 then
    D.scan(0x63, function(c) D.set_xvel_whole(c, 0) end)
    E.scroll_lock_lo, E.scroll_lock_hi = 0, 0
    e.state = 0xFF
    local b = E.boss
    b.phase = b.phase + 1
    E.snd(0x0B)
    return
  end
  local _, c = E.spawn(0x63, e.x, e.y, slot)
  if c then
    local _, _, y0 = World.band()
    c.y = y0 + WILY4_Y[e.hp + 1]
    D.set_xvel_whole(c, 1)
  end
  e.hp = e.hp + 1
end

E.AI[0x65] = function(e) D.shared_ai(e) end

E.AI[0x66] = function(e)
  e.anim = 0
  if E.boss and E.boss.work1 & 0x40 ~= 0 then e.anim = 1 end
  e.frame = 0
  D.shared_ai(e)
end

E.AI[0x67] = function(e, slot)
  if current_stage() ~= 0x08 then D.shared_ai(e) return end
  E.apply(e)
  if D.ry(e.y) ~= 0x80 then
    e.anim, e.frame = 0, 0
    return
  end
  e.yv = e.yv - flr(e.yv)
  if e.anim | e.frame ~= 0 then return end
  local b = E.boss
  b.ai_state = b.ai_state + 1
  e.flags = e.flags >> 1
  E.free(slot)
end
