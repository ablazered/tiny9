local D = E.dragon or {}
E.dragon = D
E.pal = E.pal or {ram = {}, anim = {}}
E.col_update = E.col_update or {hi = 0, lo = 0, count = 0, tiles = {}}
E.boss_event.column_copy = E.boss_event.column_copy or function(bank) end

local function y0() local _, _, y = World.band() return y end
function D.ry(v) return flr(v) - y0() end
function D.px(v) return flr(v) & 0xFF end
function D.page(x) return flr(x / 256) * 256 end
local function nametable_select() return D.page(E.win) end
local function pal() return E.pal.ram end
local function whole(v) return flr(v) & 0xFF end
local function sub(v) return flr((v - flr(v)) * 256) end
function D.set_xvel_whole(e, w) e.xv = w + (e.xv - flr(e.xv)) end
E.seed = E.seed or 0x4D
E.rng_get = E.rng_get or function()
  local f = (E.frame or 0)
  if E.rng_f ~= f then
    E.rng_f = f
    E.seed = ((((flr(E.px * 256) & 0xFF) ~ E.seed) + f) >> 1) & 0xFF
  end
  return E.seed
end

function D.scan(t, fn)
  for y = 15, 0, -1 do
    local e = E.ent[16 + y]
    if e and e.type == t and e.flags & 0x80 ~= 0 then fn(e, 16 + y) end
  end
end

-- Phase 1 does not lock input. Only the defeat sequence locks input.
local lock0 = E.boss_lock
function E.boss_lock()
  local b = E.boss
  if b and b.id == 8 and b.phase == 1 then return E.boss_state_flag ~= 0 end
  return lock0()
end

local cam = {xs = 0, xo = 0, xh = 0, ys = 0, yo = 0}
E.cam = cam
E.cam_dx, E.cam_dy = 0, 0
local function cam_publish()
  local dx = cam.xh * 256 + cam.xo
  E.cam_dx = dx >= 0x8000 and dx - 0x10000 or dx
  E.cam_dy = cam.yo
end
function E.cam_reset()
  cam.xs, cam.xo, cam.xh, cam.ys, cam.yo = 0, 0, 0, 0, 0
  cam_publish()
end

local COL_HI  = {0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22}
local COL_LO  = {0x4B, 0x69, 0x87, 0xA6, 0xC5, 0xE5, 0xEE, 0x04, 0x24, 0x44, 0x64, 0x84, 0xA4, 0xC5, 0xE6}
local COL_LEN = {0x03, 0x06, 0x08, 0x0A, 0x0B, 0x05, 0x02, 0x07, 0x07, 0x08, 0x08, 0x08, 0x08, 0x07, 0x03}
local ATTR    = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x5F, 0xFF, 0xF3, 0xFF, 0x55, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}

local function clear_attr(b)
  local cu = E.col_update
  for x = 0x1F, 0, -1 do cu.tiles[x] = 0 end
  cu.count = 0x20
  local lo = cu.lo + 0x20
  cu.hi = (cu.hi + (lo > 0xFF and 1 or 0)) & 0xFF
  cu.lo = lo & 0xFF
  b.action_timer = (b.action_timer - 1) & 0xFF
  if b.action_timer ~= 0 then return end
  b.phase = b.phase + 1
  b.ai_state = 0
end

local function phase1(b)
  local cu = E.col_update
  if b.ai_state == 0 then
    E.boss_event.column_copy(0x09)
    b.action_timer = (b.action_timer + 1) & 0xFF
    if b.action_timer ~= 0x40 then return end
    b.ai_state = b.ai_state + 1
    b.action_timer = 0
    b.work1 = 0x80
    return
  end
  if b.ai_state == 1 then
    local x = b.action_timer
    cu.hi, cu.lo, cu.count = COL_HI[x + 1], COL_LO[x + 1], COL_LEN[x + 1]
    for y = 0, cu.count - 1 do
      cu.tiles[y] = b.work1
      b.work1 = (b.work1 + 1) & 0xFF
    end
    x = x + 1
    b.action_timer = x
    if x ~= 0x0F then return end
    b.ai_state = b.ai_state + 1
    b.action_timer = 0
    return
  end
  if b.ai_state == 2 then
    local x = b.action_timer
    if x ~= 0x10 then
      cu.hi = 0x23
      cu.lo = (x * 2 + 0xD0) & 0xFF
      for y = 0, 3 do cu.tiles[y] = ATTR[x + 1] x = x + 1 end
      cu.count = 4
      b.action_timer = x
      return
    end
    b.ai_state = b.ai_state + 1
    cu.hi, cu.lo = 0x23, 0xE0
    b.action_timer = 0x1E
  end
  clear_attr(b)
end

local DRAGON_PALETTE = {0x0F, 0x30, 0x29, 0x19, 0x0F, 0x27, 0x11, 0x19, 0x0F, 0x11, 0x29, 0x19, 0x0F, 0x27, 0x29, 0x19}

local function boss_init_in_place(b)
  local n = E.boss_init(b.id)
  for _, k in ipairs({"flags", "x", "y", "type", "hb", "xv", "yv", "anim_id", "anim_frame", "ai_state", "hp", "hit_timer",
                      "hit_count", "action_timer", "phase"}) do
    b[k] = n[k]
  end
end

local function phase2(b)
  if b.ai_state == 0 then
    local _, e = E.spawn_entity_from_boss(0x67)
    if e then e.x, e.y = nametable_select() + 0x30, y0() + 0xE0 end
    b.ai_state = b.ai_state + 1
    return
  end
  if b.ai_state ~= 2 then return end
  local p = pal()
  for x = 0x0F, 0, -1 do p[x] = DRAGON_PALETTE[x + 1] end
  boss_init_in_place(b)
  b.phase = 3
  b.action_timer = 0x5D
  local _, e = E.spawn_entity_from_boss(0x65)
  if e then e.x, e.y = D.page(b.x) + 0x40, y0() + 0x87 end
  _, e = E.spawn_entity_from_boss(0x66)
  if e then e.x, e.y = D.page(b.x) + 0x38, y0() + 0xBF end
  E.snd(0x2C)
end

local function update_position(b)
  local p = pal()
  if D.ry(E.py) >= 0xB0 then b.yv = 0 end
  p[0x10] = 0x0F
  if E.weapon_boss_collision_check(b) then
    b.action_timer = 0x0D
    b.yv, b.xv = 0, 0
    b.hit_count = (b.hit_count + 1) & 0xFF
    b.phase = 7
  elseif b.hit_result == 1 then
    p[0x10] = 0x30
  end
  E.boss_apply_movement_physics(b)
  local vs, vw = sub(b.yv), whole(b.yv)
  local t = cam.ys - vs
  cam.ys = t & 0xFF
  local o = (cam.yo - vw - (t < 0 and 1 or 0)) & 0xFF
  cam.yo = o
  if o ~= 0 then
    if vw & 0x80 ~= 0 then
      if o < 0x10 then cam.yo = (o + 0x10) & 0xFF end
    else
      if o < 0x11 then cam.yo = (o - 0x10) & 0xFF end
    end
  end
  local xs, xw = sub(b.xv), whole(b.xv)
  if b.flags & 0x40 ~= 0 then
    local s = cam.xs + xs
    local w = cam.xo + xw + (s > 0xFF and 1 or 0)
    cam.xs, cam.xo, cam.xh = s & 0xFF, w & 0xFF, (cam.xh + (w > 0xFF and 1 or 0)) & 0xFF
  else
    local s = cam.xs - xs
    local w = cam.xo - xw - (s < 0 and 1 or 0)
    cam.xs, cam.xo, cam.xh = s & 0xFF, w & 0xFF, (cam.xh - (w < 0 and 1 or 0)) & 0xFF
  end
  cam_publish()
end

local function y_bounds_check(b)
  local y = D.ry(b.y)
  if b.ai_state == 0 and y >= 0x53 or b.ai_state ~= 0 and y >= 0x73 then
    b.ai_state = 0
    b.yv = 0x80 / 256
    return
  end
  b.ai_state = 1
  b.yv = -1 + 0x80 / 256
end

local function loosen(limit, with_speed)
  D.scan(0x63, function(e)
    if e.flags & 0x04 == 0 and D.px(e.x) < limit then
      e.flags = 0xC4
      if with_speed then D.set_xvel_whole(e, E.rng_get() & 0x03) end
    end
  end)
end

local function phase3(b)
  loosen(0x60, true)
  y_bounds_check(b)
  b.action_timer = (b.action_timer - 1) & 0xFF
  if b.action_timer == 0 then b.action_timer = 0x5D end
  update_position(b)
  if b.anim_id == 0 then b.anim_frame = 0 end
end

local function phase4(b)
  loosen(0x90, false)
  y_bounds_check(b)
  update_position(b)
  E.boss_health_bar_tick(b)
  if b.hp ~= E.boss_tab.MAX_HP then return end
  b.ai_state = 0
  b.phase = b.phase + 1
end

local function fire_breath(b)
  E.snd(0x2C)
  b.anim_id = 1
  local _, e = E.spawn_entity_from_boss(0x68)
  if not e then return end
  e.y = e.y + 0x10
  E.calc_velocity_toward_player(e, 0x0200)
end

local function check_fire_range(b)
  local d = D.ry(E.py) - D.ry(b.y)
  if d < 0 then d = -d end
  if d >= 4 then return false end
  fire_breath(b)
  return true
end

local function set_target_velocity(b, ty)
  local px0 = E.px
  E.px = D.page(b.x) + ty
  E.calc_velocity_toward_player(b, 0x00C4)
  b.work1 = 0xC3
  E.px = px0
end

local function velocity_check(b)
  if b.anim_id == 0 then b.anim_frame = 0 end
  local reverse
  if b.yv < 0 then reverse = D.ry(b.y) >= 0xA0
  else reverse = D.ry(b.y) < 0x20 end
  if reverse then b.yv = -b.yv end
  b.flags = b.work1
  update_position(b)
  b.flags = 0x83
end

local function phase5(b)
  if b.ai_state == 0 then
    set_target_velocity(b, 0xA0)
    b.ai_state = b.ai_state + 1
  end
  if check_fire_range(b) or D.px(b.x) >= 0xA0 then
    b.ai_state = 0
    b.phase = b.phase + 1
  end
  velocity_check(b)
end

local function phase6(b)
  if b.ai_state == 0 then
    set_target_velocity(b, 0x58)
    b.work1 = 0x83
    b.ai_state = b.ai_state + 1
  end
  if D.px(b.x) <= 0x58 then
    b.ai_state = 0
    b.phase = b.phase - 1
  end
  velocity_check(b)
end

E.picopico_palette_flash = E.picopico_palette_flash or function()
  local x = 0x0F
  if E.boss_fc & 7 == 0 then E.snd(0x2B) x = 0x30 end
  E.pal.ram[0x10] = x
end

E.fortress_post_defeat = E.fortress_post_defeat or function(b)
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
  local counting = false
  if b.work2 >= 0x40 then
    if b.work2 == 0x40 then
      b.work2 = 0x3F
      ev.player_teleport_start()
      E.snd(0x3A)
    else
      counting = true
    end
  end
  if not counting then
    if not ev.player_teleport_ready() then return end
    if not E.boss_player_gone then
      if not ev.player_rise(8) then return end
      E.boss_player_gone = true
    end
  end
  b.work2 = b.work2 - 1
  if b.work2 == 0 then b.phase = 0xFF end
end

local function phase7(b)
  local p = pal()
  if b.action_timer == 0 then
    p[0x10] = 0x0F
    return E.fortress_post_defeat(b)
  end
  E.picopico_palette_flash()
  if E.boss_fc & 0x0F ~= 0 then return end
  for x = 0x0F, 0, -1 do
    local v = (p[x] or 0x0F) - 0x10
    p[x] = v >= 0 and v or 0x0F
  end
  for x = 7, 0, -1 do
    local v = (p[0x18 + x] or 0x0F) - 0x10
    p[0x18 + x] = v >= 0 and v or 0x0F
  end
  b.action_timer = (b.action_timer - 1) & 0xFF
  if b.action_timer ~= 0 then return end
  b.work1 = 0x70
end

local PHASE = {phase1, phase2, phase3, phase4, phase5, phase6, phase7}
E.BOSS_AI[8] = function(b)
  local f = PHASE[b.phase]
  if f then f(b) end
end
E.BOSS_DEATH[8] = phase7
D.update_position = update_position
