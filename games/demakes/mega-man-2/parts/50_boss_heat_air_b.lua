local TORNADO = 0x5D

local function vel(w, s) return (w >= 128 and w - 256 or w) + s / 256 end

-- b.ai_state: number of frames that the volley waits
local COUNT = {[0] = 0x44, 0x4A, 0x42, 0x43, 0x43}
local YSUB = {[0] = 0x00, 0xF0, 0x50, 0x3C, 0x00, 0x00, 0xD3, 0xCD, 0x68, 0x0F, 0x1A, 0x00, 0xA7, 0x68, 0x00, 0x7F,
  0xB1, 0xA7, 0x88, 0x50, 0xD4, 0xD0, 0xD0, 0xB9, 0x98, 0x50, 0x3C, 0x1A, 0x7C, 0x35}
local YWHOLE = {[0] = 0x04, 0x03, 0x03, 0x02, 0x02, 0x00, 0x03, 0x03, 0x02, 0x02, 0x01, 0x00, 0x03, 0x02, 0x02, 0x01,
  0x00, 0xFF, 0x03, 0x03, 0x02, 0x01, 0x01, 0xFF, 0x03, 0x03, 0x02, 0x01, 0x00, 0x00}
local XSUB = {[0] = 0x00, 0xB1, 0x3C, 0x50, 0x76, 0x00, 0x2B, 0x3C, 0x31, 0x6B, 0xDB, 0x00, 0xA0, 0x31, 0x76, 0xB5,
  0xF0, 0xFC, 0xE0, 0x3C, 0xD4, 0x90, 0x90, 0xFD, 0xC0, 0x3C, 0x50, 0xDB, 0xF8, 0xFE}
local XWHOLE = {[0] = 0x00, 0x00, 0x02, 0x03, 0x03, 0x04, 0x01, 0x01, 0x03, 0x03, 0x03, 0x04, 0x01, 0x03, 0x03, 0x03,
  0x03, 0x03, 0x01, 0x02, 0x02, 0x03, 0x03, 0x03, 0x01, 0x02, 0x03, 0x03, 0x03, 0x03}
local DELAY = {[0] = 0x0C, 0x16, 0x24, 0x0E, 0x24, 0x18, 0x1B, 0x0E, 0x1E, 0x2A, 0x1D, 0x0C, 0x0D, 0x0A, 0x20, 0x15,
  0x22, 0x18, 0x21, 0x15, 0x05, 0x0D, 0x23, 0x1C, 0x1A, 0x0E, 0x1C, 0x1D, 0x10, 0x24}
local JUMP_YSUB, JUMP_YWHOLE, JUMP_XSUB, JUMP_XWHOLE = {[0] = 0xE6, 0x76, 0x00}, {[0] = 0x04, 0x07, 0x00}, {[0] = 0x39, 0x9A, 0x00}, {[0] = 0x01, 0x01, 0x00}

local function update_with_sound(b)
  if b.hit_timer ~= 0 then
    E.boss_apply_movement_physics(b)
  else
    E.boss_check_weapon_hit(b)
    if b.hit_result == 1 then b.hit_timer = 0x12 end
  end
end

local function phase2(b)
  E.conveyor_type, E.scroll_lock_lo, E.scroll_lock_hi = 0, 0, 0
  if b.action_timer == 3 then
    b.action_timer = 0
    E.boss_set_sprite(b, 0x68)
    b.flags = b.flags | 0x04
    b.phase = 4
    b.yv = vel(0xFF, 0) + (b.yv - flr(b.yv))
  else
    local _, rem = E.divide8(E.rng_get(), 5)
    b.ai_state = COUNT[rem]
    local t01 = rem * 6
    for _ = 1, 6 do
      local _, c = E.spawn_entity_from_boss(TORNADO)
      if c then
        c.yv = vel(YWHOLE[t01], YSUB[t01])
        c.xv = XWHOLE[t01] + XSUB[t01] / 256
        c.state = DELAY[t01]
      end
      t01 = t01 + 1
    end
    E.snd(0x3F)
    b.action_timer = b.action_timer + 1
    b.phase = b.phase + 1
    b.anim_id, b.anim_frame = 0, 0
  end
  update_with_sound(b)
end

local function volley_wait(b)
  if b.ai_state ~= 0 then
    b.anim_frame = 0
    b.ai_state = (b.ai_state - 1) & 0xFF
    return update_with_sound(b)
  end
  if not E.find_entity_by_type(TORNADO) then
    b.phase = b.phase - 1
    b.anim_frame = 0
    b.ai_state = 0xFF
    return update_with_sound(b)
  end
  E.conveyor_type = 1
  E.platform_facing = b.flags & 0x40
  local lo = E.scroll_lock_lo + 0x10
  local hi = E.scroll_lock_hi + (lo >> 8)
  lo = lo & 0xFF
  if hi == 4 then lo = 0 end
  E.scroll_lock_lo, E.scroll_lock_hi = lo, hi
  for i = 31, 16, -1 do
    local e = E.ent[i]
    if e and e.type == TORNADO and e.flags & 0x80 ~= 0 then e.xv = hi + lo / 256 end
  end
  if b.anim_id == 3 then b.anim_id = 1 end
  update_with_sound(b)
end

local function jump_phase(b)
  update_with_sound(b)
  if E.boss_wall_collision_check(b, 0x0B, 0x10) == 0 then return end
  local t = b.action_timer
  b.yv = vel(JUMP_YWHOLE[t], JUMP_YSUB[t])
  b.xv = JUMP_XWHOLE[t] + JUMP_XSUB[t] / 256
  b.action_timer = t + 1
  if b.action_timer == 3 then
    b.phase = 2
    b.flags = (b.flags & 0xFB) ~ 0x40
    b.action_timer = 0
    E.boss_set_sprite(b, 0x67)
  end
end

local PHASES = {E.boss_entrance_ai, phase2, volley_wait, jump_phase}
E.BOSS_AI[1] = function(b)
  local f = PHASES[b.phase]
  if f then f(b) end
end

E.AI[TORNADO] = function(e)
  if e.state ~= 0 then
    e.state = e.state - 1
    if e.state == 0 then e.xv, e.yv = 0, 0 end
  end
  E.apply(e)
end
