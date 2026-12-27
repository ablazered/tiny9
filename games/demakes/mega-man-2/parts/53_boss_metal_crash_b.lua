local function vel(w, s) return (w >= 128 and w - 256 or w) + s / 256 end

local function crashman_update_with_sound(b)
  if b.hit_timer ~= 0 then E.boss_apply_movement_physics(b) return end
  E.boss_check_weapon_hit(b)
  if b.hit_result == 1 then b.hit_timer = 0x12 end
end

local function crashman_phase2_ai(b)
  b.flags = b.ai_state | 0x83
  b.yv = 0
  b.xv = vel(0x01, 0x47)
  E.boss_set_sprite(b, 0x6A)
  b.phase = b.phase + 1
  crashman_update_with_sound(b)
end

local function crashman_patrol(b)
  local x = flr(b.x) & 0xFF
  local flip
  if b.flags & 0x40 ~= 0 then flip = x >= 0xC8
  else flip = x < 0x38 end
  if flip then
    b.ai_state = b.ai_state ~ 0x40
    b.flags = b.flags ~ 0x40
  end
  crashman_update_with_sound(b)
end

local function crashman_phase3_ai(b)
  if not E.boss_fire_pressed() then
    if (b.resp or 0) == 0 then return crashman_patrol(b) end
    b.resp = b.resp - 1
    if b.resp ~= 0 then return crashman_patrol(b) end
  end
  b.flags = 0x87
  local t00 = E.calc_player_boss_distance(b)
  b.saved_facing = b.flags
  b.yv = vel(0x06, 0xED)
  local t0B = (t00 + 0x20) & 0xFF
  if E.rng_get() & 1 ~= 0 then
    t0B = t0B >= 0x40 and t0B - 0x40 or 0
  end
  local hi, lo = E.divide16(0x00, t0B, 0x00, 0x37)
  b.xv = vel(hi, lo)
  E.boss_set_sprite(b, 0x6B)
  b.phase = 4
  crashman_update_with_sound(b)
end

local function crashman_phase4_ai(b)
  b.flags = b.saved_facing
  local falling = b.yv < 0
  crashman_update_with_sound(b)
  local t00 = E.boss_wall_collision_check(b, 0x0B, 0x0C)
  if falling then
    if t00 ~= 0 then
      b.phase = 2
      b.resp = 0x9C
    elseif b.anim_id == 2 and b.anim_frame == 0 then
      if not E.find_entity_by_type(0x5E) then
        local _, c = E.spawn_entity_from_boss(0x5E)
        if c then E.calc_velocity_toward_player(c, 0x0624) end
      end
    end
  elseif b.yv < 0 then
    b.anim_id = 1
  end
  if b.anim_id == 0 then b.anim_frame = 0 end
  E.calc_player_boss_distance(b)
end

E.BOSS_AI[7] = function(b)
  local ph = b.phase
  if ph == 1 then E.boss_entrance_ai(b)
  elseif ph == 2 then crashman_phase2_ai(b)
  elseif ph == 3 then crashman_phase3_ai(b)
  else crashman_phase4_ai(b) end
end

local SCATTER_Y  = {0xF8, 0xF0, 0x08, 0x00, 0xF8, 0xF8, 0x08, 0x00, 0xF0, 0x00, 0x10, 0x10, 0xF0, 0xF8, 0x08, 0x08}
local SCATTER_XL = {0xF8, 0x08, 0x00, 0x10, 0xF8, 0x10, 0xF0, 0x08, 0x00, 0x00, 0xF8, 0x10, 0xF0, 0x10, 0xF0, 0x08}
local SCATTER_XH = {0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00,
                    0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01}
-- The byte tables are contiguous: indexes 16..31 of Y read XL, and indexes 16..31 of XL read XH.
local function scatter_y(i) return i < 16 and SCATTER_Y[i + 1] or i < 32 and SCATTER_XL[i - 15] end
local function scatter_xl(i) return i < 16 and SCATTER_XL[i + 1] or SCATTER_XH[i - 15] end
local function scatter_xh(i) return SCATTER_XH[i + 1] end

local function crash_bomb_burst(e, slot)
  E.snd(0x2B)
  local t02 = (e.parent >> 1) & 0x0C
  local t01 = t02
  repeat
    local _, c = E.spawn(0x5F, e.x, e.y, slot)
    if not c then return end
    c.parent = 0
    local dy = scatter_y(t02)
    c.y = c.y + (dy >= 128 and dy - 256 or dy)
    local dx = scatter_xl(t02) + scatter_xh(t02) * 256
    if dx >= 0x8000 then dx = dx - 0x10000 end
    c.x = c.x + dx
    t02 = t02 + 1
    t01 = (t01 - 1) & 0xFF
  until t01 == 0
end

E.AI[0x5E] = function(e, slot)
  local st = e.state
  local check_anim = false
  if st == 0 then
    e.anim, e.frame = 0, 0
    if E.check_vert_tile_collision(e, 0x07, 0x08) ~= 0 then
      e.xv, e.yv = 0, 0
      e.anim = e.anim + 1
      E.snd(0x2E)
      e.parent = 0x1F
      e.state = e.state + 1
    end
    check_anim = true
  elseif st == 1 then
    e.parent = (e.parent - 1) & 0xFF
    if e.parent ~= 0 then check_anim = true
    else
      e.state = e.state + 1
      e.parent = 0x38
    end
  end
  if not check_anim then
    if e.parent & 0x07 == 0 then crash_bomb_burst(e, slot) end
    e.parent = (e.parent - 1) & 0xFF
    if e.parent >= 0x80 then E.ent[slot] = nil return end
  end
  if e.anim == 4 then e.anim = 2 end
  E.apply(e)
end
