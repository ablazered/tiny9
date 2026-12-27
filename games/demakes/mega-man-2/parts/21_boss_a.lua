local ctx = {}
local TB = {}

local MAX_HP = 0x1C

local T_FLAGS  = {0x83, 0x83, 0x83, 0x83, 0x83, 0x83, 0x83, 0x83, 0x8B, 0x00, 0x00, 0x00, 0x83, 0x00}
local T_X      = {0xC8, 0xC8, 0xC8, 0xC8, 0xC8, 0xC8, 0xC8, 0xC8, 0x70, 0xC8, 0xFF, 0xC8, 0x78, 0xB4}
local T_Y      = {0x28, 0x28, 0x30, 0x28, 0x28, 0x28, 0x28, 0x28, 0x6B, 0x10, 0x4B, 0x10, 0x77, 0x7C}
local T_TYPE   = {0x50, 0x66, 0x6C, 0x60, 0x54, 0x5A, 0x63, 0x69, 0x70, 0x50, 0x71, 0x50, 0x72, 0x75}
local T_HB     = {0x01, 0x09, 0x09, 0x01, 0x01, 0x01, 0x01, 0x01, 0x0D, 0x01, 0x01, 0x01, 0x00, 0x01}
local T_XVSUB  = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x60, 0, 0xC4, 0}
local T_YVHI   = {0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0, 0, 0, 0, 0, 0}
local SPAWN_TIMER  = {0x0F, 0x0F, 0x0F, 0x0F, 0x1E, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F}
local SPAWN_ENABLE = {0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}
E.boss_tab = {SPAWN_TIMER = SPAWN_TIMER, SPAWN_ENABLE = SPAWN_ENABLE, MAX_HP = MAX_HP}

E.BOSS_AI = E.BOSS_AI or {}
E.BOSS_DEATH = E.BOSS_DEATH or {}
E.boss_state_flag = 0
E.boss_mode_flag = 0
E.beaten_lo, E.beaten_hi = 0, 0

E.boss_event = E.boss_event or {
  on_start = function(id) end,
  on_defeat = function(id, mask_lo, mask_hi) end,
  on_rush_defeat = function(id) end,
  on_time_stop_end = function() end,
  player_teleport_start = function() end,
  player_teleport_ready = function() return true end,
  player_rise = function(dy)
    local p = ctx.p
    if not p then return true end
    p.y = p.y - dy
    local _, _, y0 = World.band()
    return E.py - dy - y0 < 0
  end,
}

local link0 = E.link
function E.link(c)
  ctx = c
  E.boss_c = c
  link0(c)
  TB.rx, TB.ry = data("hb_range_x"), data("hb_range_y")
  TB.contact, TB.range_off = data("boss_contact"), data("weapon_range_off")
  TB.w = {[0] = data("wdmg_base"), [1] = data("wdmg_atomic_fire"), [2] = data("wdmg_air_shooter"), [3] = data("wdmg_leaf_shield"),
          [4] = data("wdmg_bubble_lead"), [5] = data("wdmg_quick_boomerang"), [7] = data("wdmg_metal_blade"), [8] = data("wdmg_crash_bomber")}
  E.boss_tab.rx, E.boss_tab.ry, E.boss_tab.contact, E.boss_tab.range_off, E.boss_tab.w = TB.rx, TB.ry, TB.contact, TB.range_off, TB.w
end

local ALIAS = {state = "ai_state", anim = "anim_id", frame = "anim_frame"}
local MT = {
  __index = function(t, k) local a = ALIAS[k] if a then return rawget(t, a) end end,
  __newindex = function(t, k, v) rawset(t, ALIAS[k] or k, v) end,
}

E.boss_fc = 0

local function boss_init(id)
  local x0, _, y0 = World.band()
  local page = flr(E.win / 256) * 256
  local i = id + 1
  local xv = T_XVSUB[i] / 256
  local yvh = T_YVHI[i]
  local b = {
    id = id, type = T_TYPE[i], flags = T_FLAGS[i], hb = T_HB[i],
    x = page + T_X[i], y = y0 + T_Y[i], xv = xv, yv = yvh >= 128 and yvh - 256 or yvh,
    ai_state = 0, anim_id = 0, anim_frame = 0, hp = 0, hit_timer = 0, hit_count = 0, action_timer = 0, phase = 1,
    hit_flag = 0, spawn_timer = 0, work1 = 0, work2 = 0, hit_result = 0, contact = 0, parent = 0, timer = 0, hit = 0,
  }
  return setmetatable(b, MT)
end
E.boss_init = boss_init

function E.boss_start(id, x, y)
  local b = boss_init(id)
  if x then b.x = x end
  if y then b.y = y end
  E.boss, E.ent[1] = b, b
  E.boss_state_flag = 0
  E.boss_defeating = false
  E.boss_event.on_start(id)
  return b
end

function E.boss_lock()
  local b = E.boss
  return b ~= nil and (b.phase == 1 or E.boss_state_flag ~= 0)
end

function E.boss_bar()
  local b = E.boss
  if not b or b.phase == 0 then return nil end
  return b.hp, (b.id == 8 or b.id == 13) and 1 or 3
end

function E.divide8(t01, t02)
  local t03, t04 = 0, 0
  if (t01 | t02) == 0 then return 0, 0 end
  for _ = 1, 8 do
    local c1 = (t03 >> 7) & 1; t03 = (t03 << 1) & 0xFF
    local c2 = (t01 >> 7) & 1; t01 = ((t01 << 1) | c1) & 0xFF
    t04 = ((t04 << 1) | c2) & 0xFF
    local d = t04 - t02
    if d >= 0 then t04 = d; t03 = t03 + 1 end
  end
  return t03, t04
end

function E.divide16(t0A, t0B, t0C, t0D)
  local t10, t11 = 0, 0
  if (t0A | t0B | t0C | t0D) == 0 then return 0, 0 end
  for _ = 1, 16 do
    local c1 = (t10 >> 7) & 1; t10 = (t10 << 1) & 0xFF
    local c2 = (t0A >> 7) & 1; t0A = ((t0A << 1) | c1) & 0xFF
    local c3 = (t0B >> 7) & 1; t0B = ((t0B << 1) | c2) & 0xFF
    t11 = ((t11 << 1) | c3) & 0xFF
    local d = t0B - t0C
    local r = t11 - t0D - (d < 0 and 1 or 0)
    if r >= 0 then t11 = r; t10 = (t10 + 1) & 0xFF end
  end
  return t0A, t10
end

function E.calc_player_boss_distance(b)
  b.flags = b.flags & 0xBF
  local d = flr(b.x) - flr(E.px)
  if d >= 0 then return d end
  b.flags = b.flags | 0x40
  return -d
end

function E.find_entity_by_type(t)
  for i = 31, 16, -1 do
    local e = E.ent[i]
    if e and e.type == t and e.flags & 0x80 ~= 0 then return i, e end
  end
end

function E.spawn_entity_from_boss(t)
  local b = E.boss
  return E.spawn(t, b.x, b.y, 1)
end

function E.spawn_entity_init_type(rel, t)
  local b = E.boss
  E.ent[16 + rel] = nil
  local slot, e = E.spawn(t, b.x, b.y, 1)
  if e and slot ~= 16 + rel then E.ent[16 + rel], E.ent[slot] = e, nil; slot = 16 + rel end
  return slot, e
end

function E.boss_set_sprite(b, t)
  b.type, b.anim_frame, b.anim_id = t, 0, 0
end

function E.boss_health_bar_tick(b)
  if E.boss_fc & 3 ~= 0 or b.hp == MAX_HP then return end
  b.hp = b.hp + 1
  E.snd(0x28)
end

function E.boss_ai_frame(b)
  local id = b.id
  if E.time_stopped and SPAWN_TIMER[id + 1] ~= 0 then
    return E.boss_spawn_check(b)
  end
  if b.phase >= 0x80 then return E.enemy_ai_fallback(b) end
  local ai = E.BOSS_AI[id]
  if ai then ai(b) end
end

function E.boss_update()
  E.boss_fc = (E.boss_fc + 1) & 0xFF
  local b = E.boss
  if not b or b.phase == 0 then return end
  E.boss_ai_frame(b)
  E.boss_defeat_check(b)
  E.boss_sprite_tick(b)
end
