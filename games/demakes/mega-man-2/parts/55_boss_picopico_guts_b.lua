E.pal = E.pal or {ram = {}, anim = {}}
E.col_update = E.col_update or {hi = 0, lo = 0, count = 0, tiles = {}}
local cam = E.cam or {xs = 0, xo = 0, xh = 0, ys = 0, yo = 0}
E.cam = cam
E.cam_dx, E.cam_dy = E.cam_dx or 0, E.cam_dy or 0

local function y0() local _, _, y = World.band() return y end
local function page(x) return flr(x / 256) * 256 end
local function frac(v) return v - flr(v) end
local function whole(v) return flr(v) & 0xFF end
local function sub(v) return flr(frac(v) * 256) end

local function cam_publish()
  local dx = cam.xh * 256 + cam.xo
  E.cam_dx = dx >= 0x8000 and dx - 0x10000 or dx
  E.cam_dy = cam.yo
end

local function apply_movement(b)
  E.boss_apply_movement_physics(b)
  local vs, vw = sub(b.yv), whole(b.yv)
  local t = cam.ys - vs
  cam.ys = t & 0xFF
  local o = (cam.yo - vw - (t < 0 and 1 or 0)) & 0xFF
  cam.yo = o
  if o ~= 0 then
    if vw & 0x80 ~= 0 then
      if o < 0x10 then cam.yo = (o + 0x10) & 0xFF end
    elseif o < 0x11 then
      cam.yo = (o - 0x10) & 0xFF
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

local NT_HI  = {0x20, 0x20, 0x20, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21, 0x21}
local NT_LO  = {0xC7, 0xE6, 0xEE, 0x06, 0x26, 0x44, 0x64, 0x85, 0xA5, 0xC5, 0xE6}
local NT_LEN = {0x03, 0x05, 0x02, 0x0A, 0x0A, 0x0D, 0x0F, 0x0E, 0x0E, 0x0F, 0x0E}
local TILES = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C,
  0x8D, 0x8D, 0x8D, 0x8E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x8F, 0x90, 0x91, 0x92,
  0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x98, 0x99, 0x9A, 0x9B, 0x00, 0x00, 0x9C, 0x9D, 0x9E, 0x9F,
  0xA0, 0xA1, 0xA2, 0xA3, 0xA2, 0xA3, 0xA2, 0xA3, 0xA2, 0xA3, 0xA2, 0xA3, 0xA2, 0xA4, 0xA5, 0xA6,
  0xA7, 0x00, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF, 0xAE, 0xAF, 0xAE, 0xAF, 0xAE, 0xAF,
  0xAE, 0xAF, 0xAE, 0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC,
  0xBD, 0xBA, 0xBB, 0xBC, 0xBD, 0xBA, 0xBB, 0xBC, 0xBD, 0xBA, 0xBB, 0xBC, 0xBE, 0xBF, 0xC0, 0xC1,
  0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC5, 0xC6, 0xC7, 0xC8, 0xC5, 0xC6, 0xC7, 0xC8, 0xC5,
  0xC6, 0xC7, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF, 0xD0, 0xD1, 0xD2, 0xD3, 0xD0, 0xD1, 0xD2,
  0xD3, 0xD0, 0xD1, 0xD2, 0xD3, 0xD0, 0xD1, 0xD2, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xDB,
  0xDC, 0xDD, 0xDE, 0xDF, 0xDC, 0xDD, 0xDE, 0xDF, 0xDC, 0xDD, 0xDE, 0xDF, 0xDC, 0xDD, 0xE0, 0xE1,
}
local ATTR = {
  0xFF, 0x3F, 0x0F, 0xFF, 0xFF, 0xFF, 0xFF, 0x33, 0x44, 0xFD, 0xFF, 0xFF, 0xFF, 0x7F, 0xD0, 0xFF,
  0xFF, 0xFF, 0xFF, 0xF7, 0xF5, 0xFF, 0xFF, 0xFF, 0xAF, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA,
}

local function col_addr_add(cu, n)
  local lo = cu.lo + n
  cu.hi = (cu.hi + (lo > 0xFF and 1 or 0)) & 0xFF
  cu.lo = lo & 0xFF
end

local function phase1(b)
  local cu = E.col_update
  E.boss_health_bar_tick(b)
  if b.ai_state == 0 then
    E.pal.anim_target, E.pal.anim_counter = 0x02, 0x04
    b.work1 = 0xB2
    b.work2 = 0
    cu.hi, cu.lo = 0x10, 0xE0
    b.action_timer = 0x69
    b.ai_state = 1
  end
  if b.ai_state == 1 then
    E.boss_event.column_copy(0x0B)
    b.action_timer = (b.action_timer - 1) & 0xFF
    if b.action_timer == 0 then
      b.ai_state = 2
      b.work1 = 0x10
    end
    return
  end
  if b.ai_state == 2 then
    local x = b.action_timer
    if x ~= 0x0B then
      cu.hi, cu.lo, cu.count = NT_HI[x + 1], NT_LO[x + 1], NT_LEN[x + 1]
      for y = 0, cu.count - 1 do
        cu.tiles[y] = b.work1
        b.work1 = (b.work1 + 1) & 0xFF
      end
      b.action_timer = x + 1
      return
    end
    cu.hi, cu.lo = 0x21, 0xE0
    b.action_timer = 0
    b.ai_state = 3
  end
  if b.ai_state == 3 then
    cu.count = 0x20
    col_addr_add(cu, 0x20)
    local x = b.action_timer
    if x ~= 0xB0 then
      for y = 0, 0x15 do cu.tiles[y] = TILES[x + y + 1] end
      b.action_timer = x + 0x16
      return
    end
    cu.hi, cu.lo = 0x23, 0xC0
    b.action_timer = 0
    b.ai_state = 4
  end
  col_addr_add(cu, 0x08)
  cu.count = 6
  local x = b.action_timer
  if x ~= 0x1E then
    for y = 0, 5 do cu.tiles[y] = ATTR[x + y + 1] end
    b.action_timer = x + 6
    return
  end
  cu.count = 0
  b.ai_state = 0
  b.work1 = 0x8B
  b.phase = b.phase + 1
end

local SPAWN_SCREEN = {0xD7, 0xC7, 0xA7, 0x8C}
local TURRET_TYPE  = {0x69, 0x00, 0x63, 0x67}
local TURRET_Y     = {0x7F, 0x00, 0xA8, 0x68}
local TURRET_AI    = {0x09, 0x00, 0x14, 0x06}

local function phase2(b)
  if b.flags & 0x80 == 0 then b.x = page(b.x) + 0xFF + frac(b.x) end
  local x = b.ai_state
  if cam.xo == SPAWN_SCREEN[x + 1] then
    if x == 1 then
      b.flags = 0x8B
      b.x = flr(b.x) + cam.xs / 256
    else
      local _, e = E.spawn_entity_from_boss(TURRET_TYPE[x + 1])
      if e then
        e.y = y0() + TURRET_Y[x + 1] + frac(e.y)
        e.x = page(b.x) + 0xFF + cam.xs / 256
        e.hb = TURRET_AI[x + 1]
      end
    end
    b.ai_state = b.ai_state + 1
    if b.ai_state == 4 then
      b.ai_state = 0x3F
      b.phase = b.phase + 1
    end
  end
  apply_movement(b)
end

local function count_active(t)
  local n = 0
  for y = 15, 0, -1 do
    local e = E.ent[16 + y]
    if e and e.type == t and e.flags & 0x80 ~= 0 then n = n + 1 end
  end
  return n
end

local function y_add(e, d) e.y = y0() + (((flr(e.y) - y0()) + d) & 0xFF) + frac(e.y) end

local function spawn_setup(b)
  b.ai_state = 0x3F
  local d = E.calc_player_boss_distance(b)
  if d >= 0x38 then
    local _, t = E.find_entity_by_type(0x69)
    if t then t.state = 1 end
    if count_active(0x34) >= 2 then return end
    local _, e = E.spawn_entity_from_boss(0x34)
    if not e then return end
    e.flags = 0x87
    y_add(e, 0x30)
    e.xv = 1 + 0xC4 / 256
    e.yv = 2 + 0xD4 / 256
    return
  end
  local a = d - 0x10
  if a < 0 then a = 0 end
  local lo, hi = (a << 3) & 0xFF, a >> 5
  local _, t = E.find_entity_by_type(0x69)
  if t then t.state = 0 end
  local _, e = E.spawn_entity_from_boss(0x35)
  if not e then return end
  e.flags = 0x85
  y_add(e, 0x10)
  e.yv = 4 + frac(e.yv)
  e.xv = hi + lo / 256
  b.anim_id = 1
end

local function spawn_tick(b)
  b.ai_state = (b.ai_state - 1) & 0xFF
  if b.ai_state == 0 then spawn_setup(b) end
  if b.anim_id == 0 then b.anim_frame = 0 end
  E.pal.ram[0x10] = 0x0F
  if E.weapon_boss_collision_check(b) then
    E.pal.anim_target, E.pal.anim_counter = 0, 0
    b.action_timer = 0x0D
    b.yv, b.xv = 0, 0
    b.hit_count = (b.hit_count + 1) & 0xFF
    b.phase = 7
  elseif b.hit_result == 1 then
    E.pal.ram[0x10] = 0x30
  end
  b.flags = b.work1
  apply_movement(b)
  b.flags = 0x83
end

local function scroll_phase(b, stop, flags)
  if cam.xo == stop then
    b.action_timer = 0x7D
    b.phase = b.phase + 1
  end
  b.work1 = flags
  b.xv = flr(b.xv) + 0x60 / 256
  spawn_tick(b)
end
local function pause_phase(b, nxt)
  b.action_timer = (b.action_timer - 1) & 0xFF
  if b.action_timer == 0 then b.phase = nxt end
  b.xv = 0
  spawn_tick(b)
end

local PHASE = {
  phase1, phase2,
  function(b) scroll_phase(b, 0x30, 0x8B) end,
  function(b) pause_phase(b, 5) end,
  function(b) scroll_phase(b, 0x80, 0xCB) end,
  function(b) pause_phase(b, 3) end,
}
E.BOSS_AI[10] = function(b)
  local f = PHASE[b.phase]
  if f then f(b) end
end
E.BOSS_DEATH[10] = function(b) return E.BOSS_DEATH[8](b) end

E.AI[0x69] = function(e, slot)
  local ry = flr(e.y) - y0()
  if e.state == 0 then
    e.yv = -1 + 0x80 / 256
    if ry >= 0x7F then e.yv = 0 end
  else
    e.yv = 0x80 / 256
    if ry < 0x68 then e.yv = 0 end
  end
  E.wily4_shared_velocity(e)
end
