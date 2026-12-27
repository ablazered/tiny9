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

E.boss_fire_pressed = E.boss_fire_pressed or function() return btnp(BTN_B) end

local SOLID = {[1] = true, [3] = true, [5] = true, [6] = true, [7] = true}
E.check_vert_tile_collision = E.check_vert_tile_collision or function(e, t1, t2)
  local down = e.yv < 0
  local px, py = flr(e.x), flr(e.y)
  local probe = down and py + t2 or py - t2
  if not (SOLID[E.tile(px + t1, probe)] or SOLID[E.tile(px - t1, probe)]) then return 0 end
  if down then e.y = py - (probe & 15) else e.y = py + 16 - (probe & 15) end
  if e.flags & 4 ~= 0 then e.yv = -0.25 end
  return 1
end

local function vel(w, s) return (w >= 128 and w - 256 or w) + s / 256 end

local METAL_PAL = {0x10, 0x10, 0x10, 0x15, 0x15, 0x10}
E.pal = E.pal or {ram = {}, anim = {}}
E.pal.sprite = E.pal.sprite or 0x0F
E.pal.frames = E.pal.frames or {}
E.conveyor_face_r = E.conveyor_face_r or 0
E.conveyor_face_l = E.conveyor_face_l or 0

local function metalman_update_with_sound(b)
  if b.hit_timer ~= 0 then
    E.boss_apply_movement_physics(b)
  else
    E.boss_check_weapon_hit(b)
    if b.hit_result == 1 then b.hit_timer = 0x12 end
  end
  return E.boss_wall_collision_check(b, 0x07, 0x0C)
end

local function metalman_palette_flash(b)
  E.pal.sprite = 0x0F
  b.flash = ((b.flash or 0) + 1) & 0xFFFF
  if b.flash >> 8 ~= 0 and b.flash & 0xFF == 0x77 then
    b.flash = 0
    if (E.boss_stage or b.id) ~= 0x0C then
      E.pal.sprite = 0x30
      E.conveyor_face_r = E.conveyor_face_r ~ 0x40
      E.conveyor_face_l = E.conveyor_face_l ~ 0x40
      local x = E.conveyor_face_l == 0 and 0 or 1
      for y = 0, 2 do
        E.pal.frames[0x05 + y] = METAL_PAL[x + 1]
        x = x + 2
      end
    end
  end
  return metalman_update_with_sound(b)
end

local METAL_VY_SUB = {0xED, 0xA8, 0x00, 0x00}
local METAL_VY_HI  = {0x06, 0x05, 0x04, 0x08}
local METAL_VX_SUB = {0x00, 0x00, 0x00, 0x20}
local METAL_VX_HI  = {0x00, 0x00, 0x00, 0x02}
local METAL_PHASE  = {0x03, 0x03, 0x03, 0x04}
local function metalman_fire_blade(b, x)
  E.boss_set_sprite(b, 0x65)
  b.action_timer = 1
  b.yv = vel(METAL_VY_HI[x + 1], METAL_VY_SUB[x + 1])
  b.xv = vel(METAL_VX_HI[x + 1], METAL_VX_SUB[x + 1])
  b.phase = METAL_PHASE[x + 1]
  b.ai_state = b.flags
end

local function metalman_phase2_ai(b)
  b.flags = 0x87
  local t00 = E.calc_player_boss_distance(b)
  if E.boss_fire_pressed() or b.action_timer == 0xBB then
    local _, rem = E.divide8(E.rng_get(), 0x03)
    metalman_fire_blade(b, rem)
  else
    if t00 < 0x48 then
      local a = 0x87
      if (flr(b.x) & 0xFF) < 0x80 then a = a | 0x40 end
      b.flags = a
      metalman_fire_blade(b, 0x03)
    end
  end
  b.action_timer = (b.action_timer + 1) & 0xFF
  metalman_palette_flash(b)
end

local function metalman_jump_phase(b)
  b.flags = b.ai_state
  local t00 = metalman_palette_flash(b)
  E.calc_player_boss_distance(b)
  if b.yv < 0 then
    b.action_timer = (b.action_timer - 1) & 0xFF
    if b.action_timer == 0 then
      b.action_timer = b.phase == 0x04 and 0x40 or 0x12
      b.yv = 0
      b.flags = b.flags & 0xFB
      b.anim_id = 1
    end
    if t00 ~= 0 then
      b.action_timer = 0
      b.phase = b.phase - 1
      b.xv = 0
      E.boss_set_sprite(b, 0x64)
    end
  end
  if b.anim_id == 0 then b.anim_frame = 0 end
  if b.anim_id == 2 and b.anim_frame == 0 then
    E.snd(0x23)
    local _, c = E.spawn_entity_from_boss(0x5C)
    if c then E.calc_velocity_toward_player(c, 0x0400) end
    b.flags = b.flags | 0x04
  end
end

E.BOSS_AI[6] = function(b)
  local ph = b.phase
  if ph == 1 then E.boss_entrance_ai(b)
  elseif ph == 2 then metalman_phase2_ai(b)
  else metalman_jump_phase(b) end
end
