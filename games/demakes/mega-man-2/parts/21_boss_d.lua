-- Boss movement and tile collision. Positions are world pixels with a fraction. Positive yv is up.
local SOLID = {[1] = true, [3] = true, [5] = true, [6] = true, [7] = true}

local function movement_inner(b, face_flags)
  E.boss_contact_damage_check(b)
  local _, _, y0 = World.band()
  b.y = b.y - b.yv
  local ry = b.y - y0
  if ry < 0 or ry >= 0xF0 then b.y = y0 + 0xF0 end
  if b.flags & 4 ~= 0 then b.yv = b.yv - 0x41 / 256 end
  if face_flags & 0x40 == 0 then
    b.x = b.x - b.xv
    if b.x - E.win < 8 then b.x = E.win + 8 end
  else
    b.x = b.x + b.xv
    if b.x - E.win >= 0xF8 then b.x = E.win + 0xF8 end
  end
end
function E.boss_apply_movement_physics(b) movement_inner(b, b.flags) end
E.boss_movement_physics_inner = movement_inner

function E.boss_check_weapon_hit(b)
  if E.weapon_boss_collision_check(b) then
    b.hit_count = (b.hit_count + 1) & 0xFF
    return true
  end
  E.boss_apply_movement_physics(b)
  return false
end

-- t01 and t02 are the half width and half height of the probe. A solid tile snaps y to the tile edge. Returns 1 for a solid tile.
function E.boss_floor_collision_check(b, t01, t02)
  local down = b.yv < 0
  local ix, iy = flr(b.x), flr(b.y)
  local probe = down and iy + t02 or iy - t02
  if not (SOLID[E.tile(ix + t01, probe)] or SOLID[E.tile(ix - t01, probe)]) then return 0 end
  if down then b.y = iy - (probe & 15) else b.y = iy + 16 - (probe & 15) end
  if b.flags & 4 ~= 0 then b.yv = -0.25 end
  return 1
end

function E.boss_wall_collision_check(b, t01, t02)
  local right = b.flags & 0x40 ~= 0
  local px = flr(b.x) + (right and t01 + 1 or -t01 - 1)
  if SOLID[E.tile(px, flr(b.y))] then
    if right then b.x = b.x - (px & 15) else b.x = b.x + 16 - (px & 15) end
  end
  return E.boss_floor_collision_check(b, t01, t02)
end

function E.boss_flip_and_check_wall(b, t01, t02)
  b.flags = b.flags ~ 0x40
  E.boss_wall_collision_check(b, t01, t02)
  local t03 = b.flags
  b.flags = b.flags ~ 0x40
  movement_inner(b, t03)
end

-- speed16 is whole * 256 + sub on the major axis. Sets the facing in e.flags, e.xv (magnitude) and e.yv (positive up).
function E.calc_velocity_toward_player(e, speed16)
  local sh, sl = (speed16 >> 8) & 0xFF, speed16 & 0xFF
  local dx = flr(E.px) - flr(e.x)
  local t00 = dx >= 0 and dx or -dx
  e.flags = (e.flags & 0xBF) | (dx >= 0 and 0x40 or 0)
  local dy = flr(E.py) - flr(e.y)
  local below = dy >= 0
  local t01 = below and dy or -dy
  local function vel(hi, lo) return hi + lo / 256 end
  if t01 >= t00 then
    local yv = vel(sh, sl)
    local qh, ql = E.divide16(0, t01, sl, sh)
    local xh, xl = E.divide16(0, t00, ql, qh)
    e.yv, e.xv = yv, vel(xh, xl)
  else
    local xv = vel(sh, sl)
    local qh, ql = E.divide16(0, t00, sl, sh)
    local yh, yl = E.divide16(0, t01, ql, qh)
    e.xv, e.yv = xv, vel(yh, yl)
  end
  if below then e.yv = -e.yv end
end

