local BUBBLE_HAZARD, BUBBLE_SHOT = 0x5A, 0x5B
local SOLID = {[1] = true, [3] = true, [5] = true, [6] = true, [7] = true}
E.t01 = E.t01 or 0

E.seed = E.seed or 0x4D
E.rng_get = E.rng_get or function()
  local f = (E.frame or 0)
  if E.rng_f ~= f then
    E.rng_f = f
    E.seed = ((((flr(E.px * 256) & 0xFF) ~ E.seed) + f) >> 1) & 0xFF
  end
  return E.seed
end

local function update_with_sound(b)
  if b.hit_timer ~= 0 then
    E.boss_apply_movement_physics(b)
  else
    E.boss_check_weapon_hit(b)
    if b.hit_result == 1 then b.hit_timer = 0x12 end
  end
  E.t01 = 0x09
  b.hit_result = 0x0C
  return E.boss_wall_collision_check(b, 0x09, 0x0C)
end

local function y_distance(b) return abs(flr(b.y) - flr(E.py)) end

local function phase2(b)
  b.flags = 0x83
  E.calc_player_boss_distance(b)
  if b.anim_id == 0 then b.anim_frame = 0 end
  if b.ai_state == 0 then
    if y_distance(b) >= 3 then return update_with_sound(b) end
    local _, t04 = E.divide8(E.rng_get(), 3)
    b.ai_state = t04 + 1
    b.action_timer = 1
  end
  b.action_timer = (b.action_timer - 1) & 0xFF
  if b.action_timer ~= 0 then return update_with_sound(b) end
  b.action_timer = 0x1F
  E.spawn_entity_from_boss(BUBBLE_SHOT)
  b.anim_id = 1
  b.ai_state = b.ai_state - 1
  if b.ai_state ~= 0 then return update_with_sound(b) end
  local _, _, y0 = World.band()
  local py = E.py
  E.py = y0 + 0x50
  E.calc_velocity_toward_player(b, 0x0160)
  E.py = py
  b.action_timer = 0
  b.ai_state = b.flags
  b.phase = b.phase + 1
  E.boss_set_sprite(b, 0x62)
  update_with_sound(b)
end

local function jump_track(b)
  E.calc_player_boss_distance(b)
  local run = true
  if b.action_timer == 0 then
    if y_distance(b) >= 3 then run = false else
      b.work1 = 1
      b.action_timer = 4
    end
  end
  if run then
    b.work1 = (b.work1 - 1) & 0xFF
    if b.work1 == 0 then
      b.work1 = 0x12
      b.anim_id = 3
      E.spawn_entity_from_boss(BUBBLE_HAZARD)
      b.action_timer = (b.action_timer - 1) & 0xFF
    end
  end
  if b.anim_id == 2 then b.anim_id = 0 end
end

local function phase3(b)
  b.flags = b.ai_state
  update_with_sound(b)
  local _, _, y0 = World.band()
  if flr(b.y) - y0 < 0x50 then
    b.yv = -1
    b.xv = 0
    b.phase = 4
  end
  jump_track(b)
end

local function phase4(b)
  local t00 = update_with_sound(b)
  if t00 == 0 then return jump_track(b) end
  b.phase = 2
  b.yv = b.yv - flr(b.yv)
  b.ai_state, b.action_timer = 0, 0
  E.boss_set_sprite(b, 0x61)
  if b.anim_id == 2 then b.anim_id = 0 end
end

local BUBBLE_PHASE = {E.boss_entrance_ai, phase2, phase3, phase4}
E.BOSS_AI[3] = function(b)
  local f = BUBBLE_PHASE[b.phase]
  if f then f(b) end
end

local function horiz_coll(e, t01, t02)
  local right = e.flags & 0x40 ~= 0
  local px = flr(e.x) + (right and t01 + 1 or -t01 - 1)
  local solid = SOLID[E.tile(px, flr(e.y))] and 1 or 0
  if solid == 1 then
    if right then e.x = e.x - (px & 15) else e.x = e.x + 16 - (px & 15) end
  end
  return solid, E.boss_floor_collision_check(e, t01, t02)
end

E.AI[BUBBLE_SHOT] = function(e, slot)
  local down = flr(e.yv) < 0
  local t03, t00 = horiz_coll(e, E.t01, 8)
  if down and t00 ~= 0 then e.yv = 3 + 0x76 / 256 end
  local off = t03 ~= 0
  if off then e.flags = e.flags >> 1 end
  E.apply(e)                                             -- E.apply must run with the shifted flags.
  E.t01 = 0
  if off and E.ent[slot] == e and e.type == BUBBLE_SHOT then E.free(slot) end
end
