do
-- Worm life cycle (creation, damage, death, respawn) follows OpenLiero Worm::beginRespawn, doRespawning, checkRespawnPosition, Game::doDamage, doHealing. Opt.mode: 1 Kill'em all, 2 Game of Tag, 3 Hold a Zone, 4 Scales of Justice.
local TRIES_PER_TICK, MAX_TRIES = 40, 50000            -- The respawn search is spread over several ticks to stay within the VM budget.

function Wm.new(id, human, picks)
  local w = { id = id, human = human, kills = 0, lives = K.LIVES, c = {}, once = {}, re = { 0, 0, 0, 0 }, wp = {}, timer = 0 }
  for i = 1, 5 do w.wp[i] = Wm.slot(picks and picks[i] or ({ WI.BAZOOKA, WI.SHOTGUN, WI.GRENADE, WI.MINIGUN, WI.LASER })[i]) end
  w.cur = 1
  Wm.reset(w)
  return w
end

function Wm.reset(w)
  w.x, w.y, w.vx, w.vy = 0, 0, 0, 0
  w.hp, w.vis, w.killed, w.ready, w.killer, w.hurt = K.HEALTH, false, K.DEAD_TICKS, false, nil, 0
  w.dir, w.aim, w.aimv, w.frame = 1, itof(96), 0, 0
  w.able_jump, w.able_dig, w.movable, w.animate, w.keychange, w.cone, w.shell, w.steer_n = true, true, true, false, false, 0, 0, 0
  w.rope = Rp.new()
end

local function heal_direct(w, n)
  w.hp = w.hp + n
  if Opt.mode == 4 then
    while w.hp > K.HEALTH do w.lives = w.lives + 1; w.hp = w.hp - K.HEALTH end
  elseif w.hp > K.HEALTH then w.hp = K.HEALTH end
end
local function damage_direct(w, n, by)
  if n > 0 then
    w.hp = w.hp - n
    if w.hp <= 0 then w.killer = by end
  end
end

function Wm.damage(w, n, by)
  damage_direct(w, n, by)
  if n > 0 and Opt.mode == 4 then
    if not by or by == w.id then
      local parts, left = #Gm.worms - 1, n
      for _, o in ipairs(Gm.worms) do
        if o ~= w then local k = left // parts; heal_direct(o, k); parts = parts - 1; left = left - k end
      end
    else heal_direct(Gm.worms[by], n) end
  end
end

function Wm.heal(w, n)
  heal_direct(w, n)
  if Opt.mode == 4 then
    local parts, left = #Gm.worms - 1, n
    for _, o in ipairs(Gm.worms) do
      if o ~= w then local k = left // parts; damage_direct(o, k, w.id); parts = parts - 1; left = left - k end
    end
  end
end

function Wm.die(w)
  w.shell, w.cone = 0, 0
  Snd.play("death" .. (1 + rndi(3)))
  w.rope.out = false
  if Opt.mode == 4 then
    while w.hp <= 0 do w.hp = w.hp + K.HEALTH; w.lives = w.lives - 1 end
  else w.lives = w.lives - 1 end
  local last = Gm.it
  if Opt.mode ~= 2 or not last or not w.killer or w.killer == w.id or w.killer == last then Gm.it = w.id end
  Gm.changed = last ~= Gm.it
  local k = w.killer and Gm.worms[w.killer]
  if k and k ~= w then k.kills = k.kills + 1 end
  w.vis, w.killed = false, K.DEAD_TICKS
  local n = 120 * Opt.blood // 100
  if n > 1 then Ob.blood(w.x, w.y, w.vx, w.vy, n, w.id) end
  for a = 7, 105, 14 do Ob.particle(NO_GIB[w.id], a + rndi(14), td(w.vx, 3), td(w.vy, 3), w.x, w.y, w.id) end
  w.c.fire, w.once.fire = false, false
end

function Wm.place(w, px, py)
  if px then w.x, w.y = itof(px), itof(py) end
  local x, y = ftoi(w.x), ftoi(w.y)
  M.effect(0, x, y)
  w.ready, w.killed = false, -1
  Snd.play("alive")
  w.vis, w.cone, w.vx, w.vy = true, 0, 0, 0
  if Opt.mode ~= 4 then w.hp = K.HEALTH end
  if rndi(2) == 1 then w.aim, w.dir = itof(32), 0 else w.aim, w.dir = itof(96), 1 end
end

-- Intentional quirk: the X test for the last death place uses abs(ox), not abs(ox - x).
local function respawn_ok(ex, ey, ox, oy, x, y)
  local far, near = TCK.WormMinSpawnDistLast, TCK.WormMinSpawnDistEnemy
  if (iabs(ox) <= far and iabs(oy - y) <= far) or (iabs(ex - x) <= near and iabs(ey - y) <= near) then return false end
  return not M.any_rock(math.max(x - 3, 0), math.max(y - 4, 0), math.min(x + 3, LW - 1), math.min(y + 4, LH - 1))
end

local function spawn_try(ex, ey, ox, oy)
  local x, y = TCK.WormSpawnRectX + rndi(TCK.WormSpawnRectW), TCK.WormSpawnRectY + rndi(TCK.WormSpawnRectH)
  while y + 4 < LH and not M.solid(x, y + 4) do y = y + 1 end
  return x, y, respawn_ok(ex, ey, ox, oy, x, y)
end

function Gen.spawn(ex, ey, lx, ly)
  local x, y, ok
  for _ = 1, MAX_TRIES do
    x, y, ok = spawn_try(ex or -9999, ey or -9999, lx or 0, ly or -9999)
    if ok then break end
  end
  return x, y
end

function Wm.begin_respawn(w)
  if not w.tries then
    w.ox, w.oy = ftoi(w.x), ftoi(w.y)
    w.lrx, w.lry = w.ox - 80, w.oy - 80
    local o = Gm.worms[3 - w.id]
    w.ex, w.ey = ftoi(o.x), ftoi(o.y)
    w.tries = 0
  end
  for _ = 1, TRIES_PER_TICK do
    local x, y, ok = spawn_try(w.ex, w.ey, w.ox, w.oy)
    w.tries = w.tries + 1
    if ok or w.tries >= MAX_TRIES then w.x, w.y, w.killed, w.tries = itof(x), itof(y), -1, nil; return end
  end
end

local function limit_xy(x, y) return clamp(x, 0, LW - 158), clamp(y, 0, LH - 158) end

function Wm.do_respawning(w)
  local tx, ty = ftoi(w.x) - 80, ftoi(w.y) - 80
  for _ = 1, 4 do
    w.lrx = w.lrx + (w.lrx < tx and 1 or (w.lrx > tx and -1 or 0))
    w.lry = w.lry + (w.lry < ty and 1 or (w.lry > ty and -1 or 0))
  end
  w.lrx, w.lry = limit_xy(w.lrx, w.lry)
  local dx, dy = limit_xy(tx, ty)
  if w.lrx < dx + 5 and w.lrx > dx - 5 and w.lry < dy + 5 and w.lry > dy - 5 and w.ready then Wm.place(w) end
end

function Wm.dead_tick(w)
  w.steer_n = 0
  if Wm.once(w, "fire") then w.ready = true end
  if w.killed > 0 then w.killed = w.killed - 1 end
  if w.killed == 0 then Wm.begin_respawn(w) end
  if w.killed < 0 then Wm.do_respawning(w) end
end
end
