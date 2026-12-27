do
-- The numbers and the order of the steps follow OpenLiero, worm.cpp.
local COLP = {
  [RD] = { { -1, -4 }, { 0, -4 }, { 1, -4 } },
  [RL] = { { 1, -3 }, { 1, -2 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 1, 2 }, { 1, 3 } },
  [RU] = { { -1, 4 }, { 0, 4 }, { 1, 4 } },
  [RR] = { { -1, -3 }, { -1, -2 }, { -1, -1 }, { -1, 0 }, { -1, 1 }, { -1, 2 }, { -1, 3 } },
}
local ANIM_TAB = { 0, 7, 0, 14 }

local function react(w, nx, ny, dir)
  w.re[dir] = M.solid_points(nx, ny, COLP[dir])
end

function Wm.once(w, name)                              -- True once per press. For the computer player, the call clears the control in w.c.
  if w.human then local v = w.once[name]; w.once[name] = false; return v end
  local v = w.c[name]; w.c[name] = false; return v
end
local once = Wm.once

local function physics(w)
  local re = w.re
  if re[RU] > 0 then w.vx = td(w.vx * K.WormFricMult, K.WormFricDiv) end
  local rh, rv = re[w.vx >= 0 and RL or RR], re[w.vy >= 0 and RU or RD]
  if w.vx ~= 0 and rh > 0 then
    if iabs(w.vx) > K.MinBounce then w.vx = td(-w.vx, 3); Snd.play("bump") else w.vx = 0 end
  end
  if w.vy ~= 0 and rv > 0 then
    if iabs(w.vy) > K.MinBounce then w.vy = td(-w.vy, 3); Snd.play("bump") else w.vy = 0 end
  end
  if re[RU] == 0 then w.vy = w.vy + K.WormGravity end
  if re[w.vx >= 0 and RL or RR] < 2 then w.x = w.x + w.vx end
  if re[w.vy >= 0 and RU or RD] < 2 then w.y = w.y + w.vy end
end

local function aiming(w)
  local c = w.c
  if w.aimv ~= 0 then
    w.aim = w.aim + w.aimv
    if not c.u and not c.d then w.aimv = td(w.aimv * K.AimFricMult, K.AimFricDiv) end
    local lo, hi = K.AimMinRight, K.AimMaxRight
    if w.dir == 0 then lo, hi = K.AimMaxLeft, K.AimMinLeft end
    local a = ftoi(w.aim)
    if a > hi then w.aimv = 0; w.aim = itof(hi) elseif a < lo then w.aimv = 0; w.aim = itof(lo) end
  end
  if w.movable and (not w.rope.out or not c.change) then
    local up, dn = c.u, c.d
    if w.dir == 1 then up, dn = c.d, c.u end
    if up and w.aimv < K.MaxAimVel then w.aimv = w.aimv + K.AimAcc end
    if dn and w.aimv > -K.MaxAimVel then w.aimv = w.aimv - K.AimAcc end
  end
end

local function tasks(w)
  local c, r = w.c, w.rope
  if c.change then
    if r.out then
      if c.u then r.len = r.len - K.NRPullVel end
      if c.d then r.len = r.len + K.NRReleaseVel end
      r.len = clamp(r.len, K.NRMinLength, K.NRMaxLength)
    end
    if once(w, "jump") then Rp.throw(w) end
  elseif c.jump then
    r.out, r.attached = false, false
    if w.re[RU] > 0 and w.able_jump then w.vy = w.vy - K.JumpForce; w.able_jump = false end
  else
    w.able_jump = true
  end
end

local function dig(w)
  local a = ftoi(w.aim)
  M.effect(7, ftoi(w.x + DX[a] * 2), ftoi(w.y + DY[a] * 2))
  M.effect(7, ftoi(w.x + DX[a] * 4), ftoi(w.y + DY[a] * 4))
end

local function movement(w)
  if not w.movable then return end
  local c = w.c
  local l, r = c.l, c.r
  if l and not r then
    if w.vx > -K.MaxVel then w.vx = w.vx - K.WalkVel end
    if w.dir ~= 0 then
      w.aimv = 0
      if w.aim >= itof(64) then w.aim = itof(128) - w.aim end
      w.dir = 0
    end
    w.animate = true
  elseif r and not l then
    if w.vx < K.MaxVel then w.vx = w.vx + K.WalkVel end
    if w.dir ~= 1 then
      w.aimv = 0
      if w.aim <= itof(64) then w.aim = itof(128) - w.aim end
      w.dir = 1
    end
    w.animate = true
  end
  if l and r then
    if w.able_dig then w.able_dig = false; dig(w) end
  else
    w.able_dig = true
  end
  if not l and not r then w.animate = false end
end

local EDGE_X, EDGE_Y = 4, 5

local function reactions(w)
  local re = w.re
  local nx, ny = ftoi(w.x + w.vx), ftoi(w.y + w.vy)
  for d = 1, 4 do
    react(w, nx, ny, d)
    if nx < EDGE_X then re[RR] = re[RR] + 5 elseif nx > LW - 5 then re[RL] = re[RL] + 5 end
    if ny < EDGE_Y then re[RD] = re[RD] + 5 elseif ny > LH - 6 then re[RU] = re[RU] + 5 end
  end
  if re[RD] < 2 and re[RU] > 0 and (re[RL] > 0 or re[RR] > 0) then   -- Step up a slope.
    w.y = w.y - FR
    ny = ftoi(w.y + w.vy)
    react(w, nx, ny, RL); react(w, nx, ny, RR)
  end
  if re[RU] < 2 and re[RD] > 0 and (re[RL] > 0 or re[RR] > 0) then   -- Step down when the worm is squeezed under a ceiling.
    w.y = w.y + FR
    ny = ftoi(w.y + w.vy)
    react(w, nx, ny, RL); react(w, nx, ny, RR)
  end
end

function Wm.angle_frame(w)
  local x = ftoi(w.aim) - 12
  if w.dir ~= 0 then x = x - 49 end
  x = clamp(x >>> 3, 0, 6)
  return w.dir ~= 0 and 6 - x or x
end

function Wm.process(w)
  if w.hp > K.HEALTH then w.hp = K.HEALTH end
  if Opt.mode ~= 1 and Opt.mode ~= 4 or w.lives > 0 then
    if not w.vis then return Wm.dead_tick(w) end
    local c = w.c
    reactions(w)
    Bn.pickup(w)
    Wm.steer(w)
    if not w.movable and not c.l and not c.r then w.movable = true end
    aiming(w)
    tasks(w)
    Wm.weapons(w)
    if c.fire and not c.change and w.wp[w.cur].loading == 0 and w.wp[w.cur].delay <= 0 then Wm.fire(w) end
    physics(w)
    if w.human and once(w, "next") then Wm.cycle(w, 1) end
    if c.change then
      Wm.weapon_change(w)
    else
      w.keychange = false
      movement(w)
    end
    if w.hp < K.HEALTH // 4 and rndi(w.hp + 6) == 0 then
      if rndi(3) == 0 then Snd.hurt() end
      Ob.particle(NO_BLOOD, 0, w.vx, w.vy, w.x, w.y, w.id, true)
    end
    w.hurt = w.hurt > 0 and w.hurt - 1 or 0
    if w.hp <= 0 then Wm.die(w) end
    w.frame = Wm.angle_frame(w) + ANIM_TAB[(w.animate and ((Gm.tick_n & 31) >>> 3) or 0) + 1]
  end
end
end
