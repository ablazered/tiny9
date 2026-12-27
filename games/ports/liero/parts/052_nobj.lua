do
-- Particles (nobjects) follow OpenLiero nobject.cpp (NObjectType::create/create1/create2 and NObject::process), and the type tables come from the TC (012_data_o.lua).
function Ob.particle(t, angle, vx, vy, x, y, owner, scatter)
  local d = t.distribution
  if scatter then
    if d > 0 then vx = vx + d - rndi(d * 2); vy = vy + d - rndi(d * 2) end
  else
    local sp = t.speed - (t.speedV > 0 and rndi(t.speedV) or 0)
    vx, vy = vx + td(DX[angle] * sp, 100), vy + td(DY[angle] * sp, 100)
    if d > 0 then vx = vx + rndi(d * 2) - d; vy = vy + rndi(d * 2) - d end
  end
  local fr = t.startFrame > 0 and rndi(t.numFrames + 1) or 0
  local left = t.timeToExplo
  if t.timeToExploV > 0 then left = left - rndi(t.timeToExploV) end
  if not scatter then x, y = x + vx, y + vy end
  local o = Ob.slot(Gm.no, Ob.MAX.no, { t = t, x = x, y = y, vx = vx, vy = vy, left = left, owner = owner, fr = fr })
  if t.affectByExplosions then Ob.rnl[#Ob.rnl + 1] = o end
end

local function no_explode(o, t, ix, iy)
  o.dead = true
  if t.expl then Ob.explode(t.expl, ix, iy, o.owner) end
  if t.dirtEffect >= 0 then M.effect(t.dirtEffect, ix, iy) end
  if t.spl then
    for _ = 1, t.splinterAmount do Ob.particle(t.spl, rndi(128), 0, 0, o.x, o.y, o.owner) end
  end
end

local function no_hit_worms(o, t, ix, iy)
  local explode = false
  for k = 1, #Gm.worms do
    local wm = Gm.worms[k]
    if Ob.worm_hit(ix, iy, t.detectDistance, wm) then
      wm.vx = wm.vx + td(o.vx * t.blowAway, 100); wm.vy = wm.vy + td(o.vy * t.blowAway, 100)
      Wm.damage(wm, t.hitDamage, o.owner)
      if wm.hp > 0 and rndi(3) == 0 then Snd.hurt() end
      Ob.blood(o.x, o.y, o.vx, o.vy, t.bloodOnHit * Opt.blood // 100, o.owner)
      if t.wormExplode then explode = true elseif t.wormDestroy then o.dead = true end
    end
  end
  return explode
end

local function no_process(o)
  local t = o.t
  local x, y, vx, vy = o.x + o.vx, o.y + o.vy, o.vx, o.vy
  local ix, iy = x // FR, y // FR
  local bounced = false
  if t.bounce > 0 then
    if M.solid((x + vx) // FR, iy) then vx = td(-vx * t.bounce, 100); vy = td(vy * 4, 5); bounced = true end
    if M.solid(ix, (y + vy) // FR) then vy = td(-vy * t.bounce, 100); vx = td(vx * 4, 5); bounced = true end
  end
  local nx, ny = (x + vx) // FR, (y + vy) // FR
  if nx < 0 then x = 0 elseif nx >= LW then x = itof(LW) end
  if ny < 0 then y = 0 elseif ny >= LH then y = itof(LH) end
  local explode = false
  if M.solid(nx, ny) then
    vx, vy = 0, 0
    explode = t.explGround
  else
    if not bounced and t.leave and t.leaveObjDelay ~= 0 and Gm.tick_n % t.leaveObjDelay == 0 then Ob.explode(t.leave, x // FR, y // FR, o.owner) end
    vy = vy + t.gravity
  end
  o.x, o.y, o.vx, o.vy = x, y, vx, vy
  if t.numFrames > 0 and Gm.tick_n & 7 == 0 then
    if vx > 0 then o.fr = o.fr >= t.numFrames and 0 or o.fr + 1
    elseif vx < 0 then o.fr = o.fr <= 0 and t.numFrames or o.fr - 1 end
  end
  if t.timeToExplo > 0 then
    o.left = o.left - 1
    if o.left <= 0 then explode = true end
  end
  if not explode and t.hitDamage > 0 then explode = no_hit_worms(o, t, x // FR, y // FR) end
  if explode then no_explode(o, t, x // FR, y // FR) end
end
Ob.no_process = no_process
end
