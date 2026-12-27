EN = {
  skeleton = {name = "Skeleton", hp = 27, dmg = 20, speed = 80, proj = 1040, cool = 0.75, gold = {1, 2},
    melee = 225, projr = 500, engage = 700, knock = true, weighted = true, w = 28, h = 35, cw = 28, ch = 24, cb = 0.8, wind = 0.4, rec = 0.2},
  knight = {name = "Corrupt Knight", hp = 40, dmg = 27, speed = 75, proj = 860, cool = 0.75, gold = {1, 2},
    melee = 325, projr = 690, engage = 850, knock = true, weighted = true, w = 31, h = 43, cw = 31, ch = 43, cb = 0, wind = 0.3, rec = 0.3},
  eyeball = {name = "Scout", hp = 12, dmg = 15, speed = 0, proj = 435, cool = 0, gold = {1, 1},
    melee = 325, projr = 690, engage = 850, knock = false, weighted = false, w = 16, h = 16, cw = 12, ch = 12, cb = 2.4},
}
E_INVINC = 0.4
MONEY_CHANCE = 0.4
COIN_VALUE = 10

enemies, shots, coins = {}, {}, {}

local function wait(s)
  local n = flr(s * 60 + 0.5)
  for i = 1, n do coroutine.yield() end
end
local function rrand(a, b) return a + rnd(b - a) end
local function face_player(e) e.face = hero.x > e.x and 1 or -1 end

local function walk_set(e, how, d0, d1)
  if how == "stop" then face_player(e) e.speed = 0 e.anim = "idle"
  else
    e.dir = (hero.x > e.x) == (how == "to") and 1 or -1
    e.speed = e.def.speed
    face_player(e)
    e.anim = "walk"
  end
  wait(rrand(d0, d1))
end

function fire(e, kind, ang, speed, weighted, ax, ay)
  local a = ang * math.pi / 180
  local vx, vy = math.cos(a) * speed * e.face, math.sin(a) * speed
  add(shots, {kind = kind, x = e.x + ax * PX * e.face, y = e.y - e.h / 2 - ay * PX, vx = vx, vy = vy, weighted = weighted,
    rot = 0, rotv = kind == "bone" and 600 or 0, r = kind == "bone" and 5 or kind == "wave" and 8 or 4,
    dmg = e.def.dmg, life = 600, terrain = kind == "wave", src = e.def.name})
end

local function throw_bone(e, ang)
  face_player(e) e.speed = 0
  e.anim, e.tell = "windup", true
  wait(e.def.wind)
  wait(0.1)
  e.tell = false
  fire(e, "bone", ang, e.def.proj, true, 20, 20)
  sfx{wave = "noise", freq = vary(1200), ms = 60, vol = 0.25}
  e.anim = "throw"
  wait(e.def.rec)
  wait(rrand(0.2, 0.4))
  e.anim = "idle"
end
local function throw_spear(e)
  face_player(e) e.speed = 0
  e.anim, e.tell = "windup", true
  wait(e.def.wind)
  wait(0.35)
  e.tell = false
  fire(e, "wave", 0, e.def.proj, false, 30, 0)
  sfx{wave = "saw", freq = vary(180), slide = -80, ms = 200, vol = 0.4}
  e.anim = "slash"
  wait(e.def.rec)
  wait(0.3)
  e.anim = "idle"
end
local function eye_fire(e)
  e.anim, e.tell = "blink", true
  wait(0.5)
  e.tell = false
  local a = atan2(hero.x - e.x, (hero.y - hero.h / 2) - (e.y - e.h / 2))
  add(shots, {kind = "eye", x = e.x, y = e.y - e.h / 2, vx = cos(a) * e.def.proj, vy = sin(a) * e.def.proj, weighted = false,
    rot = 0, rotv = 0, r = 3.5, dmg = e.def.dmg, life = 600, src = e.def.name})
  sfx{wave = "sq50", freq = vary(600), slide = -300, ms = 120, vol = 0.3}
  e.anim = "fire"
  wait(0.12)
  e.anim = "idle"
  wait(rrand(1.0, 3.0))
end

local function pick(p, sets)
  local roll, acc = flr(rnd(100)) + 1, 0
  for i = 1, #p do
    acc += p[i]
    if roll <= acc then return sets[i] end
  end
  return sets[#sets]
end

local BRAIN = {}
BRAIN.skeleton = function(e, state)
  local sets = {function() walk_set(e, "to", 0.2, 0.75) end, function() walk_set(e, "away", 0.2, 0.75) end,
    function() walk_set(e, "stop", 0.2, 0.75) end, function() throw_bone(e, -72) return true end, function() throw_bone(e, -85) return true end}
  local rows = {melee = {10, 10, 0, 30, 50}, proj = {10, 10, 0, 40, 40}, engage = {40, 40, 20, 0, 0}, wander = {40, 40, 20, 0, 0}}
  return pick(rows[state], sets), {30, 30, 40}, sets
end
BRAIN.knight = function(e, state)
  local sets = {function() walk_set(e, "to", 0.2, 1.0) end, function() walk_set(e, "away", 0.2, 1.0) end,
    function() walk_set(e, "stop", 0.2, 1.0) end, function() throw_spear(e) return true end}
  local rows = {melee = {20, 15, 0, 65}, proj = {20, 20, 10, 50}, engage = {55, 30, 0, 15}, wander = {0, 0, 100, 0}}
  return pick(rows[state], sets), {55, 25, 20}, sets
end
BRAIN.eyeball = function(e, state)
  local sets = {function() eye_fire(e) end, function() wait(rrand(0.2, 0.5)) end}
  return pick(state == "wander" and {0, 100} or {100, 0}, sets), nil, sets
end

local function brain_loop(e)
  local d = e.def
  while true do
    local away = dist(hero.x, hero.y - hero.h / 2, e.x, e.y - e.h / 2) * 3   -- Distance scaled by 3 to the units of melee, projr and engage.
    local state = away >= d.engage and "wander" or away >= d.projr and "engage" or away >= d.melee and "proj" or "melee"
    local set, coolp, sets = BRAIN[e.kind](e, state)
    local attacked = set()
    if attacked and d.cool > 0 then
      local t = d.cool
      while t > 0 do
        local n0 = e.age
        pick(coolp, sets)()
        t -= (e.age - n0) / 60
      end
    end
  end
end

function spawn_enemy(kind, x, y, room)   -- A weighted enemy is placed on the floor below (x, y).
  local def = EN[kind]
  local e = {kind = kind, def = def, x = x, y = y, w = def.w, h = def.h, hp = def.hp, face = -1, dir = -1,
    speed = 0, ax = 0, vy = 0, inv = 0, pinv = 0, flash = 0, anim = "idle", age = 0, room = room, bob = rnd(1)}
  if def.weighted then
    local tx, ty = flr(e.x / T), flr(e.y / T)
    while ty < MAP_H - 1 and not is_solid(tx, ty) do ty += 1 end
    e.y = ty * T
  else
    e.y += e.h
  end
  e.co = coroutine.create(function() brain_loop(e) end)
  add(enemies, e)
  return e
end

function spawn_enemies()
  enemies, shots, coins = {}, {}, {}
  for en in all(ENEMIES) do spawn_enemy(en[1], en[3], en[4], en[5]) end
end

function enemy_weapon_box(e)
  local d = e.def
  return {x = e.x - d.cw / 2, y = e.y - d.cb - d.ch, w = d.cw, h = d.ch}
end

function enemy_hit(e, dmg, fromx, kb, proj, noknock)
  if e.hp <= 0 or (proj and e.pinv or e.inv) > 0 then return end
  e.hp -= dmg
  if proj then e.pinv = E_INVINC else e.inv = E_INVINC end
  e.flash = 6
  popup(tostr(dmg), e.x, e.y - e.h - 6)
  sfx{wave = "noise", freq = vary(700), slide = -300, ms = 80, vol = 0.4}
  emit("sparks", e.x, e.y - e.h / 2, 6)
  if e.def.knock and not noknock then
    e.speed = 0
    e.ax = e.x < fromx and -kb[1] or kb[1]
    e.vy = -kb[2]
  end
  if e.hp <= 0 then enemy_kill(e) end
end

function enemy_kill(e)
  e.dead = true
  del(enemies, e)
  emit("smoke", e.x, e.y - e.h / 2, 10)
  sfx{wave = "noise", freq = 300, slide = -250, ms = 260, vol = 0.45}
  kills += 1
  if rnd(1) < MONEY_CHANCE then
    local g = (flr(rnd(e.def.gold[2] - e.def.gold[1] + 1)) + e.def.gold[1]) * 10 + 2
    for i = 1, g // COIN_VALUE do
      add(coins, {x = e.x, y = e.y - e.h / 2, vx = rrand(-200, 200), vy = rrand(-700, -450), t = 0})
    end
  end
end

local function in_room(e, b)
  local r = ROOMS[e.room]
  local rx, rw = r[1] * T, r[3] * T
  return b.x >= rx and b.x + b.w <= rx + rw
end

function enemies_update()
  for e in all(enemies) do
    e.age += 1
    local ok, err = coroutine.resume(e.co)
    if not ok then printh(err) end
    if e.inv > 0 then e.inv -= DT end
    if e.pinv > 0 then e.pinv -= DT end
    if e.flash > 0 then e.flash -= 1 end
    if e.def.weighted then
      local b = {x = e.x - e.w / 2, y = e.y - e.h, w = e.w, h = e.h}
      local dx = 0
      if e.inv <= 0 and e.speed > 0 then dx = e.dir * e.speed * K end
      if dx ~= 0 then
        local probe = {x = b.x + dx + (dx > 0 and b.w or -1), y = b.y + b.h, w = 1, h = 1}
        if not box_hits(probe.x, probe.y, 1, 1) then dx = 0 e.speed = 0 end
      end
      local ox = b.x
      local hx = move_body(b, dx + e.ax * K, 0)
      if hx or not in_room(e, b) then b.x = ox e.speed = 0 end
      e.vy = min(e.vy + GRAVITY * DT, TERMINAL)
      move_body(b, 0, e.vy * K)
      local fy = e.vy >= 0 and floor_below(b, 2)
      if fy then b.y = fy - b.h e.vy = 0 e.ax = 0 end
      e.x, e.y = b.x + b.w / 2, b.y + b.h
    end
  end
end

function shots_update()
  for s in all(shots) do
    if s.weighted then s.vy = min(s.vy + GRAVITY * DT, TERMINAL) end
    s.x += s.vx * K
    s.y += s.vy * K
    s.rot += s.rotv * DT
    s.life -= 1
    if s.terrain and box_hits(s.x - 2, s.y - 2, 4, 4) then
      emit("sparks", s.x, s.y, 5) del(shots, s)
    elseif s.life <= 0 or s.y > MAP_H * T + 60 or s.x < -60 or s.x > MAP_W * T + 60 then
      del(shots, s)
    end
  end
end

function coins_update(h)
  for c in all(coins) do
    c.t += 1
    local b = {x = c.x - 3, y = c.y - 3, w = 6, h = 6}
    move_body(b, c.vx * K, 0)
    c.vy = min(c.vy + GRAVITY * DT, TERMINAL)
    local _, hy = move_body(b, 0, c.vy * K)
    if hy then c.vy = c.vy > 0 and -c.vy * 0.3 or 0 c.vx *= 0.6 end
    c.x, c.y = b.x + 3, b.y + 3
    if c.t > 15 and overlap(b, hero_body(h)) then
      del(coins, c)
      gold += COIN_VALUE
      popup("+10", c.x, c.y - 8)
      sfx{wave = "sq25", freq = vary(1300), slide = 600, ms = 70, vol = 0.3}
    end
  end
end
