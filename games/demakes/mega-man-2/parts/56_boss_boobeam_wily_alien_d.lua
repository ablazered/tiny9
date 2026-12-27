local B = E.bwa
local EV = E.boss_event
local A = B.alien

local STAGE_PAL = {0x0F, 0x20, 0x11, 0x01, 0x0F, 0x20, 0x2C, 0x1C, 0x0F, 0x20, 0x23, 0x13, 0x0F, 0x20, 0x0F, 0x0F, 0x0F}
local FADE = {0x0F, 0x20, 0x0F, 0x0F, 0x0F, 0x20, 0x0C, 0x0F, 0x0F, 0x20, 0x1C, 0x0C, 0x0F, 0x20, 0x11, 0x0C, 0x0F, 0x20, 0x11, 0x01}
local VEL_YS = {0x76, 0x00}
local VEL_YH = {0x03, 0x02}

local function flash_tick()
  if E.boss_fc & 0x0F == 0 then E.snd(0x2B) end
  local v = E.boss_fc & 4 ~= 0 and 0x0F or 0x30
  for x = 0x10, 0, -1 do E.pal.ram[x] = v end
end

local function sprite_flash()
  E.pal.ram[0x1A] = E.boss_fc & 4 ~= 0 and 0x2C or 0
end

local function phase4(b)
  flash_tick()
  if b.action_timer ~= 0 then
    B.banked_column_copy(b, 8)
    b.action_timer = b.action_timer - 1
    return
  end
  b.ai_state = b.ai_state + 1
  E.general_counter, E.general_ptr_lo = 0, 0x0F
end

local function scroll_update(b)
  EV.metatile_column_render(b.work1, b.work2)
  b.work1 = (b.work1 + 1) & 0xFF
  E.column_index = (E.column_index + 1) & 0xFF
end

local function phase5(b)
  flash_tick()
  if E.general_counter < 0x60 then B.scroll_column_render() return end
  b.ai_state = b.ai_state + 1
  b.work1, b.work2 = 0, 0x8D
  E.column_index, E.ppu_buffer_count = 0, 0
  scroll_update(b)
end

local function setup_entities(b)
  b.ai_state = b.ai_state + 1
  local page = B.page(b.x)
  EV.page_shift()
  B.cam_x_reset()
  for x = 0x10, 0, -1 do E.pal.ram[x] = STAGE_PAL[x + 1] end
  local e = B.proj_slot(14, 0x10, page + 0xE0, B.y0() + 0xA7)
  e.flags = 0x80
  e = B.proj_slot(13, 0x11, page + 0x80, B.y0() + 0x37)
  e.flags = 0x80
  local frac = b.x - flr(b.x)
  b.flags = 0x80
  b.y = B.y0() + 0x80 + (b.y - flr(b.y))
  b.x = page + 0xD8 + frac
  b.action_timer = 0x0E
  b.work2, b.work3 = 0, 0
  E.boss_set_sprite(b, 0x78)
  E.snd(0x2A)
end

local function phase6(b)
  flash_tick()
  if b.work1 & 0x3F == 0 then setup_entities(b) return end
  scroll_update(b)
end

local function phase7(b)
  sprite_flash()
  if b.work2 == 0x24 then
    b.flags = 0x84
    b.action_timer = 0
    b.xv, b.yv = 0, 0
    b.ai_state = b.ai_state + 1
    return
  end
  local f = A.advance_timer(b)
  B.apply_velocity(b, f)
end

local function phase8(b)
  sprite_flash()
  B.apply_velocity(b, 0x80)
  if E.boss_floor_collision_check(b, 0x04, 0x04) == 0 then return end
  local x = b.action_timer
  if x ~= 2 then
    b.yv = B.vel(VEL_YH[x + 1], VEL_YS[x + 1])
    b.action_timer = x + 1
    return
  end
  local s = E.ent[14]
  if s then s.flags = s.flags >> 1 end
  E.boss_set_sprite(b, 0x79)
  b.y = B.y0() + 0xA7 + (b.y - flr(b.y))
  b.x = B.page(b.x) + 0xE0 + (b.x - flr(b.x))
  b.action_timer = 0x3E
  b.work1 = 0
  b.ai_state = b.ai_state + 1
  s = E.ent[13]
  if s then s.flags = s.flags >> 1 end
  for x = 0x0F, 0, -1 do E.ent[16 + x] = nil end
  E.pal.ram[0x1E], E.pal.ram[0x1F] = 0x30, 0x15
end

local function phase9(b)
  if b.action_timer ~= 0 then
    if E.boss_fc & 7 == 0 then E.snd(0x2B) end
    E.pal.ram[0x10] = E.boss_fc & 4 ~= 0 and 0x0F or 0x30
    b.action_timer = b.action_timer - 1
    return
  end
  E.pal.ram[0x10] = 0x0F
  b.work1 = (b.work1 + 1) & 0xFF
  if b.work1 == 0x41 then
    b.ai_state = b.ai_state + 1
    E.boss_set_sprite(b, 0x7A)
    b.flags = 0x84
    b.xv = 0x50 / 256
    b.yv = B.vel(0x06, 0x53)
    return
  end
  local x = (b.work1 >> 2) & 0x1C
  for y = 0, 3 do E.pal.ram[0x0C + y] = FADE[x + y + 1] end
end

local function phase10(b)
  B.apply_velocity(b, 0x84)
  if E.boss_floor_collision_check(b, 0x0C, 0x0C) == 0 then return end
  EV.player_face(B.px(E.px) < 0xB0)
  E.boss_set_sprite(b, 0x7B)
  b.ai_state = b.ai_state + 1
  b.work1, b.work2, b.work3 = 0xFD, 0x80, 0x02
  E.snd(0x16)
end

local function phase11(b)
  E.calc_player_boss_distance(b)
  if b.work1 ~= 0 then b.work1 = b.work1 - 1 return end
  b.anim_id, b.anim_frame = 0, 0
  b.work2 = (b.work2 - 1) & 0xFF
  if b.work2 ~= 0 then return end
  b.work3 = (b.work3 - 1) & 0xFF
  if b.work3 ~= 0 then return end
  b.phase = 0xFF
end

local SUB = {phase4, phase5, phase6, phase7, phase8, phase9, phase10, phase11}
local function phase3(b)
  local s = b.ai_state
  if s == 0 then
    local cu = E.col_update
    cu.lo, cu.hi = 0xE0, 0x0F
    b.work2, b.work1 = 0, 0x94
    b.action_timer = 0x80
    b.ai_state, s = 1, 1
    E.snd(0xFF)
    b.flags = b.flags >> 1
  end
  local f = SUB[s]
  if f then f(b) end
end

local PHASE = {A.phase1, A.phase2, phase3, phase4, phase5, phase6, phase7, phase8, phase9, phase10, phase11}
E.BOSS_AI[13] = function(b)
  for i = 13, 14 do
    local e = E.ent[i]
    if e and e.flags & 0x80 ~= 0 then E.sprite_step(e, "S", e.type) end
  end
  local f = PHASE[b.phase]
  if f then f(b) end
end
E.BOSS_DEATH[13] = phase3

local ADJUST = {[0] = 3, 2}
E.AI[0x70] = function(e)
  e.frame = 0
  e.x = B.page(e.x) + ((B.px(e.x) + (ADJUST[e.anim] or 0)) & 0xFF) + (e.x - flr(e.x))
end
