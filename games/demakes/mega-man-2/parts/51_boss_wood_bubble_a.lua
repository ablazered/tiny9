local WOODMAN_LEAF, WOODMAN_TORNADO = 0x61, 0x62
local TORNADO_X = {0x40, 0x70, 0xA0, 0xD0}

local function setw(v, w) return w + (v - flr(v)) end

local function update_with_sound(b)
  if b.hit_timer ~= 0 then E.boss_apply_movement_physics(b) return end
  E.boss_check_weapon_hit(b)
  if b.hit_result == 1 then b.hit_timer = 0x12 end
end

local function phase2(b)
  E.calc_player_boss_distance(b)
  if b.ai_state == 0 then
    E.spawn_entity_from_boss(WOODMAN_LEAF)
    b.ai_state = b.ai_state + 1
    return update_with_sound(b)
  end
  if b.ai_state < 4 then
    b.action_timer = (b.action_timer + 1) & 0xFF
    if b.action_timer == 0x12 then
      b.action_timer = 0
      b.ai_state = b.ai_state + 1
      E.spawn_entity_from_boss(WOODMAN_TORNADO)
    end
    return update_with_sound(b)
  end
  if E.find_entity_by_type(WOODMAN_TORNADO) then return update_with_sound(b) end
  local t02 = 3
  local _, _, y0 = World.band()
  local pg = flr(b.x / 256) * 256
  repeat
    local _, t = E.spawn_entity_from_boss(WOODMAN_TORNADO)
    if not t then break end
    t.flags = 0xC1
    t.y = y0 + 0x20 + (t.y - flr(t.y))
    t.state = 1
    t.yv = setw(t.yv, -2)
    t.xv = setw(t.xv, 2)
    t.x = pg + TORNADO_X[t02 + 1] + (t.x - flr(t.x))
    t02 = t02 - 1
    b.hit_result = t02 & 0xFF
  until t02 < 0
  b.phase = b.phase + 1
  E.boss_set_sprite(b, 0x6F)
  update_with_sound(b)
end

local function leaf_toss(b)
  local a = b.anim_id
  if a >= 2 then
    if a ~= 2 then
      E.boss_set_sprite(b, 0x6E)
      b.phase = b.phase + 1
    elseif b.anim_frame == 0 then
      local _, leaf = E.find_entity_by_type(WOODMAN_LEAF)
      if leaf then
        leaf.xv = setw(leaf.xv, 4)
        leaf.flags = (leaf.flags & 0xBF) | (b.flags & 0x40)
      end
    end
  end
  update_with_sound(b)
end

local function jump_phase(b)
  update_with_sound(b)
  local a = b.anim_id
  if a < 2 then return end
  if a == 2 then
    if b.anim_frame == 0 then
      b.yv = setw(b.yv, 4)
      b.xv = setw(b.xv, 1)
      b.flags = b.flags | 0x04
    end
    b.anim_frame = 1
    local falling = flr(b.yv) < 0
    local t00 = E.boss_wall_collision_check(b, 0x0F, 0x10)
    b.hit_result = 0x10
    if not falling or t00 == 0 then return end
    b.anim_id = 3
    b.yv, b.xv = 0, setw(b.xv, 0)
    b.anim_frame, b.ai_state, b.action_timer = 0, 0, 0
    b.flags = b.flags & 0xFB
  end
  if b.anim_id ~= 4 then return end
  b.anim_frame = 0
  if not E.find_entity_by_type(WOODMAN_TORNADO) then
    b.phase = 2
    E.boss_set_sprite(b, 0x6D)
  end
end

local WOOD_PHASE = {E.boss_entrance_ai, phase2, leaf_toss, jump_phase}
E.BOSS_AI[2] = function(b)
  local f = WOOD_PHASE[b.phase]
  if f then f(b) end
end

E.AI[WOODMAN_TORNADO] = function(e)
  if e.state == 0 then
    e.frame = 0
    E.apply(e)
    return
  end
  if (e.anim | e.frame) == 0 then
    e.flags = e.flags ~ 0x40
    e.yv = -2
  end
  e.yv = e.yv + 0x20 / 256
  E.apply(e)
end
