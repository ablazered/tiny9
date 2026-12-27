E.seed = E.seed or 0x4D
E.rng_get = E.rng_get or function()
  local f = (E.frame or 0)
  if E.rng_f ~= f then
    E.rng_f = f
    E.seed = ((((flr(E.px * 256) & 0xFF) ~ E.seed) + f) >> 1) & 0xFF
  end
  return E.seed
end

local quickman_y_vel_table = {[0] = 0x07, 0x08, 0x04}
local quickman_jump_dist_tbl = {[0] = 0x38, 0x40, 0x20}   -- X velocity divisor (high byte) per jump arc
local quickman_phase_id_table = {[0] = 0x02, 0x05}
local quickman_sound_table = {[0] = 0x55, 0x58}

local quickman_update_with_sound
local function quickman_hitbox_params(b)
  return E.boss_wall_collision_check(b, 0x08, 0x0C)
end

function quickman_update_with_sound(b)
  if b.hit_timer ~= 0 then
    E.boss_apply_movement_physics(b)
    return
  end
  E.boss_check_weapon_hit(b)
  local t02 = b.hit_result
  if t02 == 0 then return end
  if t02 == 1 then b.hit_timer = 0x12 return end
  b.xv = 0
  b.yv = -0.25
  E.boss_set_sprite(b, 0x57)
  b.phase = 4
  b.ai_state = 0x3E
end

local function quickman_phase_transition(b, x)
  b.ai_state, b.action_timer = 0, 0
  b.phase = quickman_phase_id_table[x]
  E.boss_set_sprite(b, quickman_sound_table[x])
  quickman_hitbox_params(b)
end

local function quickman_check_anim(b)
  if b.anim_id == 0 then b.anim_frame = 0 end
  local was_neg = b.yv < 0
  quickman_update_with_sound(b)
  if was_neg then return end
  if b.yv >= 0 then return end
  if b.action_timer ~= 2 or b.phase ~= 2 then return end
  b.anim_frame, b.anim_id = 0, 1
  local py0 = E.py
  E.py = py0 - 0x18
  for _ = 1, 3 do
    local _, e = E.spawn_entity_from_boss(0x59)
    if not e then break end
    e.state = 0x25
    E.calc_velocity_toward_player(e, 0x0400)
    E.py = E.py + 0x18
  end
  E.py = py0
end

local function quickman_phase2_ai(b)
  if b.ai_state == 0 then
    b.flags = 0x87
    local t00 = E.calc_player_boss_distance(b)
    local t03, t04 = E.divide8(E.rng_get(), 3)
    local x = t04
    local t01 = (t00 + 0x20) & 0xFF
    local t02 = t01 - 0x40
    if t02 < 0 then t02 = 0 end
    b.yv = quickman_y_vel_table[x]
    local hi, lo = E.divide16(0, ({[0] = t00, t01, t02})[x], 0, quickman_jump_dist_tbl[x])
    b.xv = hi + lo / 256
    b.ai_state = b.ai_state + 1
    b.action_timer = (b.action_timer + 1) & 0xFF
  end
  local falling = b.yv < 0
  local t00 = E.boss_wall_collision_check(b, 0x08, 0x0C)
  if falling and t00 ~= 0 then
    b.ai_state = b.ai_state - 1
    if b.action_timer == 3 then return quickman_phase_transition(b, 1) end
  end
  return quickman_check_anim(b)
end

local function quickman_phase3_ai(b)
  E.calc_player_boss_distance(b)
  return quickman_phase_transition(b, 0)
end

local function quickman_state2_frame_update_skip(b)
  b.ai_state, b.action_timer = 0, 0
  b.phase = 3
  E.boss_set_sprite(b, 0x56)
  E.boss_flip_and_check_wall(b, 0x0B, 0x0C)
end

local function quickman_phase4_ai(b)
  b.ai_state = (b.ai_state - 1) & 0xFF
  if b.ai_state == 0 then return quickman_state2_frame_update_skip(b) end
  quickman_hitbox_params(b)
end

local function quickman_phase5_ai(b)
  if b.ai_state == 0 then
    b.flags = 0x87
    E.calc_player_boss_distance(b)
    b.xv = 2 + (b.xv - flr(b.xv))
    b.action_timer = 0x3E
    b.ai_state = b.ai_state + 1
  end
  b.action_timer = (b.action_timer - 1) & 0xFF
  if b.action_timer == 0 then quickman_phase_transition(b, 0) end
  quickman_hitbox_params(b)
end

local QPHASE = {[2] = quickman_phase2_ai, [3] = quickman_phase3_ai, [4] = quickman_phase4_ai, [5] = quickman_phase5_ai}
E.BOSS_AI[4] = function(b)
  if b.phase == 1 then return E.boss_entrance_ai(b) end
  local f = QPHASE[b.phase]
  if f then f(b) end
end

E.AI[0x59] = function(e, slot)
  if e.parent == 0 then
    e.state = (e.state - 1) & 0xFF
    if e.state == 0 then
      e.parent = e.parent + 1
      e.state = 0x1F
      e.xv, e.yv = 0, 0
    end
  elseif e.parent == 1 then
    e.state = (e.state - 1) & 0xFF
    if e.state == 0 then
      e.parent = e.parent + 1
      E.calc_velocity_toward_player(e, 0x0400)
    end
  end
  E.apply(e)
end
