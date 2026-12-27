ENEMIES = {}
SOLID = array(13 * 7, "u8")
DMAP = array(13 * 7, "i16")
function chap() return FLOORS[FLOOR.n].ch end
function edmg() return chap() >= 3 and 2 or 1 end
function spawn_enemy(k, x, y, o)
  local d = EN[k]
  if not d then return nil end
  local sc = 1 + (chap() - 1) * 0.35
  local e = {k = k, d = d, x = x, y = y, vx = 0, vy = 0, hp = d.hp * sc, r = d.r, t = flr(rnd(60)), flash = 0,
    st = 0, cd = 30 + flr(rnd(40)), z = 0, a = rnd(1), dir = flr(rnd(4)) + 1, poison = 0, slowt = 0, feart = 0, stun = 0, spawnt = 30}
  e.maxhp = e.hp
  if o then for kk, v in pairs(o) do e[kk] = v end end
  add(ENEMIES, e)
  if d.pair then spawn_enemy(d.pair, x + 20, y, {spawnt = e.spawnt}) end    -- The Mask spawns with its Heart. Without the Heart, the Mask cannot die and the room never clears.
  return e
end
function move_e(e, vx, vy)
  local air = e.d and e.d.air or e.air
  local r = max(4, e.r - 3)
  local hx, hy = false, false
  if vx ~= 0 then
    if blocked(e.x + vx, e.y, r, air) then hx = true else e.x += vx end
  end
  if vy ~= 0 then
    if blocked(e.x, e.y + vy, r, air) then hy = true else e.y += vy end
  end
  return hx, hy
end
function toward(e, tx, ty, spd)
  local dx, dy = tx - e.x, ty - e.y
  if hypot(dx, dy) < 0.5 then return 0, 0 end
  local ux, uy = unit(dx, dy)
  return ux * spd, uy * spd
end
function path_step(e, spd)
  local tx, ty = tile_at(e.x, e.y)
  local ptx, pty = tile_at(P.x, P.y)
  if tx == ptx and ty == pty or (abs(tx - ptx) + abs(ty - pty) <= 1) then return toward(e, P.x, P.y, spd) end
  local best, bx, by = 9999, nil, nil
  for d in all(DIRV) do
    local nx, ny = tx + d[1], ty + d[2]
    if nx >= 0 and nx <= 12 and ny >= 0 and ny <= 6 then
      local v = DMAP[ny * 13 + nx]
      if v >= 0 and v < best then best, bx, by = v, nx, ny end
    end
  end
  if not bx then return toward(e, P.x, P.y, spd) end
  local cx, cy = tile_c(bx, by)
  return toward(e, cx, cy, spd)
end
function update_dmap()
  for i = 0, 90 do
    local v = ROOM.g[i]
    SOLID[i] = (v ~= 0 and v ~= 5) and 1 or 0
  end
  local ptx, pty = tile_at(P.x, P.y)
  DMAP:distmap(SOLID, 13, mid(0, ptx, 12), mid(0, pty, 6))
end

function hit_enemy(e, dmg, kx, ky, t)
  if e.dead or e.spawnt > 0 then return false end
  local d = e.d or {}
  if e.boss and e.b.final == "mom" and e.part == "hidden" then return false end
  if d.immortal or (d.shell and e.st == 0) or e.under then
    sfx{wave = "sq12", freq = 1200, ms = 30, vol = 0.2}
    return true
  end
  if d.front and kx then
    local fd = DIRV[e.dir]
    if fd[1] * kx + fd[2] * ky < 0 and abs(fd[1] * kx + fd[2] * ky) > 0.5 * sqrt(kx * kx + ky * ky) then
      sfx{wave = "sq12", freq = 1400, ms = 30, vol = 0.2} return true
    end
  end
  e.hp -= dmg
  e.flash = 4
  if t then
    if t.poison then e.poison = 60 end
    if t.slow then e.slowt = 90 end
    if t.fear then e.feart = 90 end
    if t.freeze and rnd(1) < 0.2 then e.stun = 60 end
  end
  if not e.boss and kx and (kx ~= 0 or ky ~= 0) then
    local push = t and t.vx and 0.6 * hypot(kx, ky) or 4.2
    local ux, uy = unit(kx, ky)
    move_e(e, ux * push, uy * push)
  end
  sfx{wave = "noise", freq = 600 * (0.94 + rnd(0.12)), ms = 50, vol = 0.3}
  emit("sparks", e.x, e.y, 4)
  if P.guppy >= 3 and rnd(1) < 0.4 then add(BLUES, {x = e.x, y = e.y, t = 0, life = 240}) end
  if e.hp <= 0 then kill_enemy(e) end
  return true
end
function kill_enemy(e)
  if e.dead then return end
  e.dead = true
  del(ENEMIES, e)
  local d = e.d or {}
  stamp_splat(e.x, e.y, e.boss and 3 or 1)
  emit("explosion", e.x, e.y, e.boss and 24 or 8)
  shake(2, 6) freeze(1)
  sfx{wave = "noise", freq = 140, slide = -80, ms = 180, vol = 0.45}
  heal_vamp()
  if e.boss then boss_dead(e) return end
  if e.twin_of then return end
  local die = d.die
  if die == "split2" then
    for i = 1, 2 do spawn_enemy(d.into, e.x + i * 8 - 12, e.y, {spawnt = 0}) end
  elseif die == "explode" then explode(e.x, e.y)
  elseif die == "ring8" then ring(e.x, e.y, 8, 2.5)
  elseif die == "ring4" then ring(e.x, e.y, 4, 2.5)
  elseif die == "flies4" then for i = 1, 3 do spawn_enemy("attack_fly", e.x + rnd(16) - 8, e.y + rnd(16) - 8, {spawnt = 0}) end
  elseif die == "goo" then spawn_enemy("globin_goo", e.x, e.y, {spawnt = 0, regen = 150})
  end
  if d.owner then for o in all(ENEMIES) do if o.k == d.owner then kill_enemy(o) end end end
  if rnd(1) < 0.05 then random_drop(e.x, e.y) end
end
function contact(e, r)
  if e.under or e.spawnt > 0 or e.z > 10 then return end
  if dist(e.x, e.y, P.x, P.y - 4) < (r or e.r) + 6 then
    if P.f.poisontouch and e.flash == 0 then hit_enemy(e, 4, 0, 0) end
    hurt_player(edmg(), e.boss and e.b.art or e.k)
  end
end

AI = {}
function AI.fly(e, d, sp)
  if d.wander then
    if e.t % 40 == 0 then e.a = rnd(1) end
    local tx, ty = toward(e, P.x, P.y, sp * 0.4)
    e.vx = e.vx * 0.9 + (cos(e.a) * sp + tx) * 0.1
    e.vy = e.vy * 0.9 + (sin(e.a) * sp + ty) * 0.1
  else
    local tx, ty = toward(e, P.x, P.y - 6, sp)
    e.vx = e.vx * 0.85 + tx * 0.15 + (rnd(1) - 0.5) * 0.4
    e.vy = e.vy * 0.85 + ty * 0.15 + (rnd(1) - 0.5) * 0.4
  end
  if e.feart > 0 then e.vx, e.vy = -e.vx, -e.vy end
  move_e(e, e.vx, e.vy)
  if d.shoot then
    e.cd -= 1
    if e.cd == 12 then e.warn = 12 end
    if e.cd <= 0 then aim(e.x, e.y, 2.5) e.cd = d.shoot + flr(rnd(30)) end
  end
end
function AI.bounce(e, d, sp)
  if e.vx == 0 and e.vy == 0 then e.vx, e.vy = sp * 0.7, sp * 0.7 end
  local hx, hy = move_e(e, e.vx, e.vy)
  if hx then e.vx = -e.vx end
  if hy then e.vy = -e.vy end
  if e.k == "brain" and e.t % 20 == 0 then stamp_splat(e.x, e.y + 6, 0) end
end
function AI.walk(e, d, sp)
  local vx, vy
  if d.wander or d.flee then
    if e.t % 50 == 0 then e.a = rnd(1) end
    vx, vy = cos(e.a) * sp, sin(e.a) * sp
    if d.flee and dist(e.x, e.y, P.x, P.y) < 70 then vx, vy = toward(e, P.x, P.y, -sp * 1.3) end
  else
    vx, vy = path_step(e, sp)
  end
  if e.feart > 0 then vx, vy = toward(e, P.x, P.y, -sp) end
  local hx, hy = move_e(e, vx, vy)
  if hx or hy then e.a = rnd(1) end
  e.vx = vx
  if d.spawn and e.t % d.spawn[2] == 0 and #ENEMIES < 14 then spawn_enemy(d.spawn[1], e.x, e.y - 8, {spawnt = 0}) end
  e.cd -= 1
  if e.cd == 12 and (d.cross or d.diag or d.throw or d.spurt or d.laser) then e.warn = 12 end
  if e.cd <= 0 then
    e.cd = (d.cross or d.diag or d.throw or d.spurt or d.laser or 60) + flr(rnd(30))
    if d.cross then ring(e.x, e.y, 4, 2.4)
    elseif d.diag then ring(e.x, e.y, 4, 2.4, 0.125)
    elseif d.throw then aim(e.x, e.y, 3, 0, 1, {big = true})
    elseif d.spurt then etear(e.x, e.y - 8, rnd(3) - 1.5, -2.5 + rnd(1), {arc = true, life = 50})
    elseif d.laser then
      local a = atan2(P.x - e.x, P.y - e.y)
      enemy_laser(e.x, e.y, cos(a), sin(a), 20, 22)
    end
  end
end
function AI.still(e, d)
  if d.aligned then
    e.cd -= 1
    local al = abs(P.x - e.x) < 14 or abs(P.y - e.y) < 14
    if e.cd <= 12 and e.cd > 0 then e.warn = 1 end
    if e.cd <= 0 and al then aim(e.x, e.y, 3, 0, 1, {homing = d.homing}) e.cd = d.aligned end
  end
  if d.laser then
    e.cd -= 1
    if e.cd == 22 then e.warn = 22 end
    if e.cd <= 0 then
      local dx, dy = P.x - e.x, P.y - e.y
      if abs(dx) > abs(dy) then enemy_laser(e.x, e.y, sgnz(dx), 0, 20, 22) else enemy_laser(e.x, e.y, 0, sgnz(dy), 20, 22) end
      e.cd = d.laser + 30
    end
  end
end
function AI.crawl(e, d, sp)
  if e.st == 1 then
    local dd = DIRV[e.dir]
    local hx, hy = move_e(e, dd[1] * d.dash, dd[2] * d.dash)
    if hx or hy then e.st = 0 e.cd = 30 shake(1, 4) end
    return
  end
  if e.t % 60 == 0 or e.bump then e.dir = flr(rnd(4)) + 1 e.bump = false end
  local dd = DIRV[e.dir]
  local hx, hy = move_e(e, dd[1] * sp, dd[2] * sp)
  if hx or hy then e.bump = true end
  e.cd -= 1
  if d.dash and e.cd <= 0 then
    if abs(P.x - e.x) < 10 then e.dir = P.y > e.y and 3 or 1 e.st = 1 sfx{wave = "saw", freq = 200, slide = 300, ms = 150, vol = 0.3}
    elseif abs(P.y - e.y) < 10 then e.dir = P.x > e.x and 2 or 4 e.st = 1 sfx{wave = "saw", freq = 200, slide = 300, ms = 150, vol = 0.3} end
  end
end
function AI.spider(e, d, sp)
  if e.t % 20 == 0 then
    if rnd(1) < 0.6 then e.a = atan2(P.x - e.x, P.y - e.y) + rnd(0.3) - 0.15 else e.a = rnd(1) end
    e.go = 10
  end
  if (e.go or 0) > 0 then e.go -= 1 move_e(e, cos(e.a) * sp, sin(e.a) * sp) end
end
function AI.hop(e, d, sp)
  if e.st == 0 then
    e.cd -= 1
    if e.cd <= 0 then
      e.st, e.ht = 1, 0
      if d.leap then e.a = atan2(P.x - e.x, P.y - e.y) else e.a = rnd(1) end
      sfx{wave = "sq50", freq = 240, slide = 300, ms = 80, vol = 0.2}
    end
  else
    e.ht += 1
    e.z = sin(e.ht / 40) * -(d.leap and 26 or 14)
    move_e(e, cos(e.a) * sp, sin(e.a) * sp)
    if e.ht >= 20 then
      e.st, e.z, e.cd = 0, 0, 20 + flr(rnd(30))
      emit("dust", e.x, e.y + 6, 3)
      if d.land8 then ring(e.x, e.y, 8, 2) end
      if d.landshot then ring(e.x, e.y, 4, 2.5) end
    end
  end
end
function AI.slide(e, d, sp)
  e.cd -= 1
  if e.cd <= 0 then
    e.vx, e.vy = toward(e, P.x, P.y, sp)
    e.cd = 40 + flr(rnd(30))
    sfx{wave = "noise", freq = 500, ms = 80, vol = 0.2}
  end
  e.vx *= 0.94 e.vy *= 0.94
  local hx, hy = move_e(e, e.vx, e.vy)
  if hx then e.vx = -e.vx end
  if hy then e.vy = -e.vy end
end
function AI.goo(e, d)
  e.regen = (e.regen or 150) - 1
  if e.regen <= 0 then
    kill_quiet(e)
    spawn_enemy("globin", e.x, e.y, {spawnt = 0})
  end
end
function kill_quiet(e) e.dead = true del(ENEMIES, e) end
function AI.knight(e, d, sp)
  local dd = DIRV[e.dir]
  local hx, hy = move_e(e, dd[1] * sp, dd[2] * sp)
  if e.t % 90 == 0 then
    local dx, dy = P.x - e.x, P.y - e.y
    if abs(dx) > abs(dy) then e.dir = dx > 0 and 2 or 4 else e.dir = dy > 0 and 3 or 1 end
  elseif hx or hy then
    -- Turn to any free side on a bump. A boxed-in knight that always faces Isaac can never be hit.
    e.dir = e.dir % 4 + 1 + (rnd(1) < 0.5 and 2 or 0)
    if e.dir > 4 then e.dir -= 4 end
  end
end
function AI.host(e, d)
  e.cd -= 1
  if e.st == 0 and e.cd <= 0 and dist(e.x, e.y, P.x, P.y) < 220 then e.st = 1 e.cd = 40 e.shot = false end
  if e.st == 1 then
    if e.cd == 28 and not e.shot then aim(e.x, e.y - 6, 3, 0.06, d.shots or 3) e.shot = true end
    if e.cd <= 0 then e.st = 0 e.cd = 70 end
  end
end
function AI.mask(e, d, sp)
  local vx, vy = path_step(e, sp)
  move_e(e, vx, vy)
end
function AI.flee(e, d, sp)
  local vx, vy = toward(e, P.x, P.y, -sp)
  local hx, hy = move_e(e, vx + (rnd(1) - 0.5), vy + (rnd(1) - 0.5))
  if hx or hy then move_e(e, (rnd(2) - 1) * sp * 2, (rnd(2) - 1) * sp * 2) end
end
function AI.burrow(e, d)
  e.cd -= 1
  if e.under then
    if d.chase then local vx, vy = toward(e, P.x, P.y, 1.2) move_e(e, vx, vy) end
    if e.cd <= 0 then e.under = false e.cd = 50 emit("dust", e.x, e.y + 4, 5) sfx{wave = "noise", freq = 200, ms = 100, vol = 0.3} end
  else
    if e.cd == 30 then
      if d.shoot == 1 then aim(e.x, e.y, 3) elseif d.shoot == 3 then aim(e.x, e.y, 2.6, 0.08, 3) end
    end
    if e.cd <= 0 then
      e.under = true e.cd = 60
      if not d.chase then
        for i = 1, 10 do
          local tx, ty = FX0 + 20 + rnd(270), FY0 + 20 + rnd(130)
          if not blocked(tx, ty, 8) then e.x, e.y = tx, ty break end
        end
      end
    end
  end
end
function AI.baby(e, d)
  e.cd -= 1
  if e.cd == 15 then e.warn = 15 end
  if e.cd <= 0 then
    if rnd(1) < 0.5 then
      for i = 1, 10 do
        local tx, ty = FX0 + 20 + rnd(270), FY0 + 20 + rnd(130)
        if dist(tx, ty, P.x, P.y) > 60 then e.x, e.y = tx, ty break end
      end
      emit("smoke", e.x, e.y, 4)
    else aim(e.x, e.y, 3) end
    e.cd = 60
  end
end
function AI.dople(e, d)
  move_e(e, -P.vx * 0.9, P.vy * 0.9)
  if P.cry == 6 then local dd = DIRV[P.sdir] etear(e.x, e.y - 8, -dd[1] * 3.5, dd[2] * 3.5) end
end

function update_enemy(e)
  local d = e.d
  e.t += 1
  if e.flash > 0 then e.flash -= 1 end
  if e.warn and e.warn > 0 then e.warn -= 1 end
  if e.spawnt > 0 then e.spawnt -= 1 return end
  if e.poison > 0 then e.poison -= 1 if e.poison % 15 == 0 then hit_enemy(e, 2, 0, 0) if e.dead then return end end end
  if e.stun > 0 or ENV.freeze > 0 then e.stun = max(0, e.stun - 1) return end
  local sp = d.spd or 1
  if e.slowt > 0 then e.slowt -= 1 sp *= 0.5 end
  if ENV.slow > 0 then sp *= 0.4 end
  if e.feart > 0 then e.feart -= 1 end
  if P.f.flylove and d.air and e.k ~= "pooter" and (e.k == "fly" or e.k == "attack_fly") then return end
  local f = AI[d.ai]
  if f then f(e, d, sp) end
  contact(e)
end

BOSS_SCALE = 1.25
function spawn_boss(k, x, y)
  local b = BOSS[k]
  local sc = (diff_mod() == 2 and 1.25 or diff_mod() == 0 and 0.8 or 1)
  local e = spawn_enemy("fly", x, y)
  e.k, e.d, e.boss, e.b = b.art, {air = b.air}, true, b
  e.hp, e.maxhp, e.r, e.cd, e.mv, e.spawnt = b.hp * sc, b.hp * sc, b.r * BOSS_SCALE, 50, 0, 0
  e.a = rnd(1)
  BOSSE = BOSSE or {}
  add(BOSSE, e)
  if b.worm then
    e.segs = {}
    e.trail = {}
    for i = 1, b.worm do add(e.segs, {x = x, y = y}) end
    e.dir = 2
  end
  if b.twin then
    local t = spawn_enemy(b.twin == "gemini_baby" and "gemini_baby" or "mask_heart", x + 30, y, {spawnt = 0, twin_of = e})
    if b.twin == "infamy_heart" then t.k = "infamy_heart" t.d = EN.mask_heart t.hp = 60 t.r = 12 e.d.immortal = true e.heart = t end
  end
  if b.final == "mom" then e.part = "hidden" e.x, e.y = 200, CY end
  return e
end
function boss_dead(e)
  del(BOSSE, e)
  local b = e.b
  shake(6, 16) flash(4) freeze(4)
  jingle("win")
  for i = 1, 5 do after(i * 6, function() emit("explosion", e.x + rnd(40) - 20, e.y + rnd(30) - 15, 12) sfx("explosion") end) end
  if b.split and not e.child then
    for i = 1, 3 do spawn_enemy(b.split, e.x + i * 14 - 28, e.y, {spawnt = 0}) end
  end
  for o in all(ENEMIES) do if o.twin_of == e then kill_enemy(o) end end
  if #BOSSE > 0 then return end
  RUN.bosses += 1
  play_mus("item", true)
  local br = ROOM
  after(170, function() if ROOM == br and state == "play" then play_mus(area_mus()) end end)
  after(40, function() boss_reward(b) end)
end
function move_boss(e, b)
  local sp = b.spd or 0.6
  if ENV.slow > 0 then sp *= 0.4 end
  if b.mover == "float" then
    e.a += (rnd(1) - 0.5) * 0.05
    local tx, ty = toward(e, P.x, P.y, sp * 0.5)
    e.vx = e.vx * 0.95 + (cos(e.a) * sp + tx) * 0.05
    e.vy = e.vy * 0.95 + (sin(e.a) * sp + ty) * 0.05
    local hx, hy = move_e(e, e.vx, e.vy)
    if hx then e.vx = -e.vx e.a = 0.5 - e.a end
    if hy then e.vy = -e.vy e.a = -e.a end
  elseif b.mover == "chase" then
    local vx, vy = toward(e, P.x, P.y, sp)
    move_e(e, vx, vy)
  elseif b.mover == "bounce" then
    if e.vx == 0 then e.vx, e.vy = sp, sp end
    local hx, hy = move_e(e, e.vx, e.vy)
    if hx then e.vx = -e.vx end
    if hy then e.vy = -e.vy end
  end
end
function boss_move(e, b, m)
  if m == "hop" or m == "bighop" then
    e.act = {m = m, t = 0, tx = P.x, ty = P.y, ox = e.x, oy = e.y}
  elseif m == "charge" then
    local dx, dy = P.x - e.x, P.y - e.y
    if abs(dx) > abs(dy) then e.act = {m = m, t = 0, vx = sgnz(dx) * 5, vy = 0} else e.act = {m = m, t = 0, vx = 0, vy = sgnz(dy) * 5} end
  elseif m == "burrow" then e.act = {m = m, t = 0}
  elseif m == "teleport" then e.act = {m = m, t = 0}
  elseif m == "stomp" then e.act = {m = m, t = 0, tx = P.x, ty = P.y}
  elseif m == "beams" then e.act = {m = m, t = 0, xs = {P.x, FX0 + 30 + rnd(250), FX0 + 30 + rnd(250)}, ys = {P.y, FY0 + 20 + rnd(130), FY0 + 20 + rnd(130)}}
  else e.act = {m = m, t = 0} end
  e.wind = 18
  sfx{wave = "sq25", freq = 300, slide = 800, ms = 330, vol = 0.35}
end
function boss_act(e, b)
  local a = e.act
  a.t += 1
  local m = a.m
  if m == "hop" or m == "bighop" then
    local dur = m == "bighop" and 50 or 26
    local k = a.t / dur
    e.x = a.ox + (a.tx - a.ox) * k
    e.y = a.oy + (a.ty - a.oy) * k
    e.z = -sin(k * 0.5) * (m == "bighop" and 120 or 30)
    if m == "bighop" and k > 0.25 and k < 0.75 then e.under = true else e.under = false end
    if a.t >= dur then
      e.z = 0 e.under = false
      if blocked(e.x, e.y, 6, true) then e.x, e.y = a.ox, a.oy end
      e.x, e.y = mid(FX0 + e.r, e.x, FX1 - e.r), mid(FY0 + e.r, e.y, FY1 - e.r)
      shake(4, 10) emit("dust", e.x, e.y + e.r, 8) sfx{wave = "noise", freq = 90, ms = 250, vol = 0.6}
      ring(e.x, e.y, m == "bighop" and 12 or 8, 2.4)
      e.act = nil
    end
  elseif m == "spray" then
    if a.t % 3 == 0 then
      local an = atan2(P.x - e.x, P.y - e.y) + rnd(0.16) - 0.08
      local s = 2 + rnd(2)
      etear(e.x, e.y, cos(an) * s, sin(an) * s, {quiet = a.t % 6 ~= 0, arc = true, life = 60})
    end
    if a.t >= 30 then e.act = nil end
  elseif m == "charge" then
    local hx, hy = move_e(e, a.vx, a.vy)
    if hx or hy or a.t > 60 then shake(3, 8) e.act = nil sfx{wave = "noise", freq = 100, ms = 200, vol = 0.5} end
    if a.t % 6 == 0 then emit("dust", e.x, e.y + e.r, 2) end
  elseif m == "spawn" then
    local cnt = 0
    for o in all(ENEMIES) do if not o.boss then cnt += 1 end end
    if cnt < 7 then for i = 1, 2 do spawn_enemy(b.spawn, e.x + rnd(30) - 15, e.y + 10, {spawnt = 6}) end end
    e.act = nil
  elseif m == "blow" then
    for o in all(ENEMIES) do
      if not o.boss and o.d.air then local vx, vy = toward(o, e.x, e.y, -4) o.vx, o.vy = vx, vy end
    end
    emit("dust", e.x, e.y, 10)
    e.act = nil
  elseif m == "ring4" then ring(e.x, e.y, 4, 3) ring(e.x, e.y, 4, 2, 0.125) e.act = nil
  elseif m == "ring8" then
    if a.t == 1 then ring(e.x, e.y, 8, 2.5) end
    if a.t == 15 and chap() >= 3 then ring(e.x, e.y, 8, 2.5, 1 / 16) end
    if a.t >= 16 then e.act = nil end
  elseif m == "spread" then aim(e.x, e.y, 3, 0.07, 5) e.act = nil
  elseif m == "homing" then aim(e.x, e.y, 2, 0.1, 3, {homing = true, life = 150}) e.act = nil
  elseif m == "poop" then
    local tx, ty = tile_at(e.x, e.y)
    if tget(tx, ty) == 0 and not (abs(e.x - P.x) < 30 and abs(e.y - P.y) < 30) then ROOM.g[ty * 13 + tx] = 3 ROOM.gh[ty * 13 + tx] = 4 room_dirty = true end
    e.act = nil
  elseif m == "burrow" then
    e.under = a.t < 60
    if a.t == 60 then
      e.x, e.y = P.x + rnd(40) - 20, P.y + rnd(40) - 20
      e.x, e.y = mid(FX0 + e.r, e.x, FX1 - e.r), mid(FY0 + e.r, e.y, FY1 - e.r)
      emit("dust", e.x, e.y, 10) shake(3, 8) ring(e.x, e.y, 6, 2.5)
    end
    if a.t >= 70 then e.act = nil e.under = false end
  elseif m == "teleport" then
    if a.t == 10 then
      emit("smoke", e.x, e.y, 6)
      for i = 1, 10 do
        local tx, ty = FX0 + 30 + rnd(250), FY0 + 30 + rnd(110)
        if dist(tx, ty, P.x, P.y) > 80 then e.x, e.y = tx, ty break end
      end
      emit("smoke", e.x, e.y, 6)
      ring(e.x, e.y, 8, 2.2)
      e.act = nil
    end
  elseif m == "laser" then
    if a.t == 1 then
      local dx, dy = P.x - e.x, P.y - e.y
      if abs(dx) > abs(dy) then enemy_laser(e.x, e.y, sgnz(dx), 0, 30, 24) else enemy_laser(e.x, e.y, 0, sgnz(dy), 30, 24) end
      if chap() >= 5 then enemy_laser(e.x, e.y, 0, 1, 30, 24) enemy_laser(e.x, e.y, 0, -1, 30, 24) end
    end
    if a.t >= 54 then e.act = nil end
  elseif m == "stomp" then
    if a.t == 1 then add(STOMPS, {x = P.x, y = P.y, t = 0, owner = e}) end
    if a.t >= 60 then e.act = nil end
  elseif m == "beams" then
    if a.t == 1 then for i = 1, 3 do add(STOMPS, {x = a.xs[i], y = a.ys[i], t = 0, beam = true}) end end
    if a.t >= 50 then e.act = nil end
  elseif m == "bombs" then
    for i = 1, 3 do drop_bomb(e.x + rnd(40) - 20, e.y + rnd(30) - 15, true) end
    e.act = nil
  elseif m == "scythes" then
    for i = 0, 3 do etear(e.x, e.y, cos(i / 4 + 0.125) * 2, sin(i / 4 + 0.125) * 2, {big = true, life = 120}) end
    e.act = nil
  elseif m == "hourglass" then ENV.slow = 120 sfx{wave = "tri", freq = 400, slide = -200, ms = 500, vol = 0.4} e.act = nil
  else e.act = nil end
end
STOMPS = {}
function update_boss(e)
  local b = e.b
  e.t += 1
  if e.flash > 0 then e.flash -= 1 end
  if b.final == "mom" then update_mom(e) return end
  if b.worm then update_worm(e, b) return end
  if e.stun > 0 or ENV.freeze > 0 then e.stun = max(0, e.stun - 1) return end
  if e.heart and not e.heart.dead and e.heart.hp > 0 then
  elseif e.heart then e.heart = nil e.d.immortal = false end
  if e.wind and e.wind > 0 then e.wind -= 1 return end
  if e.act then boss_act(e, b) else
    move_boss(e, b)
    e.cd -= 1
    if e.cd <= 0 then
      local n = min(#b.moves, 1 + chap())
      e.mv = e.mv % n + 1
      if rnd(1) < 0.4 then e.mv = flr(rnd(n)) + 1 end
      boss_move(e, b, b.moves[e.mv])
      local hpk = e.hp / e.maxhp
      e.cd = flr((70 + rnd(40)) * (0.6 + hpk * 0.4))
    end
  end
  if not e.under then contact(e, e.r - 2) end
end
function update_worm(e, b)
  local sp = b.spd
  if ENV.slow > 0 then sp *= 0.4 end
  if e.act and e.act.m == "burrow" then
    boss_act(e, b)
  else
    if e.wind and e.wind > 0 then e.wind -= 1 end
    local dd = DIRV[e.dir]
    local hx, hy = move_e(e, dd[1] * sp, dd[2] * sp)
    local tx, ty = tile_at(e.x, e.y)
    local cx, cy = tile_c(tx, ty)
    if hx or hy or (e.t % 24 == 0 and abs(e.x - cx) < 2 and abs(e.y - cy) < 2 and rnd(1) < 0.5) then
      local opts = {}
      for i = 1, 4 do if i ~= ((e.dir + 1) % 4) + 1 then add(opts, i) end end
      if rnd(1) < 0.5 then
        local dx, dy = P.x - e.x, P.y - e.y
        e.dir = abs(dx) > abs(dy) and (dx > 0 and 2 or 4) or (dy > 0 and 3 or 1)
      else e.dir = pick(opts) end
      e.x, e.y = cx, cy
    end
    e.cd -= 1
    if e.cd <= 0 then
      local m = pick(b.moves)
      e.cd = 80 + flr(rnd(40))
      if m == "burrow" then e.act = {m = "burrow", t = 0}
      elseif m == "poop" then local tx, ty = tile_at(e.segs[#e.segs].x, e.segs[#e.segs].y) if tget(tx, ty) == 0 then ROOM.g[ty * 13 + tx] = 3 ROOM.gh[ty * 13 + tx] = 4 room_dirty = true end
      elseif m == "spread" then aim(e.x, e.y, 3, 0.08, 3)
      elseif m == "charge" then sp = sp
      elseif m == "spawn" then spawn_enemy(b.spawn, e.x, e.y, {spawnt = 6}) end
    end
  end
  table.insert(e.trail, 1, {x = e.x, y = e.y})
  if #e.trail > 80 then deli(e.trail, #e.trail) end
  for i, s in ipairs(e.segs) do
    local tr = e.trail[min(#e.trail, i * 9)]
    if tr then s.x, s.y = tr.x, tr.y end
    if not e.under and dist(s.x, s.y, P.x, P.y - 4) < 14 then hurt_player(edmg(), b.art) end
  end
  if not e.under then contact(e, e.r) end
end
function update_mom(e)
  e.cd -= 1
  if e.part == "hidden" and e.cd <= 0 then
    local r = rnd(1)
    if r < 0.5 then
      e.part = "foot" e.ft = 0 e.x, e.y = P.x, P.y - 10
    else
      local d = flr(rnd(4)) + 1
      e.part = r < 0.8 and "eye" or "hand"
      e.door = d e.ft = 0
      e.x, e.y = DOORS[d][3], DOORS[d][4]
    end
  end
  if e.part == "foot" then
    e.ft += 1
    if e.ft < 36 then e.x += (P.x - e.x) * 0.05 e.y += (P.y - 10 - e.y) * 0.05 end
    if e.ft == 46 then
      shake(6, 14) sfx{wave = "noise", freq = 60, ms = 400, vol = 0.8}
      emit("dust", e.x, e.y + 10, 12) ring(e.x, e.y + 10, 8, 2)
      if dist(e.x, e.y + 10, P.x, P.y) < 30 then hurt_player(2, "mom_foot") end
    end
    if e.ft > 46 and e.ft < 90 then
      if dist(e.x, e.y, P.x, P.y) < 26 then hurt_player(2, "mom_foot") end
    end
    if e.ft >= 90 then e.part = "hidden" e.cd = 20 end
  elseif e.part == "eye" or e.part == "hand" then
    e.ft += 1
    if e.part == "eye" and (e.ft == 30 or e.ft == 60) then aim(e.x, e.y, 3, 0.1, 3) end
    if e.part == "hand" and e.ft == 40 then for i = 1, 2 do spawn_enemy(pick(POOL[3]), e.x + (200 - e.x) * 0.3, e.y + (CY - e.y) * 0.3, {spawnt = 6}) end end
    if e.ft >= 90 then e.part = "hidden" e.cd = 30 end
  end
end
function update_stomps()
  for s in all(STOMPS) do
    s.t += 1
    if s.t == 40 then
      shake(4, 10) emit("dust", s.x, s.y, 8)
      sfx{wave = "noise", freq = s.beam and 900 or 70, ms = 300, vol = 0.6}
      if dist(s.x, s.y, P.x, P.y) < (s.beam and 16 or 26) then hurt_player(2, s.beam and "isaac_boss" or "dll_foot") end
      if not s.beam then ring(s.x, s.y, 6, 2.2) end
    end
    if s.t > 56 then del(STOMPS, s) end
  end
end
