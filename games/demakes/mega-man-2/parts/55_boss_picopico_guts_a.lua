E.pal = E.pal or {ram = {}, anim = {}}
E.attr = E.attr or {count = 0, hi = {}, lo = {}}

local function y0() local _, _, y = World.band() return y end
local function page(x) return flr(x / 256) * 256 end
local function frac(v) return v - flr(v) end
local function signed(v) return v >= 128 and v - 256 or v end

local SOLID = {[0] = 0, 1, 0, 1, 0, 1, 1, 1, 1}
E.check_vert_tile_collision = E.check_vert_tile_collision or function(e, t1, t2)
  local px, py = flr(e.x), flr(e.y)
  local down = e.yv < 0
  local probe = down and py + t2 or py - t2
  if SOLID[E.tile(px + t1, probe)] + SOLID[E.tile(px - t1, probe)] == 0 then return 0 end
  if down then e.y = py - (probe & 15) else e.y = py + 16 - (probe & 15) end
  if e.flags & 4 ~= 0 then e.yv = -1 + 0xC0 / 256 end
  return 1
end

E.picopico_palette_flash = E.picopico_palette_flash or function()
  local x = 0x0F
  if E.boss_fc & 7 == 0 then E.snd(0x2B) x = 0x30 end
  E.pal.ram[0x10] = x
end

local function metatile_render(px, pg, py)
  local x = E.attr.count
  local t0B = (pg & 1 ~= 0) and 9 or 8
  local a = py & 0xF8
  for _ = 1, 2 do
    local c = a >> 7
    a = (a << 1) & 0xFF
    t0B = ((t0B << 1) | c) & 0xFF
  end
  E.attr.lo[x + 1] = a | (px >> 3)
  E.attr.hi[x + 1] = t0B
end

local function phase1(b)
  if b.action_timer == 0 then
    b.action_timer = 1
    E.snd(0x0B)
  end
  E.boss_health_bar_tick(b)
  if b.hp ~= E.boss_tab.MAX_HP then return end
  b.ai_state = 0x6F
  b.phase = b.phase + 1
  b.action_timer = 0
end

local SPAWN_IDX = {0, 0, 0, 8, 16, 0, 0, 16, 8, 0, 16, 16, 0, 16}
local Y_POS = {0x57, 0x57, 0x87, 0x87, 0xB7, 0xB7, 0x27, 0xC7, 0x27, 0xC7, 0x77, 0x77, 0x37, 0x37, 0x27, 0xC7,
               0x27, 0xC7, 0xA7, 0xA7, 0x27, 0xC7, 0x27, 0xC7, 0x97, 0x97, 0x27, 0xC7}
local X_POS = {0x28, 0xD8, 0x28, 0xD8, 0x28, 0xD8, 0x58, 0x68, 0xB8, 0xA8, 0x28, 0xD8, 0x28, 0xD8, 0xA8, 0x98,
               0x38, 0x48, 0x28, 0xD8, 0x68, 0x58, 0xC8, 0xB8, 0x28, 0xD8, 0x48, 0x38}
local PHASE_ID = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3}
local SPAWN_DATA = {0x00, 0x00, 0x01, 0x01, 0xCB, 0x8B, 0x50, 0x50,
                    0xFF, 0x01, 0x00, 0x00, 0xCB, 0x8B, 0x50, 0x50,
                    0xFF, 0x01, 0x00, 0x00, 0x8B, 0xCB, 0x50, 0x50}

local function spawn_phase(b)
  b.ai_state = (b.ai_state - 1) & 0xFF
  if b.ai_state ~= 0 then return end
  b.ai_state = 0x1F
  if E.find_entity_by_type(0x6A) then return end
  local y = SPAWN_IDX[b.action_timer + 1]
  local t01 = b.action_timer * 2
  for k = 0, 1 do
    local _, e = E.spawn_entity_from_boss(0x6A)
    if e then
      e.y = y0() + Y_POS[t01 + 1] + frac(e.y)
      e.x = page(e.x) + X_POS[t01 + 1] + frac(e.x)
      e.state = PHASE_ID[t01 + 1]
      e.yv = signed(SPAWN_DATA[y + k + 1]) + frac(e.yv)
      e.xv = SPAWN_DATA[y + 2 + k + 1] + frac(e.xv)
      e.flags = SPAWN_DATA[y + 4 + k + 1]
      e.parent = SPAWN_DATA[y + 6 + k + 1]
    end
    t01 = t01 + 1
  end
  local t0C = b.action_timer * 2
  while true do
    metatile_render(X_POS[t0C + 1] & 0xF0, flr(E.px / 256), Y_POS[t0C + 1])
    if E.attr.count ~= 0 then break end
    E.attr.count = E.attr.count + 1
    t0C = t0C + 1
  end
  E.attr.count = 0x82
  b.action_timer = b.action_timer + 1
  if b.action_timer ~= 0x0E then return end
  b.phase = b.phase + 1
end

local function phase3(b)
  if b.hp ~= 0 then return end
  b.action_timer = 0xBB
  b.hit_count = (b.hit_count + 1) & 0xFF
  E.snd(0xFF)
end

local PHASE = {phase1, spawn_phase, phase3}
E.BOSS_AI[9] = function(b)
  local f = PHASE[b.phase]
  if f then f(b) end
end

local function fallback(b)
  if b.action_timer ~= 0 then
    b.action_timer = b.action_timer - 1
    if b.action_timer ~= 0 then return E.picopico_palette_flash() end
    b.work1 = 0x80
  end
  E.pal.ram[0x10] = 0x0F
  E.fortress_post_defeat(b)
end
E.BOSS_DEATH[9] = fallback
E.BOSS_DEATH[11] = E.BOSS_DEATH[11] or fallback

local TIMER  = {0x3E, 0x1F, 0x1F, 0x1F}
local TARGET = {0x0100, 0x0168, 0x0200, 0x0280}

local function main_ai(e)
  local ry = flr(e.y) - y0()
  local stop = e.plat_y ~= 0
  if not stop then
    e.parent = (e.parent - 1) & 0xFF
    local px = flr(e.x) & 0xFF
    if e.parent == 0 or px < 0x30 or px >= 0xD0 or ry < 0x30 or ry >= 0xC0 then
      e.plat_y = 1
      e.parent = 0x3E
      stop = true
    end
  end
  if stop then
    e.xv, e.yv = 0, 0
    e.parent = (e.parent - 1) & 0xFF
    if e.parent == 0 then
      e.flags = 0x83
      e.hb = 1
      e.plat_y = 0
      e.parent = TIMER[e.state + 1]
      E.calc_velocity_toward_player(e, TARGET[e.state + 1])
    end
  end
  if e.anim == 6 then e.anim = 4 end
  if E.apply(e) then
    local b = E.boss
    b.hp = (b.hp - 2) & 0xFF
  end
end

E.AI[0x6A] = function(e, slot)
  if e.anim == 0 then
    e.frame = 0
    e.parent = (e.parent - 1) & 0xFF
    if e.parent ~= 0 then E.apply(e) return end
    if e.flags & 0x40 == 0 then
      e.flags = e.flags >> 1
      E.free(slot)
      return
    end
    e.x = e.x + 8
    e.anim = e.anim + 1
    e.plat_y = 1
    e.parent = 0x0F
  end
  main_ai(e)
end

E.AI[0x6B] = function(e, slot)
  if E.boss.phase < 4 then
    e.yv = e.yv + 0x40 / 256
  elseif E.check_vert_tile_collision(e, 7, 8) ~= 0 then
    e.yv = 4 + 0x78 / 256
  end
  E.apply(e)
end
