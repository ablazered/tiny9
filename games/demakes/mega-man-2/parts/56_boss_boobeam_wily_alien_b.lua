local B = E.bwa
local EV = E.boss_event

local NT_HI  = {0x25, 0x25, 0x25, 0x25, 0x25, 0x25, 0x25, 0x25, 0x26, 0x26, 0x26, 0x26, 0x26, 0x26, 0x25, 0x25, 0x25, 0x25, 0x26, 0x26, 0x26, 0x26}
local NT_LO  = {0x17, 0x36, 0x56, 0x71, 0x90, 0xB0, 0xD0, 0xF0, 0x0E, 0x2E, 0x4E, 0x6E, 0x93, 0xB4, 0x90, 0xB0, 0xD0, 0xF0, 0x0E, 0x2E, 0x4E, 0x6E}
local NT_LEN = {0x04, 0x05, 0x06, 0x0B, 0x0D, 0x0D, 0x0D, 0x0D, 0x0F, 0x0E, 0x0D, 0x0C, 0x04, 0x02, 0x04, 0x04, 0x04, 0x04, 0x06, 0x07, 0x05, 0x04}
local ATTR = {0xFF, 0xAF, 0xFF, 0xBF, 0xFF, 0xFF, 0xFD, 0xFF, 0xFA, 0xEE, 0xF7, 0xBF, 0xAF, 0xFF, 0xFF, 0xFF, 0xFB, 0xFA, 0xFF, 0xFF,
          0xFF, 0xAF, 0xFF, 0xBF, 0xFF, 0xFF, 0xEE, 0xFF, 0xFA, 0xEE, 0xFB, 0xBE, 0xAF, 0xFF, 0xFF, 0xFF, 0xFB, 0xFA, 0xFF, 0xFF}
local TILES = {0x00, 0xE6, 0xE7, 0xE8, 0x00, 0x00, 0xE9, 0xEA, 0x00, 0x00, 0xEB, 0xEC, 0xED, 0xEE, 0xEF, 0xF0, 0x00, 0x00, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6,
           0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0x00, 0x00, 0x00, 0x00, 0xFC, 0x00, 0x00, 0x00, 0x00}
local TARGET = {0x0F, 0x15, 0x17, 0x35, 0x0F, 0x27, 0x17, 0x07, 0x0F, 0x15, 0x17, 0x07, 0x0F, 0x0F, 0x11, 0x2C, 0x0F, 0x0F, 0x25, 0x15}

local function palette_blend(t00, y, x)
  local p = E.pal.ram
  repeat
    local v, tg = p[x] or 0x0F, TARGET[y + 1]
    if v == 0x0F then
      p[x] = tg & 0x0F
    else
      local n = (v + 0x10) & 0xFF
      if n <= tg then p[x] = n end
    end
    x, y = x - 1, y - 1
  until x == t00
end

local function column_fill(b, x)
  local cu = E.col_update
  cu.hi, cu.lo, cu.count = NT_HI[x + 1], NT_LO[x + 1], NT_LEN[x + 1]
  for y = 0, cu.count - 1 do
    cu.tiles[y] = b.work1
    b.work1 = (b.work1 + 1) & 0xFF
  end
  b.action_timer = b.action_timer + 1
end

local function tile_row_copy(b, x)
  local cu = E.col_update
  for y = 0, 4 do cu.tiles[y] = ATTR[x + y + 1] end
  cu.count = 5
  b.action_timer = x + 5
  cu.lo = (cu.lo + 8) & 0xFF
end

local function phase1(b)
  local cu, p = E.col_update, E.pal.ram
  b.anim_frame = 0
  if b.ai_state == 0 then
    E.pal.anim_target, E.pal.anim_counter = 0, 0
    b.work1, b.work2 = 0xB0, 0
    for x = 0x0B, 0, -1 do p[4 + x] = 0x0F end
    cu.hi, cu.lo = 0x15, 0xA0
    b.action_timer = 0x52
    b.ai_state = b.ai_state + 1
  end
  local s = b.ai_state
  if s == 1 then
    B.banked_column_copy(b, 8)
    b.action_timer = b.action_timer - 1
    if b.action_timer == 0 then
      b.ai_state, b.action_timer = 2, 0
      cu.hi, cu.lo = 0x27, 0xCB
    end
    return
  end
  if s == 2 then
    local x = b.action_timer
    if x == 0x14 then
      b.ai_state, b.action_timer, b.work1 = 3, 0, 0x5C
      return
    end
    tile_row_copy(b, x)
    return
  end
  local x = b.action_timer
  if x < 0x0E then column_fill(b, x) return end
  if x < 0x13 and E.boss_fc & 3 == 0 then
    palette_blend(0x04, 0x0B, 0x0F)
    palette_blend(0x18, 0x13, 0x1F)
    b.action_timer = x + 1
    return
  end
  E.boss_health_bar_tick(b)
  if b.hp ~= E.boss_tab.MAX_HP then return end
  b.phase = b.phase + 1
  B.spawn_at(0x56, B.page(b.x) + 0xB0, B.y0() + 0x80, 0xAB)
  b.action_timer = 0x3E
end

local function hit_check(b)
  E.pal.ram[0x10] = 0x0F
  local w = B.current_weapon()
  if b.phase < 4 then
    if w == 2 or w == 5 then b.flags = b.flags | 8 end
  elseif w == 1 then
    b.flags = b.flags | 8
  end
  if E.weapon_boss_collision_check(b) then
    if b.phase < 4 then
      b.phase, b.work3, b.xv, b.ai_state = 4, 0x0C, 0, 0
    else
      E.boss_set_sprite(b, 0x74)
      b.x = B.page(b.x) + ((B.px(b.x) + 0x28) & 0xFF) + (b.x - flr(b.x))
      b.y = B.y0() + 0x57 + (b.y - flr(b.y))
      b.ai_state = 0
      local slot = E.find_entity_by_type(0x56)
      if slot then E.ent[slot] = nil end
      B.death_fade(b)
      return
    end
  elseif b.hit_result == 1 then
    E.pal.ram[0x10] = 0x30
  end
  E.dragon_apply_movement(b)
end

local function apply_facing(b, flags)
  b.flags, b.work1 = flags, flags
  hit_check(b)
  b.flags = 0x83
  b.action_timer = (b.action_timer - 1) & 0xFF
  if b.action_timer ~= 0 then return end
  b.action_timer = 0x3E
  local x0 = b.x
  b.x = b.x + 0x28
  local dist = E.calc_player_boss_distance(b)
  b.x = x0
  local hi, lo = E.divide16(0, dist, 0, 0x1A)
  local e = B.spawn_at(0x6B, B.page(b.x) + ((B.px(b.x) + 0x28) & 0xFF), B.y0() + ((B.ry(b.y) + 0x36) & 0xFF))
  if e then
    e.xv = hi + lo / 256
    if b.phase >= 4 then
      e.flags = e.flags | 0x04
      e.yv = 0
      e.xv = 1 + 0x1E / 256
    end
  end
  b.flags = 0x83
end

local function phase2(b)
  if B.px(b.x) < 0x38 then b.phase = b.phase + 1 end
  apply_facing(b, 0x83)
end

local function phase3(b)
  if B.px(b.x) >= 0x98 then b.phase = b.phase - 1 end
  apply_facing(b, 0xC3)
end

local function phase4(b)
  local cu = E.col_update
  E.boss_health_bar_tick(b)
  b.anim_frame, b.anim_id = 0, 0
  b.work3 = ((b.work3 or 0) - 1) & 0xFF
  if b.work3 == 0 then
    b.work3 = 0x0C
    local _, dx = E.divide8(E.rng_get(), 0x18)
    local _, dy = E.divide8(E.rng_get(), 0x30)
    B.spawn_at(0x6C, B.page(b.x) + ((B.px(b.x) + dx) & 0xFF), B.y0() + ((B.ry(b.y) - 0x18 + dy) & 0xFF))
  end
  if b.ai_state == 0 then
    b.type = 0x73
    cu.hi, cu.lo = 0x27, 0xCB
    b.action_timer = 0x14
    b.ai_state = b.ai_state + 1
  end
  if b.ai_state < 2 then
    local x = b.action_timer
    if x ~= 0x28 then tile_row_copy(b, x) return end
    b.action_timer, b.work2, b.ai_state = 0x0E, 0, b.ai_state + 1
  end
  local x = b.action_timer
  if x < 0x16 then
    cu.hi, cu.lo, cu.count = NT_HI[x + 1], NT_LO[x + 1], NT_LEN[x + 1]
    local t = b.work2
    for y = 0, cu.count - 1 do cu.tiles[y] = TILES[t + 1] t = t + 1 end
    b.work2 = t
    b.action_timer = x + 1
    return
  end
  if b.hp == E.boss_tab.MAX_HP then
    b.phase = b.phase + 1
    b.action_timer = 0x3E
    b.xv = 0xA3 / 256
  end
end

local function phase7(b)
  if b.ai_state ~= 0 then
    if E.py - B.y0() >= 0xE0 then
      E.boss_player_gone = true
      b.action_timer = (b.action_timer - 1) & 0xFF
      if b.action_timer == 0 then b.phase = 0xFF end
    else
      EV.player_fall(2)
    end
    return
  end
  E.picopico_palette_flash()
  local ry = B.ry(b.y)
  if ry ~= 0 then
    b.y = b.y - 0.5
    if B.ry(b.y) == 0 then b.flags = 0 end
  end
  local r = E.rng_get()
  local _, rem = E.divide8(r, 0x20)
  local c, a = (r >> 7) & 1, r
  for _ = 1, 4 do local nc = (a >> 7) & 1 a = ((a << 1) | c) & 0xFF c = nc end
  B.spawn_at(6, B.page(b.x) + (a | 0x08), B.y0() + ((rem + 0xC8) & 0xFF))
  b.action_timer = (b.action_timer + 1) & 0xFF
  if b.action_timer ~= 0xFD then return end
  for x = 0x10, 0, -1 do E.pal.ram[x] = 0x0F end
  b.ai_state = b.ai_state + 1
  EV.player_wily_end()
  b.action_timer = 0x3E
end

local PHASE = {phase1, phase2, phase3, phase4, phase2, phase3, phase7}
E.BOSS_AI[12] = function(b)
  local f = PHASE[b.phase]
  if f then f(b) end
end
E.BOSS_DEATH[12] = phase7
