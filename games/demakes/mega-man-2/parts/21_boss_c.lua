local MAX_HP = E.boss_tab.MAX_HP
E.boss_anim_basic = true

local PROBE_X = {0x09, 0x0C, 0x0F, 0x0A, 0x09, 0x09, 0x08, 0x08}
local PROBE_Y = {0x0C, 0x10, 0x10, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C}
local TRANS   = {0x0F, 0x0F, 0x0B, 0x05, 0x09, 0x07, 0x05, 0x03}
local ACTIVE_SPRITE = {0x51, 0x67, 0x6D, 0x61, 0x55, 0x5C, 0x64, 0x6A}
E.boss_tab.TRANS = TRANS

function E.boss_activate_phase(b)
  b.phase, b.action_timer, b.ai_state = 2, 0, 0
  E.boss_set_sprite(b, ACTIVE_SPRITE[b.id + 1])
end

function E.boss_entrance_ai(b)
  local i = b.id + 1
  if b.ai_state == 0 then
    if E.boss_floor_collision_check(b, PROBE_X[i], PROBE_Y[i]) == 0 then
      b.anim_id, b.anim_frame = 0, 0
      return E.boss_apply_movement_physics(b)
    end
    b.yv = 0
    b.ai_state = b.ai_state + 1
  end
  if b.anim_id ~= TRANS[i] then return E.boss_apply_movement_physics(b) end
  b.anim_frame = 0
  if b.hp ~= MAX_HP then
    if E.boss_fc & 3 == 0 then b.hp = b.hp + 1 E.snd(0x28) end
    return
  end
  E.boss_activate_phase(b)
end

local OY = {-8, 8, -5, 5, 0, 0, 5, -5}
local OX = {0, 0, -5, 5, -5, 8, -5, 5}

local XVW = {0, 2, 0, 2, 1, 1, 1, 1, 0, 0, 0, 0}
local XVS = {0, 0, 0, 0, 0x60, 0x60, 0x60, 0x60, 0, 0xC0, 0, 0xE0}
local YVW = {2, 0, -2, 0, 1, -2, -2, 1, 0, 0, -1, 0}
local YVS = {0, 0, 0, 0, 0x60, 0xA0, 0xA0, 0x60, 0xC0, 0, 0x40, 0}
local FLG = {0, 0x40, 0, 0, 0x40, 0x40, 0, 0, 0, 0x40, 0, 0}
function E.explosion_array_setup(x, y, t)
  for i = 0, 11 do
    E.ent[16 + i] = nil
    local slot, e = E.spawn(t, x, y)
    if e then
      if slot ~= 16 + i then E.ent[16 + i], E.ent[slot] = e, nil end
      e.flags = 0x80 | FLG[i + 1]
      e.xv, e.yv = XVW[i + 1] + XVS[i + 1] / 256, YVW[i + 1] + YVS[i + 1] / 256
      e.anim, e.frame = 0, 0
    end
  end
end

local function reset_sound_state(b)
  b.hit_count, b.work1, b.work2, b.hit_timer = 0, 0, 0, 0
  E.time_stopped = false
  b.phase = 0xFE
end

local function fortress_post_defeat(b)
  local ev = E.boss_event
  b.flags = b.flags >> 1
  local t = b.work1
  if t < 0xFD then b.work1 = t + 1 return end
  if t == 0xFD then
    b.work1, b.work2 = t + 1, 0xFD
    E.snd(0x15)
    return
  end
  if t == 0xFE then
    b.work2 = b.work2 - 1
    if b.work2 ~= 0 then return end
    b.work1, b.work2 = 0xFF, 0xD0
  end
  local dec = true
  if b.work2 >= 0x40 then
    if b.work2 == 0x40 then
      b.work2 = 0x3F
      ev.player_teleport_start()
      E.snd(0x3A)
      dec = false
    end
  else
    dec = false
  end
  if not dec then
    if not ev.player_teleport_ready() then return end
    if not E.boss_player_gone then
      if not ev.player_rise(8) then return end
      E.boss_player_gone = true
    end
  else
  end
  b.work2 = b.work2 - 1
  if b.work2 == 0 then b.phase = 0xFF end
end

local function fortress_enemy_no_boss(b)
  b.anim_frame = 0
  local t = b.work1
  if t >= 0x10 then return fortress_post_defeat(b) end
  if t & 1 == 0 then
    local t02 = t & 7
    for x = 1, 0, -1 do
      local slot, e = E.spawn_entity_init_type(x, 0x60)
      if e then
        e.x, e.y = b.x + OX[t02 + 1], b.y + OY[t02 + 1]
        e.misc = 1
      end
      t02 = t02 + 1
    end
  end
  b.work1 = b.work1 + 1
  if b.work1 ~= 0x10 then return end
  E.explosion_array_setup(b.x, flr(b.y), 0x60)
  E.snd(0x41)
  E.snd(0xFF)
  if (E.boss_stage or b.id) ~= 0x0C then return end
  local _, e = E.spawn_entity_init_type(0x0E, 0x76)
  if e then
    e.hitbox_h_lo, e.flags = 2, 0x85
    e.drop_flag = (e.drop_flag or 0) + 1
  end
  if E.boss_mode_flag == 0xFF then return end
  b.flags = b.flags >> 1
  b.phase = 0
end

function E.enemy_ai_fallback(b)
  if b.id >= 8 then
    local f = E.BOSS_DEATH[b.id]
    if f then f(b) end
    return
  end
  fortress_enemy_no_boss(b)
end

local MASK_LO = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80}
local MASK_HI = {0x01, 0x02, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00}

function E.boss_defeat_check(b)
  local stage = E.boss_stage or b.id
  if b.hit_count ~= 0 then
    if stage == 0x0C and E.boss_mode_flag ~= 0xFF then        -- refight room of Wily 5: no victory sequence
      for i = 16, 31 do E.ent[i] = nil end
      reset_sound_state(b)
      local x0, _, y0 = World.band()
      local _, e = E.spawn_entity_init_type(0x0F, 0x7D)
      if e then e.x, e.y = flr(E.win / 256) * 256 + 0x20, y0 + 0xAB end
      E.boss_event.on_rush_defeat(b.id)
    else
      reset_sound_state(b)
      E.boss_state_flag = E.boss_state_flag + 1
      E.boss_defeating = true
      E.boss_player_gone = false
    end
  end
  if E.boss_defeating and b.phase == 0xFF then
    E.boss_defeating = false
    E.boss_state_flag = 0
    local lo, hi
    if stage < 8 then
      lo, hi = MASK_LO[stage + 1], MASK_HI[stage + 1]
      E.beaten_lo, E.beaten_hi = E.beaten_lo | lo, E.beaten_hi | hi
    end
    b.phase = 0
    E.ent[1] = nil
    E.boss_event.on_defeat(b.id, lo, hi)
  end
end

function E.boss_sprite_tick(b)
  if b.hit_timer > 0 then b.hit_timer = b.hit_timer - 1 end
  if E.boss_anim_basic and b.phase == 1 and b.ai_state ~= 0 and b.id < 8 and b.anim_id < TRANS[b.id + 1] then
    b.anim_tick = (b.anim_tick or 0) + 1
    if b.anim_tick & 3 == 0 then b.anim_id = b.anim_id + 1 end
  end
end

local PAL = {0x20, 0x15, 0x0F, 0x20, 0x20, 0x0F, 0x10,
  0x02, 0x17, 0x14, 0x11, 0x0E, 0x31, 0x14, 0x0F, 0x21, 0x13, 0x01, 0x11,
  0x11, 0x01, 0x11, 0x11, 0x11, 0x68, 0x78, 0x88, 0x88, 0xA8, 0x68, 0x78, 0x98, 0x98, 0xB8, 0x68,
  0x78, 0x98, 0x98, 0xA8, 0x58, 0x68, 0x88, 0xA8, 0xB8,
  0x68, 0x78, 0x78, 0x88, 0xA8, 0xB8, 0xA8, 0x88, 0xB8, 0xB8, 0xA8, 0xB8, 0x98, 0xB8, 0xA8, 0x98,
  0xB8, 0x98, 0xB8, 0xA8, 0xB8, 0x88, 0x98, 0x88, 0xB8, 0xB8, 0x88, 0xA8, 0xA8, 0x98}
local ANIM0, XTAB0, YTAB0 = 8, 20, 45

E.pal = E.pal or {ram = {}, anim = {}}

local function boss_set_palette(y)
  for x = 2, 0, -1 do
    local v = PAL[y + 1 - (2 - x)]
    E.pal.ram[0x09 + x] = v
    E.pal.anim[0x09 + x], E.pal.anim[0x19 + x], E.pal.anim[0x29 + x] = v, v, v
  end
end

local function boss_spawn_debris(e, slot)
  local t02 = e.cnt * 5
  local page = e.scr
  for _ = 1, 5 do
    local s, c = E.spawn(6, e.x, e.y, slot)
    if not c then break end
    c.y = PAL[YTAB0 + t02]
    local px = PAL[XTAB0 + t02]
    if page ~= 9 then px = (px - 0x20) & 0xFF end
    c.x = page * 256 + px
    if c.x < E.win or c.x >= E.win + 256 then E.ent[s] = nil end
    t02 = t02 + 1
  end
  E.snd(0x2B)
end

E.AI[0x0F] = function(e, slot)
  e.cnt, e.tmr = e.cnt or 0, e.tmr or 0
  if e.cnt == 0 then
    if (e.state or 0) ~= 0 then boss_set_palette(e.state == e.hp and 2 or 5) end
    e.state = e.hp
    e.scr = flr(e.x / 256)
    E.apply(e)
    if E.ent[slot] ~= e or e.hp ~= 0 then return end
    e.flags, e.type = 0xA0, 0x0F                                 -- Undo the conversion by E.collide: this entity is the boss death effect.
    for _, t in ipairs({0x02, 0x10}) do
      local s, c = E.find_entity_by_type(t)
      if c then E.ent[s] = nil end
    end
    e.cnt, e.tmr = 0x0E, 0x06
    return
  end
  e.tmr = (e.tmr - 1) & 0xFF
  local y
  if e.cnt >= 5 then
    if e.tmr ~= 0 then boss_set_palette(2) return end
    y = 5
  else
    if e.tmr ~= 0 then return end
    y = PAL[ANIM0 + e.cnt]
  end
  e.tmr = 9
  boss_set_palette(y)
  if e.cnt < 6 then boss_spawn_debris(e, slot) end
  e.cnt = e.cnt - 1
  if e.cnt == 0 then e.flags = e.flags >> 1 E.ent[slot] = nil end
end
