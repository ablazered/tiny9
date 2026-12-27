do
-- Shots (wobjects) follow OpenLiero weapon.cpp: Weapon::fire, WObject::process and WObject::blowUpObject. Shot types (shotType): 0 normal, 1 dart/larpa, 2 steerable missile, 3 accelerating rocket, 4 beam. fr is the angle, left is the timer.
function Ob.fire(d, angle, wvx, wvy, x, y, owner, speed)   -- speed: the weapon speed, at least 100 when the worm's own speed is added
  local vx, vy = td(DX[angle] * speed, 100) + wvx, td(DY[angle] * speed, 100) + wvy
  if d.distribution > 0 then vx = vx + rndi(d.distribution * 2) - d.distribution; vy = vy + rndi(d.distribution * 2) - d.distribution end
  local fr = d.colorBullets - rndi(2)
  if d.startFrame >= 0 then
    local st = d.shotType
    if st == 0 then fr = d.loopAnim and rndi(d.numFrames > 0 and d.numFrames + 1 or 2) or 0
    elseif st == 1 then fr = clamp(((angle > 64 and angle - 1 or angle) - 12) >>> 3, 0, 12)
    elseif st == 2 or st == 3 then fr = angle
    else fr = 0 end
  end
  local left = d.timeToExplo
  if d.timeToExploV > 0 then left = left - rndi(d.timeToExploV) end
  local o = Ob.slot(Gm.wo, Ob.MAX.wo, { d = d, x = x, y = y, vx = vx, vy = vy, fr = fr, left = left, owner = owner })
  if d.affectByExplosions then Ob.rwl[#Ob.rwl + 1] = o end
end

function Ob.blow_up(o, cause)
  local d = o.d
  o.dead = true
  if d.expl then Ob.explode(d.expl, ftoi(o.x), ftoi(o.y), cause) end
  if d.esnd then Snd.play(d.esnd) end
  if d.spl then
    for _ = 1, d.splinterAmount do
      if d.splinterScatter == 0 then Ob.particle(d.spl, rndi(128), 0, 0, o.x, o.y, cause)
      else Ob.particle(d.spl, 0, o.vx, o.vy, o.x, o.y, cause, true) end
    end
  end
  if d.dirtEffect >= 0 then M.effect(d.dirtEffect, ftoi(o.x), ftoi(o.y)) end
end

local function guide(o, d)
  local dx, dy = DX[o.fr], DY[o.fr]
  if d.shotType == 2 then
    local ow, nvx, nvy = Gm.worms[o.owner], td(dx * d.speed, 100), td(dy * d.speed, 100)
    if ow.vis and ow.c.u then nvx = nvx + td(dx * d.addSpeed, 100); nvy = nvy + td(dy * d.addSpeed, 100) end
    o.vx, o.vy = td(o.vx * 8 + nvx, 9), td(o.vy * 8 + nvy, 9)
  else
    o.vx, o.vy = o.vx + td(dx * d.addSpeed, 100), o.vy + td(dy * d.addSpeed, 100)
    if d.distribution > 0 then o.vx = o.vx + rndi(d.distribution * 2) - d.distribution; o.vy = o.vy + rndi(d.distribution * 2) - d.distribution end
  end
end

local function bounce(o, d)
  local ix, iy = ftoi(o.x), ftoi(o.y)
  local nx, ny = ftoi(o.x + o.vx), ftoi(o.y + o.vy)
  if M.solid(nx, iy) then
    if d.bounce ~= 100 then o.vx = td(-o.vx * d.bounce, 100); o.vy = td(o.vy * 4, 5) else o.vx = -o.vx end
  end
  if M.solid(ix, ny) then
    if d.bounce ~= 100 then o.vy = td(-o.vy * d.bounce, 100); o.vx = td(o.vx * 4, 5) else o.vy = -o.vy end
  end
end

local function near2(o, x, y) return x >= o.x - itof(2) and x <= o.x + itof(2) and y >= o.y - itof(2) and y <= o.y + itof(2) end

local grid_at, grid = -1, nil
function Ob.grid()                                     -- The grid is built on first use in each step. It stays valid because particles do not move while shots are processed.
  if grid_at ~= Ob.steps then
    grid, grid_at = {}, Ob.steps
    for _, l in ipairs({ Gm.no, Gm.wo }) do
      for _, q in ipairs(l) do
        local k = (q.y // FR // 8) * 64 + q.x // FR // 8
        local c = grid[k]
        if c then c[#c + 1] = q else grid[k] = { q } end
      end
    end
  end
  return grid
end

local function trails(o, d)
  local ix, iy = ftoi(o.x), ftoi(o.y)
  if d.otrail and Gm.tick_n % d.objTrailDelay == 0 then Ob.explode(d.otrail, ix, iy, o.owner) end
  if d.ptrail and Gm.tick_n % d.partTrailDelay == 0 then
    if d.partTrailType == 1 then Ob.particle(d.ptrail, 0, td(o.vx, TCK.SplinterLarpaVelDiv), td(o.vy, TCK.SplinterLarpaVelDiv), o.x, o.y, o.owner, true)
    else Ob.particle(d.ptrail, rndi(128), td(o.vx, TCK.SplinterCracklerVelDiv), td(o.vy, TCK.SplinterCracklerVelDiv), o.x, o.y, o.owner) end
  end
  if d.collideWithObjects then
    local ix2, iy2 = td(o.vx * d.blowAway, 100), td(o.vy * d.blowAway, 100)
    local g, px, py = Ob.grid(), o.x // FR, o.y // FR
    for cy = (py - 2) // 8, (py + 2) // 8 do
      for cx = (px - 2) // 8, (px + 2) // 8 do
        for _, q in ipairs(g[cy * 64 + cx] or {}) do
          if (q.t or q.d ~= d or q.owner ~= o.owner) and near2(q, o.x, o.y) then q.vx = q.vx + ix2; q.vy = q.vy + iy2 end
        end
      end
    end
  end
end

local function hit_worms(o, d)
  local explode, remove = false, false
  for _, wm in ipairs(Gm.worms) do
    if Ob.worm_hit(ftoi(o.x), ftoi(o.y), d.detectDistance, wm) then
      wm.vx = wm.vx + td(o.vx * d.blowAway, 100); wm.vy = wm.vy + td(o.vy * d.blowAway, 100)
      Wm.damage(wm, d.hitDamage, o.owner)
      Ob.blood(o.x, o.y, o.vx, o.vy, d.bloodOnHit * Opt.blood // 100, wm.id)
      if d.hitDamage > 0 and wm.hp > 0 and rndi(3) == 0 then Snd.hurt() end
      if d.wormCollide > 0 and rndi(d.wormCollide) == 0 then
        if d.wormExplode then explode = true end
        remove = true
      end
    end
  end
  return explode, remove
end

local function wo_step(o, d)
  o.x = o.x + o.vx; o.y = o.y + o.vy
  if d.shotType == 2 or d.shotType == 3 then guide(o, d) end
  if d.bounce > 0 then bounce(o, d) end
  if d.multSpeed ~= 100 then o.vx, o.vy = td(o.vx * d.multSpeed, 100), td(o.vy * d.multSpeed, 100) end
  if d.otrail or d.ptrail or d.collideWithObjects then trails(o, d) end
  local nx, ny = ftoi(o.x + o.vx), ftoi(o.y + o.vy)
  if nx < 0 then o.x = 0 end
  if ny < 0 then o.y = 0 end
  if nx >= LW then o.x = itof(LW - 1) end
  if ny >= LH then o.y = itof(LH - 1) end
  local explode = false
  if M.solid(nx, ny) then
    if d.bounce == 0 then
      if d.explGround then explode = true else o.vx, o.vy = 0, 0 end
    end
  else
    o.vy = o.vy + d.gravity
    if d.numFrames > 0 and Gm.tick_n & 7 == 0 then
      if not d.loopAnim then o.fr = o.fr >= d.numFrames and 0 or o.fr + 1
      elseif o.vx < 0 then o.fr = o.fr <= 0 and d.numFrames or o.fr - 1
      elseif o.vx > 0 then o.fr = o.fr >= d.numFrames and 0 or o.fr + 1 end
    end
  end
  if d.timeToExplo > 0 then
    o.left = o.left - 1
    if o.left < 0 then explode = true end
  end
  local remove = false
  if d.hitDamage > 0 or d.blowAway > 0 or d.bloodOnHit > 0 or d.wormCollide > 0 then
    local e, r = hit_worms(o, d)
    explode, remove = explode or e, r
  end
  if explode then Ob.blow_up(o, o.owner) return true end
  if remove then o.dead = true return true end
end

function Ob.wo_process(o)
  local d = o.d
  if d.laser then
    local n, cap = 0, d.beam and 700 or 8
    repeat n = n + 1 until wo_step(o, d) or n >= cap
  else
    wo_step(o, d)
  end
end
end
