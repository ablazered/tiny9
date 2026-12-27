local SOLID = {[1] = true, [3] = true, [5] = true, [6] = true, [7] = true}
local FIRE = 0x58

local function vel(w, s) return (w >= 128 and w - 256 or w) + s / 256 end

local SHOT_YSUB, SHOT_YWHOLE, SHOT_SPEED = {[0] = 0x36, 0xA8, 0x76}, {[0] = 0x07, 0x05, 0x03}, {[0] = 0x3A, 0x2E, 0x1C}
local RANDOM_DELAY = {[0] = 0x1F, 0x3E, 0x5D}

local function frame_update(b)
  E.boss_check_weapon_hit(b)
  if b.hit_result == 1 then
    b.phase = 4
    b.hit_timer = 0x12
    E.boss_set_sprite(b, 0x53)
  end
end

local function phase2(b)
  if E.find_entity_by_type(FIRE) then
    if b.anim_id == 0 then b.anim_frame = 0 end
  elseif b.anim_frame == 0 and b.anim_id == 2 then
    local t03 = E.calc_player_boss_distance(b)
    local t02 = (t03 + 0x20) & 0xFF
    local t04 = t02 >= 0x40 and t02 - 0x40 or 0
    local aim = {[0] = t02, t03, t04}
    for x = 2, 0, -1 do
      local hi, lo = E.divide16(0, aim[x], 0, SHOT_SPEED[x])
      local _, c = E.spawn_entity_from_boss(FIRE)
      if c then
        c.yv = vel(SHOT_YWHOLE[x], SHOT_YSUB[x])
        c.xv = hi + lo / 256
        c.flags = c.flags | 0x04
      end
    end
  end
  frame_update(b)
end

local function phase3(b)
  if b.ai_state == 0 then
    if b.anim_id == 2 then b.anim_id = 0 end
    b.action_timer = (b.action_timer - 1) & 0xFF
    if b.action_timer == 0 then
      b.anim_id, b.anim_frame, b.hb = 3, 0, 0x11
      local dist = E.calc_player_boss_distance(b)
      b.action_timer = ((dist >> 2) + 0x0A) & 0xFF
      E.snd(0x38)
      b.ai_state = b.ai_state + 1
    end
  elseif b.ai_state == 1 then
    if b.anim_id >= 6 then b.xv = 4 + (b.xv - flr(b.xv)) end
    if b.anim_id == 9 then b.anim_id = 6 end
    local reset = b.action_timer == 0
    if not reset then
      b.action_timer = b.action_timer - 1
      reset = b.action_timer == 0
    end
    if reset then
      b.xv = b.xv - flr(b.xv)
      b.anim_frame, b.hb, b.anim_id = 0, 1, 0x0A
      b.ai_state = b.ai_state + 1
    end
  elseif b.anim_id == 0x0D then
    E.boss_set_sprite(b, 0x50)
    b.flags = 0x83
    E.calc_player_boss_distance(b)
    local w = E.ent[2]
    if w and w.anim then w.anim = w.anim + 1 end
    b.phase = 5
  end
  frame_update(b)
end

local function phase4(b)
  if b.anim_id ~= 0 then
    b.phase = b.phase - 1
    b.flags = (flr(b.x) & 0xFF) >= 0x80 and 0x8B or 0xCB
    b.ai_state, b.hit_flag = 0, 0
    local _, rem = E.divide8(E.rng_get(), 3)
    b.action_timer = RANDOM_DELAY[rem]
    E.boss_set_sprite(b, 0x52)
    E.snd(0x38)
  end
  E.boss_apply_movement_physics(b)
end

local function phase5(b)
  if b.anim_id == 4 then return E.boss_activate_phase(b) end
  frame_update(b)
end

local PHASES = {E.boss_entrance_ai, phase2, phase3, phase4, phase5}
E.BOSS_AI[0] = function(b)
  local f = PHASES[b.phase]
  if f then f(b) end
end

local FLAME_YSUB, FLAME_YWHOLE = {[0] = 0x00, 0x41, 0x82, 0xC4, 0x06}, {[0] = 0x00, 0x00, 0x00, 0x00, 0x01}

E.AI[FIRE] = function(e, slot)
  if e.parent == 0 then
    local right = e.flags & 0x40 ~= 0
    if SOLID[E.tile(flr(e.x) + (right and 4 or -4), flr(e.y))] then E.free(slot) return end
    if E.vert_coll(e, 3, 4) ~= 0 then
      for t01 = 4, 1, -1 do
        local _, c = E.spawn_child(FIRE, e, slot)
        if not c then break end
        c.yv = vel(FLAME_YWHOLE[t01], FLAME_YSUB[t01])
        c.parent = 1
        c.state = 0x1F
      end
      e.flags = 0x81
      e.yv, e.xv = 0, 0
      e.state = 0x1F
      e.parent = e.parent + 1
    end
  end
  if e.parent ~= 0 then                                      -- heatman_fire_check_phase (also reached by the fall-through above)
    e.state = (e.state - 1) & 0xFF
    if e.parent == 1 then
      if e.state == 0 then
        e.yv = -e.yv
        e.parent = e.parent + 1
        e.state = 0x1F
      end
    elseif e.state == 0 then
      E.free(slot)
      return
    end
  end
  E.apply(e)
end
