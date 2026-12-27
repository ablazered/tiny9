do
-- Computer worm AI after DumbLieroAI::process of OpenLiero (worm.cpp), run before each tick. The controls in w.c persist between ticks. Wm.once consumes the controls.
local CTL = { u = 1, d = 2, l = 3, r = 4, fire = 5, change = 6, jump = 7 }

local function toggle_rand(c, name)
  if rndi(TCD.AIK[c[name] and 2 or 1][CTL[name]]) == 0 then c[name] = not c[name] end
end

local function find_dir(dx, dy)
  for dir = 1, 127 do
    if iabs(DX[dir] - dx) < 0xC00 and iabs(DY[dir] - dy) < 0xC00 then return dir end
  end
  return 128
end

local function dir_guess(dx, dy)
  local adx, ady = iabs(dx), iabs(dy)
  if dx > 0 then
    if dy < 0 then
      if ady > adx then return 64 + rndi(16) elseif adx > ady then return 80 + rndi(16) end
      return 80
    end
    if adx > ady then return 96 + rndi(16) end
    return 116
  end
  if dy < 0 then
    if ady > adx then return 48 + rndi(16) elseif adx > ady then return 32 + rndi(16) end
    return 48
  end
  if adx > ady then return 12 + rndi(16) end
  return 12
end

function Ai.think(w)
  local c, t, d = w.c, Gm.worms[3 - w.id], Wm.cur(w)
  local maxd
  if d.timeToExplo > 0 and d.timeToExplo < 500 then maxd = td((d.timeToExplo - d.timeToExploV // 2) * d.speed, 130)
  else maxd = d.speed - td(d.gravity, 10) end
  if maxd < 90 then maxd = 90 end
  local ddx, ddy = t.x - w.x, t.y - w.y
  local real = vlen(ftoi(ddx), ftoi(ddy))
  if real < maxd or not w.vis then
    if rndi(TCD.AIK[c.fire and 2 or 1][CTL.fire]) == 0 then c.fire = not c.fire end
  elseif w.vis then
    c.fire = false
  end
  toggle_rand(c, "jump")
  toggle_rand(c, "change")
  local dx, dy = 0, 0
  if real > 0 then dx, dy = td(ddx, real), td(ddy, real) end
  local dir = find_dir(dx, dy)
  if dir >= 128 then dir = dir_guess(dx, dy) end
  if c.change then
    toggle_rand(c, "l")
    toggle_rand(c, "r")
    if w.rope.out and w.rope.attached then
      toggle_rand(c, "u")
      toggle_rand(c, "d")
    else
      c.u, c.d = false, false
    end
  else
    if real > maxd then c.r, c.l = dx > 0, dx <= 0 else c.r, c.l = false, false end
    local aim = ftoi(w.aim)
    if w.dir ~= 0 then
      if dir < 64 then c.l = true end
      c.u, c.d = dir + 1 < aim, dir - 1 > aim
    else
      if dir > 64 then c.r = true end
      c.u, c.d = dir - 1 > aim, dir + 1 < aim
    end
    if c.l and w.re[RR] > 0 then
      if w.re[RD] > 0 then c.r = true else c.jump = true end
    end
    if c.r and w.re[RL] > 0 then
      if w.re[RD] > 0 then c.l = true else c.jump = true end
    end
  end
end
end
