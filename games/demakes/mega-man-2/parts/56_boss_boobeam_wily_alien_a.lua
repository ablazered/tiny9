local B = E.bwa or {}
E.bwa = B
E.pal = E.pal or {ram = {}, anim = {}}
E.col_update = E.col_update or {hi = 0, lo = 0, count = 0, tiles = {}}
E.seed = E.seed or 0x4D
E.rng_get = E.rng_get or function()
  local f = (E.frame or 0)
  if E.rng_f ~= f then
    E.rng_f = f
    E.seed = ((((flr(E.px * 256) & 0xFF) ~ E.seed) + f) >> 1) & 0xFF
  end
  return E.seed
end
local EV = E.boss_event
EV.column_copy = EV.column_copy or function(bank, ptr) end
EV.scroll_column_render = EV.scroll_column_render or function(counter, ptr_lo) end
EV.metatile_column_render = EV.metatile_column_render or function(lo, hi) end
EV.page_shift = EV.page_shift or function() end
EV.player_face = EV.player_face or function(right) local p = E.boss_c.p if p then p.dir = right and 1 or -1 end end
EV.player_fall = EV.player_fall or function(dy) local p = E.boss_c.p if p then p.y = p.y + dy end end
EV.player_wily_end = EV.player_wily_end or function() end

local function y0() local _, _, y = World.band() return y end
B.y0 = y0
function B.ry(v) return flr(v) - y0() end                                 -- y in pixels within the room (0..$EF)
function B.px(v) return flr(v) & 0xFF end
function B.page(x) return flr(x / 256) * 256 end
function B.pal() return E.pal.ram end
function B.p(i) return E.pal.ram[i] or 0x0F end
function B.whole(v) return flr(v) & 0xFF end
function B.sub(v) return flr((v - flr(v)) * 256) end
function B.vel(w, s) return (w >= 128 and w - 256 or w) + s / 256 end
local W2O = {[0] = 0, 7, 2, 4, 5, 8, 6, 1, 3}
function B.current_weapon() local c = E.boss_c return W2O[c.p and c.p.weapon or 0] end
function B.spawn_at(t, x, y, flags)
  local _, e = E.spawn_entity_from_boss(t)
  if not e then return nil end
  local b = E.boss
  if x then e.x = x + (b.x - flr(b.x)) end
  if y then e.y = y + (b.y - flr(b.y)) end
  if flags then e.flags = flags end
  return e
end

local PR_TYPE  = {[0x0F] = 0x74, [0x10] = 0x79, [0x11] = 0x7C}
local PR_FLAGS = {[0x0F] = 0x80, [0x10] = 0x80, [0x11] = 0x80}
local PR_YV    = {[0x0F] = B.vel(0xFE, 0xC0), [0x10] = 0, [0x11] = 0}
function B.proj_slot(slot, idx, x, y)
  local p = E.boss_c.p
  local face = (not p or p.dir == 1) and 0x40 or 0
  local e = {type = PR_TYPE[idx], flags = face | PR_FLAGS[idx], x = x, y = y, xv = 0, yv = PR_YV[idx], anim = 0, frame = 0, state = 0, hp = 0,
             parent = 0, hb = 0, timer = 0, hit = 0}
  E.ent[slot] = e
  return e
end
function B.slot_move(e)
  if not e or e.flags & 0x80 == 0 then return end
  e.y = e.y - e.yv
  if e.flags & 0x40 == 0 then e.x = e.x - e.xv else e.x = e.x + e.xv end
end

function B.banked_column_copy(b, bank)
  local cu = E.col_update
  EV.column_copy(bank, b.work1 * 256 + b.work2)
  local lo = cu.lo + 0x20
  cu.lo, cu.hi = lo & 0xFF, (cu.hi + (lo >> 8)) & 0xFF
  local w = b.work2 + 0x20
  b.work2, b.work1 = w & 0xFF, (b.work1 + (w >> 8)) & 0xFF
end

E.general_counter, E.general_ptr_lo, E.column_index, E.ppu_buffer_count = 0, 0, 0, 0
function B.scroll_column_render()
  local gc = E.general_counter
  if gc >= 0x60 then return end
  local cu = E.col_update
  cu.hi = (((gc & 0xF0) >> 3) >> 1) + 0x0A
  cu.lo = (gc << 4) & 0xFF
  EV.scroll_column_render(gc, E.general_ptr_lo)
  cu.count = 0x20
  E.general_counter = gc + 2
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

local cam = E.cam or {xs = 0, xo = 0, xh = 0, ys = 0, yo = 0}
E.cam = cam
E.cam_dx, E.cam_dy = E.cam_dx or 0, E.cam_dy or 0
function B.cam_publish()
  local dx = cam.xh * 256 + cam.xo
  E.cam_dx = dx >= 0x8000 and dx - 0x10000 or dx
  E.cam_dy = cam.yo
end
function B.cam_x_add(xs, xw, add)
  if add then
    local s = cam.xs + xs
    local w = cam.xo + xw + (s > 0xFF and 1 or 0)
    cam.xs, cam.xo, cam.xh = s & 0xFF, w & 0xFF, (cam.xh + (w > 0xFF and 1 or 0)) & 0xFF
  else
    local s = cam.xs - xs
    local w = cam.xo - xw - (s < 0 and 1 or 0)
    cam.xs, cam.xo, cam.xh = s & 0xFF, w & 0xFF, (cam.xh - (w < 0 and 1 or 0)) & 0xFF
  end
  B.cam_publish()
end
function B.cam_x_reset() cam.xo, cam.xh = 0, 0 B.cam_publish() end

E.dragon_apply_movement = E.dragon_apply_movement or function(b)
  E.boss_apply_movement_physics(b)
  local vs, vw = B.sub(b.yv), B.whole(b.yv)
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
  B.cam_x_add(B.sub(b.xv), B.whole(b.xv), b.flags & 0x40 ~= 0)
end

function B.apply_velocity(b, face_flags)
  local _, _, y0v = World.band()
  b.y = b.y - b.yv
  local ry = b.y - y0v
  if ry < 0 or ry >= 0xF0 then b.y = y0v + 0xF0 end
  if b.flags & 4 ~= 0 then b.yv = b.yv - 0x41 / 256 end
  if face_flags & 0x40 == 0 then
    b.x = b.x - b.xv
    if b.x - E.win < 8 then b.x = E.win + 8 end
  else
    b.x = b.x + b.xv
    if b.x - E.win >= 0xF8 then b.x = E.win + 0xF8 end
  end
end

function B.death_fade(b)
  E.pal.anim_target, E.pal.anim_counter = 0, 0
  b.action_timer = 0x0D
  b.yv, b.xv = 0, 0
  b.hit_count = (b.hit_count + 1) & 0xFF
  b.phase = 7
  b.flags = b.work1
  E.dragon_apply_movement(b)
  b.flags = 0x83
end
