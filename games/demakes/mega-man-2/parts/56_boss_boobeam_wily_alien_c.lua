local B = E.bwa
B.alien = B.alien or {}
local A = B.alien

local PART_Y  = {0x34, 0x34, 0x64, 0x94, 0xB4, 0xD4, 0x24, 0x44, 0x54, 0x74, 0x84, 0xB4, 0xC4}
local PART_XF = {0x20, 0xB0, 0xD0, 0x70, 0x40, 0xF0, 0xD1, 0x51, 0x01, 0xA1, 0x31, 0xE1, 0x11}
local PAL = {0x30, 0x38, 0x16, 0x0F, 0x16, 0x30, 0x30, 0x0F, 0x16, 0x38, 0x38, 0x0F, 0x16, 0x38, 0x29, 0x0F,
             0x16, 0x38, 0x29, 0x0F, 0x16, 0x29, 0x19, 0x0F, 0x16, 0x29, 0x19}
A.PAL = PAL
local MOVE_YS = {0xB9, 0x19, 0x00, 0xE7, 0x47, 0xE7, 0x00, 0x19}
local MOVE_YH = {0xFE, 0xFF, 0x00, 0x00, 0x01, 0x00, 0x00, 0xFF}
local MOVE_XS = {0x00, 0xE7, 0x47, 0xE7, 0x00, 0xE7, 0x47, 0xE7}
local MOVE_XH = {0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00}

function A.movement_pattern(b)
  local a = b.work2
  local x = a & 7
  b.yv = B.vel(MOVE_YH[x + 1], MOVE_YS[x + 1])
  b.xv = B.vel(MOVE_XH[x + 1], MOVE_XS[x + 1])
  local f = a & 8 ~= 0 and 0xC3 or 0x83
  b.flags = f
  return f
end

function A.advance_timer(b)
  b.action_timer = (b.action_timer - 1) & 0xFF
  if b.action_timer == 0 then
    b.work2 = (b.work2 + 1) & 0xFF
    b.action_timer = E.boss_tab.MAX_HP
  end
  return A.movement_pattern(b)
end

local function phase1(b)
  local cu = E.col_update
  B.slot_move(E.ent[14])
  if b.ai_state == 0 then
    B.proj_slot(14, 0x0F, B.page(E.px) + 0xB4, B.y0() + 0x08)
    b.action_timer = 0x7D
    E.pal.anim_target, E.pal.anim_counter = 0, 0
    b.ai_state = b.ai_state + 1
  end
  if b.ai_state < 2 then
    local s = E.ent[14]
    if s.flags & 0x80 ~= 0 then
      local ry = B.ry(s.y)
      if ry < 0x90 then return end
      b.flags = 0x83
      if ry < 0xE0 then return end
      s.flags = s.flags >> 1
      return
    end
    b.action_timer = (b.action_timer - 1) & 0xFF
    if b.action_timer ~= 0 then return end
    for x = 2, 0, -1 do E.pal.ram[0x19 + x] = PAL[x + 1] end
    b.ai_state = b.ai_state + 1
    E.boss_set_sprite(b, 0x76)
    return
  end
  if b.ai_state == 2 then
    if b.anim_id ~= 3 then return end
    b.anim_frame = 0
    local x = b.action_timer < 0x7D and 0x0A or 0x12
    if b.action_timer & 4 ~= 0 then x = x + 8 end
    for y = 7, 0, -1 do E.pal.ram[0x18 + y] = PAL[x - (7 - y) + 1] end
    b.action_timer = (b.action_timer + 1) & 0xFF
    if b.action_timer == 0xFD then
      b.ai_state = b.ai_state + 1
      E.boss_set_sprite(b, 0x77)
    end
    return
  end
  if B.px(b.x) ~= 0xD8 then b.x = b.x + 0.5 end
  E.boss_health_bar_tick(b)
  if b.hp ~= E.boss_tab.MAX_HP then return end
  b.phase = b.phase + 1
  b.action_timer = 0x0E
  b.work1, b.work2 = 0x3E, 0
  E.pal.ram[0x09] = 0x30
  local page = B.page(b.x)
  local frac = b.x - flr(b.x)
  for x = 0x0C, 0, -1 do
    local _, e = E.spawn_entity_init_type(x, 0x70)
    if e then
      e.y = B.y0() + PART_Y[x + 1]
      e.x = page + ((PART_XF[x + 1] & 0xF0) | 0x04) + frac
      e.misc = PART_XF[x + 1] & 0x0F
    end
  end
end

local function phase2(b)
  A.advance_timer(b)
  E.boss_check_weapon_hit(b)
  local x = 0x0F
  if b.hit_result == 1 then
    if b.hit_count ~= 0 then
      b.ai_state = 0
      b.phase = b.phase + 1
      return
    end
    x = 0x30
  end
  E.pal.ram[0x10] = x
  B.cam_x_add(0x60, 0x01, true)
  E.calc_player_boss_distance(b)
  b.work1 = (b.work1 - 1) & 0xFF
  if b.work1 ~= 0 then return end
  b.work1 = 0x3E
  local _, e = E.spawn_entity_from_boss(0x6F)
  if e then E.calc_velocity_toward_player(e, 0x0400) end
end
A.phase1, A.phase2 = phase1, phase2
