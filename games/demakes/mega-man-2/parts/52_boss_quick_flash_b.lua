local T3 = 0
local flashman_aim_offset_table = {[0] = 0x08, -0x08}
local SOLID = {[1] = true, [3] = true, [5] = true, [6] = true, [7] = true}

local function wall_check(b, t01, t02)
  local right = b.flags & 0x40 ~= 0
  local px = flr(b.x) + (right and t01 + 1 or -t01 - 1)
  T3 = SOLID[E.tile(px, flr(b.y))] and 1 or 0
  return E.boss_wall_collision_check(b, t01, t02)
end

local function flashman_hitbox_params(b)
  local falling = b.yv < 0
  local t00 = wall_check(b, 0x08, 0x0C)
  if falling then return t00 end
  return 0
end

local function flashman_update_with_sound(b)
  if b.hit_timer ~= 0 then
    T3 = b.flags
    E.boss_apply_movement_physics(b)
    return flashman_hitbox_params(b)
  end
  if not E.boss_check_weapon_hit(b) then T3 = b.flags end
  if b.hit_result ~= 1 then return flashman_hitbox_params(b) end
  b.hit_timer = 0x12
  return 0x12
end

local function flashman_hit_response(b)
  if b.phase == 6 then return end
  b.ai_state = 0
  b.phase = 2
  E.boss_set_sprite(b, 0x5C)
  flashman_update_with_sound(b)
end

local function flashman_phase2_ai(b)
  b.flags = b.flags | 0x04
  b.xv = 1 + 6 / 256
  b.action_timer = (b.action_timer + 1) & 0xFF
  if b.action_timer >= 0xBB then
    b.ai_state = 0
    b.phase = 3
    E.boss_set_sprite(b, 0x5A)
    b.anim_id = 3
    flashman_update_with_sound(b)
    E.snd(0x21)
    return
  end
  flashman_update_with_sound(b)
  if T3 == 0 then return end
  if b.phase == 6 then return end
  b.ai_state = 0
  b.phase = 5
  E.boss_set_sprite(b, 0x5D)
end

local function flashman_phase3_ai(b)
  b.xv = 0
  if b.anim_id == 7 then
    E.ent[15] = {type = 0x5F, flags = 0x80, x = flr(b.x / 256) * 256 + 0x80, y = select(3, World.band()) + 0x80,
                 xv = 0, yv = 0, anim = 0, frame = 0, hp = 20, state = 0, parent = 0, hb = 0, timer = 0, hit = 0}
    E.game_mode = 4
    E.palette_sprite = 0x20
    b.ai_state = 6
    b.action_timer = 0x1F
    b.phase = b.phase + 1
    E.boss_set_sprite(b, 0x5B)
  end
  flashman_update_with_sound(b)
end

local function flashman_phase4_ai(b)
  E.palette_sprite = 0x0F
  local anim = b.anim_id
  if anim == 0 then return flashman_update_with_sound(b) end
  if anim == 2 then
    b.phase = 2
    E.game_mode = 0
    b.action_timer, b.ai_state = 0, 0
    if E.ent[15] then E.ent[15].flags = E.ent[15].flags >> 1 end
    E.boss_set_sprite(b, 0x5C)
    E.calc_player_boss_distance(b)
    return flashman_update_with_sound(b)
  end
  E.calc_player_boss_distance(b)
  b.anim_frame = 0
  b.action_timer = (b.action_timer - 1) & 0xFF
  if b.action_timer == 0 then
    b.action_timer = 6
    local py0 = E.py
    local _, rem = E.divide8(E.rng_get(), 0x50)
    E.py = b.y - 0x28 + rem
    local _, e = E.spawn_entity_from_boss(0x35)
    if e then
      local face = b.flags & 0x40
      e.x = e.x + flashman_aim_offset_table[face ~= 0 and 0 or 1]
      E.calc_velocity_set_facing(e, 0x0800, face, 0x60)
    end
    E.py = py0
    b.ai_state = (b.ai_state - 1) & 0xFF
    if b.ai_state == 0 then b.anim_id = b.anim_id + 1 end
  end
  return flashman_update_with_sound(b)
end

local function flashman_phase5_ai(b)
  if b.ai_state == 0 then
    E.calc_player_boss_distance(b)
    b.yv = 4
    b.xv = 0x80 / 256
    b.ai_state = b.ai_state + 1
  end
  if flashman_update_with_sound(b) ~= 0 then flashman_hit_response(b) end
end

E.calc_velocity_set_facing = E.calc_velocity_set_facing or function(e, speed16, face, t00)
  local sh, sl = (speed16 >> 8) & 0xFF, speed16 & 0xFF
  e.flags = (e.flags & 0xBF) | face
  local dy = flr(E.py) - flr(e.y)
  local below = dy >= 0
  local t01 = below and dy or -dy
  if t01 >= t00 then
    local qh, ql = E.divide16(0, t01, sl, sh)
    local xh, xl = E.divide16(0, t00, ql, qh)
    e.yv, e.xv = sh + sl / 256, xh + xl / 256
  else
    local qh, ql = E.divide16(0, t00, sl, sh)
    local yh, yl = E.divide16(0, t01, ql, qh)
    e.xv, e.yv = sh + sl / 256, yh + yl / 256
  end
  if below then e.yv = -e.yv end
end

local FPHASE = {[2] = flashman_phase2_ai, [3] = flashman_phase3_ai, [4] = flashman_phase4_ai, [5] = flashman_phase5_ai}
E.BOSS_AI[5] = function(b)
  if b.phase == 1 then return E.boss_entrance_ai(b) end
  local f = FPHASE[b.phase]
  if f then f(b) end
end
