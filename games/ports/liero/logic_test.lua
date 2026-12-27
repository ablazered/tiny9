-- Logic tests that are appended to main.lua. Each test is a coroutine that yields after heavy steps (limit: 2M VM instructions per update()).
local fails, notes = {}, {}
local function expect(c, msg) if not c then fails[#fails + 1] = msg end end
local function note(s) notes[#notes + 1] = s end
local yield = coroutine.yield
local tests = {}
local function test(fn) tests[#tests + 1] = coroutine.create(fn) end

Opt.bonuses = 0
local real_slot = Wm.slot                              -- The game starts every weapon empty and reloads it first. Most checks need a full magazine.
local function full_slot(id) local s = real_slot(id); s.ammo = WP[id].ammo; return s end
Wm.slot = full_slot
local function ai_off() Ai.think = function(w) for _, k in ipairs({ "l", "r", "u", "d", "fire", "change", "jump", "dig" }) do w.c[k] = false; w.once[k] = false end end end
local real_think = Ai.think
local function ai_on() Ai.think = real_think end
local function arena(x0, y0, x1, y1)
  M.clear(); Ob.clear(); Bn.clear(); Gm.shake, Gm.it = 0, nil
  ai_off()
  M.air_rect(x0, y0, x1, y1)
  local a, b = Wm.new(1, true), Wm.new(2, false)
  Gm.worms[1], Gm.worms[2] = a, b
  return a, b
end
local function put(w, x, y, dir)
  w.x, w.y, w.vx, w.vy, w.vis, w.hp = itof(x), itof(y), 0, 0, true, K.HEALTH
  w.dir, w.aim = dir or 1, itof((dir or 1) == 1 and 96 or 32)
end
local function ticks(n, f)
  for i = 1, n do
    if f then f(i) end
    Gm.tick()
    if i % 5 == 0 then yield() end
  end
end
local function newgame()
  Gen.start()
  repeat yield() until Gen.pump()
  Gm.populate_now()
end
local function boom()
  for _, o in ipairs(Gm.so) do if o.s.damage > 0 then return true end end
  return false
end
local function equip(w, name)
  local id = WI[name] or name
  w.wp[1] = Wm.slot(id); w.cur = 1
end
local function until_(cond, f, max)
  local n = 0
  while not cond() and n < max do
    if f then f(n) end
    Gm.tick(); n = n + 1
    if n % 5 == 0 then yield() end
  end
  return n
end
local function wall(x, y0, y1, rock)
  for y = y0, y1, 3 do M.add_dirt(x, y, 3); if rock then M.to_rock(x, y, 3) end end
end
local function hold(w, ...) for _, k in ipairs({ "l", "r", "u", "d", "fire", "change", "jump", "dig" }) do w.c[k] = false end
  for _, k in ipairs({ ... }) do w.c[k] = true end end
local function px(w) return ftoi(w.x), ftoi(w.y) end

local pad = { cur = 0, prev = 0 }
btn = function(b) return (pad.cur & (1 << b)) ~= 0 end
btnp = function(b) return (pad.cur & (1 << b)) ~= 0 and (pad.prev & (1 << b)) == 0 end
local function frames(mask, n)
  for _ = 1, n or 1 do
    pad.prev, pad.cur = pad.cur, mask
    Gm.update()
  end
  yield()
end
local function play_arena(x0, y0, x1, y1)
  local a, b = arena(x0, y0, x1, y1)
  Gm.state = "play"; Gm.pad_reset(); ai_off()
  pad.prev, pad.cur = 0, 0
  return a, b
end

test(function()
  local a = arena(50, 50, 60, 60)
  M.to_rock(200, 100, 8)
  local rock0 = M.count(150, 60, 250, 140, M.rock)
  expect(M.dirt(100, 100) and not M.dirt(55, 55), "dirt where there was no cave, air inside the box")
  local row0 = M.row(100)
  M.carve(100, 100, 10)
  expect(not M.dirt(100, 100) and not M.dirt(108, 100) and not M.dirt(100, 109), "crater of radius 10 is empty")
  expect(M.dirt(100 + 12, 100) and M.dirt(100, 100 + 12), "dirt outside the crater stays")
  expect(M.row(100) ~= row0, "the drawn row changes after a crater")
  M.carve(200, 100, 14)
  expect(M.count(150, 60, 250, 140, M.rock) == rock0 and M.rock(200, 100), "rock survives a crater that covers it (" .. rock0 .. " px)")
  M.carve(2, 100, 12); M.carve(300, 2, 12); M.carve(LW - 1, 200, 12)
  expect(not M.dirt(0, 100) and not M.dirt(300, 0) and not M.dirt(LW - 1, 200) and not M.rock(0, 100), "there is no frame: the border is dirt like the rest, a crater clears it")
  expect(M.solid(-5, 100) and M.solid(LW + 100, 100) and M.solid(100, LH + 50), "outside the level is solid")
  local row = M.row(100)
  local function bit(x) return (string.byte(row, x // 8 + 1) >>> (7 - x % 8)) & 1 end
  expect(bit(200) == 1, "rock is drawn solid")
  expect(bit(300) + bit(301) == 1, "dirt is drawn as a checker (one of two neighbors)")
  expect(bit(100) == 0, "air is not drawn")
  M.add_dirt(100, 100, 5)
  expect(M.dirt(100, 100), "dirt can be added")
end)

-- The level generator that this test checks is from OpenLiero Level::generateRandom.
test(function()
  local sig = {}
  for _, seed in ipairs({ 11, 12, 11 }) do
    srand(seed / 4096); Gen.start()
    repeat yield() until Gen.pump()
    local s = 0
    for y = 0, LH - 1, 7 do for x = 0, LW - 1, 3 do s = (s * 31 + (M.dirt(x, y) and 1 or 0) + (M.rock(x, y) and 2 or 0)) % 1000003 end end
    sig[#sig + 1] = s
    local air, rock, cells = 0, 0, 0
    for y = 20, LH - 21, 3 do
      for x = 20, LW - 21, 3 do
        cells = cells + 9
        if not M.solid(x, y) then air = air + 9 elseif M.rock(x, y) then rock = rock + 9 end
      end
      if y % 30 == 2 then yield() end
    end
    expect(air > 0.005 * cells and air < 0.6 * cells, "seed " .. seed .. ": between 0.5% and 60% of the level is air, " .. air .. " of " .. cells)
    expect(rock > 0.01 * cells and rock < 0.2 * cells, "seed " .. seed .. ": between 1% and 20% rock, " .. rock .. " of " .. cells)
    local ax, ay = Gen.spawn(nil, nil, nil, nil)
    local bx, by = Gen.spawn(ax, ay, nil, nil)
    expect(iabs(ax - bx) > 160 or iabs(ay - by) > 160, "seed " .. seed .. ": the spawn places are more than 160 px apart on an axis")
    expect(M.count(ax - 3, ay - 4, ax + 3, ay + 4, M.rock) == 0 and M.count(bx - 3, by - 4, bx + 3, by + 4, M.rock) == 0, "seed " .. seed .. ": no rock at the spawn places")
    expect(M.solid(ax, ay + 4) or ay + 4 >= LH, "seed " .. seed .. ": the spawn place is on the ground")
    local w = Wm.new(1, true)
    Wm.place(w, ax, ay)
    expect(M.count(ax - 3, ay - 4, ax + 3, ay + 4, M.solid) == 0, "seed " .. seed .. ": a worm that appears has cut itself free")
    note("seed " .. seed .. ": air " .. air .. " px, rock " .. rock .. " px of " .. cells .. ", spawns (" .. ax .. "," .. ay .. ") (" .. bx .. "," .. by .. ")")
    yield()
  end
  expect(sig[1] == sig[3] and sig[1] ~= sig[2], "same seed gives the same level, another seed another level")
end)

test(function()
  local a, b = arena(50, 50, 300, 200)
  put(a, 100, 80); put(b, 280, 80)
  hold(a); hold(b)
  ticks(1)
  expect(a.vy == K.WormGravity, "first tick of free fall: vy = WormGravity, got " .. a.vy)
  ticks(9)
  expect(a.vy == 10 * K.WormGravity, "10 ticks of free fall: vy = 10 g")
  ticks(300)
  local _, y = px(a)
  expect(a.vy == 0 and y >= 196 and y <= 198, "lands on the floor (y 196..198), got y " .. y .. " vy " .. a.vy)
  expect(a.re[RU] > 0, "standing: the feet touch the ground")
  local y_raw = a.y
  local top, jumps, prev = a.y, 0, true
  hold(a, "jump")
  ticks(200, function()
    if prev and not a.able_jump then jumps = jumps + 1; prev = false end
    if a.able_jump then prev = true end
    if a.y < top then top = a.y end
  end)
  -- JumpForce 56064 and gravity 1500 are from OpenLiero.
  local model = 56064 + 37 * 56064 - 1500 * 37 * 38 // 2
  local rise = y_raw - top
  expect(iabs(rise - model) <= model // 20, "jump height " .. model .. " (16.4 px) within 5%, got " .. rise .. " (" .. string.format("%.2f", rise / FR) .. " px)")
  expect(jumps == 1, "holding the jump button jumps once, counted " .. jumps)
  hold(a); ticks(100)
  local x0 = a.x
  local maxv = 0
  hold(a, "r"); ticks(60, function() if a.vx > maxv then maxv = a.vx end end)
  local vlim, v, dist = 3000 / (1 - 0.89), 0, 0
  for _ = 1, 60 do v = v * 0.89; dist = dist + v; v = v + 3000 end
  expect(iabs(maxv - vlim) <= vlim * 0.05, "walking speed settles at " .. math.floor(vlim) .. " within 5%, max " .. maxv)
  expect(iabs((a.x - x0) - dist) <= dist * 0.05, "60 ticks of walking cover " .. string.format("%.1f", dist / FR) .. " px within 5%, got " .. string.format("%.1f", (a.x - x0) / FR))
  hold(a, "l"); ticks(3)
  expect(a.dir == 0 and ftoi(a.aim) == 32, "turning left mirrors the aim (96 -> 32), got " .. ftoi(a.aim))
  hold(a); ticks(80)
  expect(a.vx == 0, "friction stops the worm")
  hold(a, "r"); ticks(2); hold(a)
  hold(a, "u"); ticks(120)
  expect(ftoi(a.aim) == K.AimMinRight, "aim up stops at 64, got " .. ftoi(a.aim))
  hold(a, "d"); ticks(200)
  expect(ftoi(a.aim) == K.AimMaxRight, "aim down stops at 116, got " .. ftoi(a.aim))
  a, b = arena(50, 50, 140, 200)
  put(a, 100, 197); put(b, 60, 60); hold(a, "r")
  local maxx, inside = 0, false
  ticks(300, function() local x, y = px(a); if x > maxx then maxx = x end; if M.solid(x, y) then inside = true end end)
  expect(maxx <= 140 and not inside, "a dirt wall stops the worm (max x " .. maxx .. ")")
  a, b = arena(50, 50, 140, 200)
  for y = 150, 200, 6 do M.to_rock(146, y, 8) end
  put(a, 100, 197); put(b, 60, 60); hold(a, "r"); maxx, inside = 0, false
  ticks(300, function() local x, y = px(a); if x > maxx then maxx = x end; if M.solid(x, y) then inside = true end end)
  expect(maxx <= 141 and not inside, "a rock wall stops the worm (max x " .. maxx .. ")")
  a, b = arena(50, 150, 300, 200)
  put(a, 100, 197); put(b, 280, 160); hold(a, "jump")
  local miny = 999
  ticks(150, function() local _, y = px(a); if y < miny then miny = y end; if M.solid(px(a)) then inside = true end end)
  expect(miny >= 150 + 4 and not inside, "the ceiling at y=150 stops the jump (min y " .. miny .. ")")
end)

test(function()
  local a, b = arena(50, 50, 300, 215)
  put(a, 150, 150); put(b, 280, 205)
  a.aim, a.dir = itof(64), 1
  hold(a, "change"); a.once.jump = true
  ticks(1)
  hold(a)
  expect(a.rope.out and not a.rope.attached, "START (change) + B throws the hook")
  local n = 0
  while not a.rope.attached and n < 60 do ticks(1); n = n + 1 end
  expect(a.rope.attached and a.rope.len == K.NRAttachLength, "the hook sticks into the ceiling; length " .. a.rope.len .. " after " .. n .. " ticks")
  expect(ftoi(a.rope.y) <= 49 and ftoi(a.rope.y) >= 45, "hook sticks at the ceiling, y " .. ftoi(a.rope.y))
  local ax, ay = ftoi(a.rope.x), ftoi(a.rope.y)
  a.vx = itof(1) // 2
  ticks(150)
  local maxd, signs, lastsign = 0, 0, 0
  a.vx = itof(1) // 2
  ticks(400, function()
    local x, y = px(a)
    local d = vlen(x - ax, y - ay)
    if d > maxd then maxd = d end
    local s = a.vx > 2000 and 1 or (a.vx < -2000 and -1 or 0)
    if s ~= 0 and s ~= lastsign then signs = signs + 1; lastsign = s end
  end)
  expect(maxd <= 40, "the rope keeps the worm within 40 px of the hook (28 px long, elastic), max " .. maxd)
  expect(signs >= 3, "the worm swings: horizontal speed changes sign " .. signs .. " times")
  local _, y1 = px(a)
  expect(y1 > ay + 10, "the worm hangs below the hook")
  hold(a, "change", "u"); ticks(30); hold(a)
  expect(a.rope.len == K.NRMinLength, "rope pulled in to the minimum, len " .. a.rope.len)
  hold(a, "change", "d"); ticks(20); hold(a)
  expect(a.rope.len == K.NRMinLength + 20 * K.NRReleaseVel, "rope let out 24 per tick, len " .. a.rope.len)
  local vy0 = a.vy
  hold(a, "jump"); ticks(1); hold(a)
  expect(not a.rope.out, "B releases the rope")
  ticks(1)
  expect(a.vy - vy0 == 2 * K.WormGravity, "after release the worm falls freely: vy grows by g per tick, " .. (a.vy - vy0))
  put(a, 150, 150); a.aim, a.dir = itof(96), 1; a.vy = 0
  hold(a, "change"); a.once.jump = true; ticks(1); hold(a)
  local hy0 = ftoi(a.rope.y)
  ticks(30)
  expect(ftoi(a.rope.y) > hy0 or a.rope.attached, "a flying hook is pulled down by gravity")
end)

local function duel(dist, wi, hp)
  local a, b = arena(30, 60, 370, 200)
  put(a, 60, 197); put(b, 60 + dist, 197)
  equip(a, wi)
  b.hp = hp or K.HEALTH
  hold(a); hold(b)
  return a, b
end
local function settle(maxn)
  local n = 0
  while (#Gm.wo > 0 or #Gm.no > 0) and n < (maxn or 700) do ticks(1); n = n + 1 end
  return n
end
local function pin(a) a.vx, a.vy = 0, 0 end

test(function()
  local a, b = duel(100, "BAZOOKA")
  hold(a, "fire"); ticks(1, function() pin(a) end); hold(a)
  expect(a.wp[1].ammo == 2 and a.wp[1].delay >= 73, "bazooka: one shot, ammo 3 -> 2, delay 75")
  expect(#Gm.wo == 1 and ftoi(Gm.wo[1].x) == 66, "bazooka: a shot made by the worm is first moved on the next tick (shots run before worms)")
  settle()
  local loss = K.HEALTH - b.hp
  expect(loss >= 12 and loss <= 70, "bazooka: damage of a hit is 12 + blast + splinters, got " .. loss)
  note("bazooka: one direct hit costs " .. loss .. " hp")
  a, b = duel(100, "BAZOOKA")
  Wm.fire(a)
  local v, d, n_model = 131072, 0, 0
  while 66 * FR + d < 158 * FR do d = d + v; v = v + 1966; n_model = n_model + 1 end
  local n = until_(boom, function() pin(a); pin(b) end, 100)
  expect(n == n_model and n == 37, "bazooka: the rocket reaches a worm 100 px away after " .. n_model .. " ticks (37), got " .. n)
  a, b = duel(250, "BAZOOKA")
  wall(150, 150, 200, false)
  local d0 = M.count(140, 150, 160, 200, M.dirt)
  hold(a, "fire"); ticks(1, function() pin(a) end); hold(a)
  settle()
  expect(M.count(140, 150, 160, 200, M.dirt) < d0 - 40, "bazooka: the crater removes dirt, " .. d0 .. " -> " .. M.count(140, 150, 160, 200, M.dirt))
  a, b = duel(250, "BAZOOKA")
  b.x, b.y = itof(370), itof(60)
  hold(a, "fire")
  ticks(80, function() pin(a); b.hp = 100; b.vy = 0; b.y = itof(60) end)
  expect(3 - a.wp[1].ammo == 2, "bazooka: 80 ticks of held fire make 2 shots (delay 75), ammo " .. a.wp[1].ammo)
  ticks(80, function() pin(a); b.hp = 100; b.vy = 0; b.y = itof(60) end)
  expect(a.wp[1].loading > 300, "bazooka: after the third shot it reloads, loading " .. a.wp[1].loading)
  local min_ammo = 3
  local n = until_(function() return a.wp[1].loading == 0 end, function()
    pin(a); b.hp = 100; b.vy = 0; b.y = itof(60)
    if a.wp[1].loading > 0 and a.wp[1].ammo < min_ammo then min_ammo = a.wp[1].ammo end
  end, 600)
  expect(n >= 320 and n <= 410, "bazooka: reload takes 410 ticks in all, " .. n .. " more after 80 ticks")
  expect(min_ammo == 3, "bazooka: fire is held all the time, yet nothing is fired while loading (ammo went down to " .. min_ammo .. ")")
  expect(a.wp[1].ammo == 2 and a.wp[1].delay == 75, "bazooka: the first shot comes in the very tick the reload ends")
  hold(a)
end)

test(function()
  local a, b = duel(40, "SHOTGUN")
  hold(a, "fire"); ticks(1, function() pin(a) end); hold(a)
  expect(a.wp[1].ammo == 4 and #Gm.wo == 15, "shotgun: one shot = 15 pellets, ammo 5 -> " .. a.wp[1].ammo .. ", pellets " .. #Gm.wo)
  expect(a.wp[1].delay >= 55, "shotgun: delay 57 ticks")
  settle()
  local loss = K.HEALTH - b.hp
  expect(loss >= 8 and loss <= 40, "shotgun: 15 pellets of 1 damage at 40 px, got " .. loss)
  note("shotgun at 40 px: " .. loss .. " hp")
  a, b = duel(40, "SHOTGUN")
  hold(a, "fire")
  local shots, ammo_max = 0, 0
  local real = Wm.fire
  Wm.fire = function(w) if w == a then shots = shots + 1 end; return real(w) end
  ticks(500, function() pin(a); b.hp = 100; b.vx = 0; if a.wp[1].loading > 0 then ammo_max = math.max(ammo_max, a.wp[1].ammo) end end)
  Wm.fire = real
  hold(a)
  expect(shots == 6, "shotgun: 5 shots, a reload of 235 ticks, then the sixth shot, in 500 ticks: " .. shots .. " shots")
  expect(a.wp[1].ammo == 4 and ammo_max == 5, "shotgun: the magazine is full again after the reload (ammo " .. a.wp[1].ammo .. ")")
end)

test(function()
  local a, b = duel(100, "GRENADE")
  put(a, 60, 197)
  for _, c in ipairs({ { 0, 15 }, { 10, 11 }, { 19, 7 }, { 20, 0 } }) do
    b.hp = 100; put(b, 200 + c[1], 197); b.hp = 100
    Ob.explode(SO.large_explosion, 200, 197, 1)
    expect(100 - b.hp == c[2], "large blast at distance " .. c[1] .. " px costs " .. c[2] .. ", got " .. (100 - b.hp))
  end
  b.hp = 100; put(b, 300, 197)
  Ob.explode(SO.small_explosion, 300, 197, 1)
  expect(b.hp == 95, "small blast costs 5 at the center")
end)

test(function()
  local a, b = duel(300, "GRENADE")
  put(a, 60, 197)
  hold(a, "fire"); ticks(1); hold(a)
  expect(a.wp[1].ammo == 0 or a.wp[1].loading > 0, "grenade: one grenade per magazine, then reload")
  local n, bounced, hit = 0, false, false
  local lastvx = nil
  while not boom() and n < 200 do
    ticks(1, function() pin(a) end)
    n = n + 1
    local g = Gm.wo[1]
    if g and lastvx and g.vx * lastvx < 0 then bounced = true end
    if g then lastvx = g.vx end
  end
  expect(n >= 104 and n <= 116, "grenade explodes after 105..115 ticks, got " .. n)
  expect(#Gm.no >= 30, "grenade: splinters appear (50 requested), got " .. #Gm.no)
  expect(b.hp == 100, "grenade: nothing hit far away")
  note("grenade fuse " .. n .. " ticks, splinters " .. #Gm.no)
  a, b = duel(40, "GRENADE")
  hold(a, "fire"); ticks(1); hold(a)
  local lost = 0
  ticks(25, function() pin(a); if b.hp < 100 then lost = lost + 1 end end)
  expect(lost == 0, "grenade does not hurt on contact")
end)

test(function()
  local a, b = duel(60, "MINIGUN")
  hold(a, "fire")
  ticks(40, function() pin(a); pin(b) end)
  hold(a)
  local loss = K.HEALTH - b.hp
  expect(a.wp[1].ammo == 30, "minigun: one bullet per tick, 40 ticks use 40 of 70 rounds, ammo " .. a.wp[1].ammo)
  expect(loss >= 20 and loss <= 40, "minigun: the bullets of the first 20 ticks arrive (2.6 px/tick over 52 px), 2 damage each, got " .. loss)
  until_(function() return #Gm.wo == 0 end, function() pin(a); pin(b) end, 100)
  loss = K.HEALTH - b.hp
  expect(loss >= 76 and loss <= 84, "minigun: 40 bullets of 2 damage = 80 within 5%, got " .. loss)
  note("minigun 40 ticks at 60 px: " .. loss .. " hp")
  hold(a, "fire"); ticks(40, function() pin(a); b.hp = 100; pin(b) end); hold(a)
  expect(a.wp[1].loading > 0 and a.wp[1].loading <= 500, "minigun: empty, reloading 500 ticks, loading " .. a.wp[1].loading)
end)

test(function()
  local a, b = duel(250, "LASER")
  hold(a, "fire"); ticks(1); hold(a)
  expect(b.hp == 100 and a.wp[1].ammo == 79, "laser: fired in tick 1, the beam runs in tick 2 (shots run before worms)")
  ticks(1)
  expect(b.hp == 99 and a.wp[1].ammo == 79, "laser: instant hit for 1, hp " .. b.hp .. " ammo " .. a.wp[1].ammo)
  hold(a, "fire"); ticks(9, function() pin(a); pin(b) end); hold(a); ticks(1)
  expect(b.hp == 90, "laser: 10 shots = 10 damage, hp " .. b.hp)
  local sx = Wm.sight(a)
  expect(sx > ftoi(a.x) + 100, "laser: the sight line (drawn as the beam while fire is held) runs on to the first solid pixel, x " .. sx)
  a, b = duel(250, "LASER")
  wall(150, 150, 200, true)
  hold(a, "fire"); ticks(5, function() pin(a) end); hold(a)
  expect(b.hp == 100, "laser: rock blocks the beam")
  a, b = duel(250, "LASER")
  wall(150, 150, 200, false)
  local d1 = M.count(140, 150, 160, 200, M.dirt)
  hold(a, "fire"); ticks(5, function() pin(a) end); hold(a)
  expect(M.count(140, 150, 160, 200, M.dirt) < d1 and b.hp == 100, "laser: digs a hole where it hits dirt")
  a, b = duel(250, "LASER")
  hold(a, "fire")
  local n = until_(function() return a.wp[1].loading > 0 end, function() pin(a); b.hp = 100; pin(b) end, 200)
  hold(a)
  expect(n >= 79 and n <= 82 and a.wp[1].loading > 390, "laser: 80 rounds then reload 400, rounds fired " .. n .. " loading " .. a.wp[1].loading)
end)

test(function()
  srand(5 / 4096); newgame()
  local p, e = Gm.worms[1], Gm.worms[2]
  hold(p); hold(e)
  expect(p.vis and e.vis and p.lives == K.LIVES and e.lives == K.LIVES and p.hp == 100, "a new game: both worms alive, " .. K.LIVES .. " lives, 100 hp")
  local ex, ey = px(e)
  Wm.damage(e, 99, 1); ticks(1)
  expect(e.hp == 1 and e.vis, "99 damage leave 1 hp")
  Wm.damage(e, 1, 1); ticks(1)
  expect(not e.vis and e.lives == K.LIVES - 1 and e.killed == K.DEAD_TICKS, "0 hp: the worm dies, one life less, " .. K.DEAD_TICKS .. " ticks of death")
  expect(p.kills == 1 and e.kills == 0, "the kill is credited to the shooter")
  e.ready = true                                       -- The computer worm respawns only after it presses fire. The test AI is off, so the test sets this flag directly.
  local n = until_(function() return e.vis end, nil, 600)
  local nx, ny = px(e)
  expect(e.vis and e.hp == 100 and n >= 150 and n <= 150 + 130, "the worm comes back after 150 ticks of death, the place search and the scroll of the logical view, " .. n)
  expect(not M.solid(nx, ny) and (iabs(nx - ftoi(p.x)) > 160 or iabs(ny - ftoi(p.y)) > 160), "it appears in free air, 160 px from the player")
  note("respawn after " .. n .. " ticks")
  Wm.damage(p, 100, 2); ticks(1)
  expect(not p.vis and p.lives == K.LIVES - 1, "the player dies too")
  n = until_(function() return p.vis end, nil, 600)
  expect(not p.vis and n == 600, "without a button the player stays dead (no timer in the original), " .. n)
  p.once.fire = true
  n = until_(function() return p.vis end, nil, 300)
  expect(p.vis and n <= 130, "pressing fire brings the player back as soon as the logical view has scrolled to the place: " .. n)
  Wm.damage(p, 100, 2); ticks(1)
  expect(p.lives == K.LIVES - 2 and e.kills == 2, "lives " .. p.lives .. ", kills of the computer " .. e.kills)
  p.once.fire = true; e.ready = true
  until_(function() return p.vis and e.vis end, nil, 600)
  -- Intended spawn quirks: deltaX is the old X itself, and the last place counts only when oldX <= 160.
  local qx, qy = Gen.spawn(nil, nil, 100, 150)
  expect(iabs(150 - qy) > 160, "the place of the last death (x 100, y 150) is avoided in y, got y " .. qy)
  local rx, ry = Gen.spawn(nil, nil, 300, 150)
  expect(rx ~= nil, "oldX > 160: the last place is ignored (the original's deltaX bug)")
  Wm.damage(e, 100, 2); ticks(1)
  expect(e.kills == 2 and e.lives == K.LIVES - 2, "suicide: no kill for anybody")
  e.lives = 1; e.hp = 100
  until_(function() return e.vis end, nil, 600)
  Wm.damage(e, 100, 1); ticks(1)
  expect(e.lives == 0 and not e.vis, "last life lost")
  Gm.state = "play"
  local frames = 0
  while Gm.state == "play" and frames < 300 do Gm.update(); frames = frames + 1 end
  expect(Gm.state == "over" and not e.vis and e.lives == 0, "game over after the death animation (" .. frames .. " frames)")
  note("game over " .. frames .. " frames after the last death")
  Gm.update(); ticks(300)
  expect(not e.vis, "no respawn without lives")
end)

local fire_count = 0
local real_fire = Wm.fire
Wm.fire = function(w) if w.id == 2 then fire_count = fire_count + 1 end; return real_fire(w) end
test(function()
  local kills_levels, hurt_levels, windows, stalls_total, hits = 0, 0, 0, 0, {}
  for seed = 1, 20 do
    srand((seed * 7 + 1) / 4096); newgame(); ai_on()
    local p, e = Gm.worms[1], Gm.worms[2]
    local fhit, stalls, f = nil, 0, 0
    local lx, ly = px(e)
    local path, shots0 = 0, fire_count
    local dist0 = vlen(lx - ftoi(p.x), ly - ftoi(p.y))
    while f < 3000 and Gm.state == "play" do
      Gm.update(); f = f + 1
      local x, y = px(e)
      if p.vis and e.vis then path = path + iabs(x - lx) + iabs(y - ly) end
      lx, ly = x, y
      if not fhit and (p.hp < K.HEALTH or p.lives < K.LIVES) then fhit = f end
      if f % 300 == 0 then
        windows = windows + 1
        if p.vis and e.vis and path < 20 and fire_count == shots0 then stalls = stalls + 1 end
        path, shots0 = 0, fire_count
      end
      if f % 5 == 0 then yield() end
    end
    stalls_total = stalls_total + stalls
    if p.lives < K.LIVES then kills_levels = kills_levels + 1 end
    if fhit then hurt_levels = hurt_levels + 1 end
    expect(stalls <= 10, "seed " .. seed .. ": " .. stalls .. " windows of 300 frames without walking or shooting")
    hits[#hits + 1] = (fhit or -1) .. (p.lives < K.LIVES and "k" or "")
  end
  expect(hurt_levels >= 8, "the ported DumbLieroAI hurts the idle player within 3000 frames on at least 8 of 20 levels, " .. hurt_levels)
  expect(kills_levels >= 3, "the ported DumbLieroAI kills the idle player on at least 3 of 20 levels, " .. kills_levels)
  note("AI first hit frame per level (k = killed it): " .. table.concat(hits, " "))
  note("AI: " .. windows .. " windows, " .. stalls_total .. " stalled; hurt on " .. hurt_levels .. ", kills on " .. kills_levels .. " of 20 levels")
end)

local function self_loss(wi, aim, dir)
  local a, b = arena(20, 20, 380, 205)
  put(a, 200, 100, dir); put(b, 30, 30)
  equip(a, wi); a.aim = itof(aim)
  Wm.fire(a)
  for _ = 1, 12 do pin(a); pin(b); Gm.tick() end
  return K.HEALTH - a.hp
end
test(function()
  local worst, who = 0, {}
  for aim = 100, 116 do
    worst = worst + self_loss(WI.LASER, aim, 1) + self_loss(WI.LASER, 128 - aim, 0)
    yield()
  end
  expect(worst == 0, "laser at aims 100..116 (right) and 28..12 (left) never hurts the shooter, total " .. worst)
  for wi = 1, #WP do                                   -- A weapon with a trail that explodes or sprays at the shooter hurts the shooter by design, so the test skips that weapon.
    local d = WP[wi]
    local loss = ((d.otrail and d.otrail.damage > 0) or (d.ptrail and d.ptrail.hitDamage > 0)) and 0 or self_loss(wi, 116, 1) + self_loss(wi, 12, 0)
    if loss > 0 then who[#who + 1] = WP[wi].name .. " " .. loss end
    yield()
  end
  note("weapons that hurt their shooter at the steepest aims (no guard in the original): " .. (#who > 0 and table.concat(who, ", ") or "none"))
  local a, b = arena(20, 20, 380, 205)
  put(a, 200, 100, 1); put(b, 30, 30)
  Ob.fire(WP[WI.MINIGUN], 96, 0, 0, itof(210), itof(100), 1, 260)
  Gm.wo[1].vx = -itof(3)
  for _ = 1, 6 do pin(a); Ob.step() end
  expect(a.hp < K.HEALTH, "a shot that comes back can hit the shooter")
end)

test(function()
  local a = play_arena(30, 100, 370, 200)
  put(a, 100, 197); put(Gm.worms[2], 300, 197)
  frames(0, 2)
  frames((1 << START), 3); frames(0, 2)
  expect(a.cur == 2, "a START tap (3 frames, nothing else) selects the next weapon, " .. a.cur)
  frames((1 << START), 7); frames(0, 2)
  expect(a.cur == 3, "a START press of 7 frames is still a tap, " .. a.cur)
  frames((1 << START), 8); frames(0, 2)
  expect(a.cur == 3, "a START press of 8 frames is a hold, not a tap, " .. a.cur)
  frames((1 << START), 2); expect(not a.c.change, "a short START press does not stop the worm yet")
  frames((1 << START), 8); expect(a.c.change, "START held 8 frames is 'change'"); frames(0, 2)
  frames((1 << DOWN) | (1 << START), 3); frames(0, 2)
  expect(a.cur == 3, "START pressed while DOWN is down is no tap, " .. a.cur)
  frames((1 << START), 1); frames((1 << START) | (1 << RIGHT), 1); expect(a.c.change, "START + RIGHT is 'change'"); frames(0, 2)
  expect(a.cur == 4, "START held + RIGHT: next weapon, once, and the release is no tap, " .. a.cur)
  frames((1 << START), 1); frames((1 << START) | (1 << LEFT), 1); frames(0, 2)
  expect(a.cur == 3, "START held + LEFT: previous weapon, " .. a.cur)
  frames((1 << START), 1); frames((1 << START) | (1 << LEFT), 1); frames((1 << START), 1); frames((1 << START) | (1 << LEFT), 1); frames(0, 2)
  expect(a.cur == 1, "two LEFT presses under one START hold go back two weapons, " .. a.cur)
  frames((1 << START), 2); frames((1 << START) | (1 << A), 3); frames(0, 2)
  expect(a.wp[1].ammo == 3 and a.cur == 1, "START + A fires nothing (change blocks fire), no tap afterwards")
  frames((1 << A), 1); frames(0, 1)
  expect(a.wp[1].ammo == 2, "A alone fires")
  ai_on()
end)

test(function()
  local a = play_arena(30, 60, 370, 200)
  put(a, 150, 150); put(Gm.worms[2], 300, 197)
  a.aim, a.dir = itof(64), 1
  frames((1 << START), 1); frames((1 << START) | (1 << B), 1)
  expect(a.rope.out, "START held + B throws the rope")
  a.vy = 0
  local n = 0
  while not a.rope.attached and n < 40 do frames(0, 1); n = n + 1 end
  expect(a.rope.attached and a.rope.len == K.NRAttachLength, "the hook holds, length " .. a.rope.len)
  local t0 = Gm.tick_n
  frames((1 << START) | (1 << UP), 3)
  expect(a.rope.len == K.NRAttachLength - K.NRPullVel * (Gm.tick_n - t0), "START + UP pulls the rope in 24 per tick, " .. a.rope.len)
  local len = a.rope.len
  t0 = Gm.tick_n
  frames((1 << START) | (1 << DOWN), 2)
  expect(a.rope.len == len + K.NRReleaseVel * (Gm.tick_n - t0), "START + DOWN lets it out 24 per tick, " .. a.rope.len)
  frames(0, 2); frames((1 << B), 1)
  expect(not a.rope.out, "B releases the rope")
  ai_on()
end)

test(function()
  local a = play_arena(40, 150, 90, 200)
  put(a, 84, 197)
  M.add_dirt(105, 190, 12)
  local d0 = M.count(90, 170, 120, 205, M.dirt)
  frames((1 << START) | (1 << SELECT), 10)
  expect(M.count(90, 170, 120, 205, M.dirt) == d0, "START + SELECT for 10 frames digs nothing")
  frames(0, 2)
  put(a, 84, 197)
  frames((1 << SELECT), 12)
  expect(M.count(90, 170, 120, 205, M.dirt) < d0, "SELECT held digs forward, dirt " .. d0 .. " -> " .. M.count(90, 170, 120, 205, M.dirt))
  ai_on()
end)

test(function()
  srand(3 / 4096); newgame(); ai_off(); Gm.pad_reset()
  local t0, f0 = Gm.tick_n, Gm.frame
  for _ = 1, 30 do Gm.update() end
  expect(Gm.frame - f0 == 30 and Gm.tick_n - t0 == 70, "30 frames run 70 ticks (7 per 3 frames), " .. (Gm.tick_n - t0))
  t0 = Gm.tick_n
  Gm.update(); Gm.update(); Gm.update()
  expect(Gm.tick_n - t0 == 7, "3 frames run 7 ticks")
  ai_on()
end)

test(function()
  local function run(with_draw)
    srand(77 / 4096); newgame(); ai_off(); Gm.frame = 0
    local p, e = Gm.worms[1], Gm.worms[2]
    local t0, shaken = Gm.tick_n, false
    for f = 1, 200 do
      p.cur = 1 + (f // 40) % 3
      p.c.fire = true; e.c.fire = true
      pad.prev, pad.cur = pad.cur, (f % 4 < 2) and (1 << A) or 0
      Gm.update()
      if Gm.shake > 0 then shaken = true end
      if with_draw then Gm.draw() end
      yield()
    end
    local h = { Gm.tick_n - t0, ftoi(p.x), ftoi(p.y), p.hp, p.lives, ftoi(e.x), ftoi(e.y), e.hp, e.lives, #Gm.wo, #Gm.no, rndi(1000000) }
    return table.concat(h, ","), shaken
  end
  local plain, s1 = run(false)
  local drawn, s2 = run(true)
  expect(s1 and s2, "the run has explosions with screen shake")
  expect(plain == drawn, "drawing does not change the game: " .. plain .. " vs " .. drawn)
  ai_on()
end)

test(function()
  srand(8 / 4096); M.clear(); M.stone(LW // 2, LH // 2, 400)  -- A level of solid rock: after 50000 tries (40 per tick), the spawn search takes the last place that it tried.
  local w = Wm.new(1, true)
  Gm.worms[1], Gm.worms[2] = w, Wm.new(2, false)
  w.killed = 0
  local calls = 0
  while w.killed == 0 and calls < 2000 do Wm.begin_respawn(w); calls = calls + 1; if calls % 20 == 0 then yield() end end
  expect(w.killed == -1 and calls == 1250, "beginRespawn gives up after 50000 tries (1250 ticks of 40) and takes the last place, calls " .. calls)
  srand(8 / 4096); Gen.start(); repeat yield() until Gen.pump()
  local ax, ay = Gen.spawn(nil, nil, nil, nil)
  expect(M.count(ax - 3, ay - 4, ax + 3, ay + 4, M.rock) == 0, "Gen.spawn on a normal level returns a place without rock")
end)
