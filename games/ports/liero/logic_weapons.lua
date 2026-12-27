-- test.sh appends these tests to logic_test.lua as one chunk. The tests use the helpers of logic_test.lua and the locals of main.lua. Weapon tests use the raw OpenLiero TC config (TCFGW, parsed from data/tc by gen_data.py).
local abs = math.abs
local real_particle, real_explode = Ob.particle, Ob.explode
local log
local function capture()
  log = { part = {}, expl = {}, scatter = {} }
  Ob.particle = function(t, a, vx, vy, x, y, owner, scatter)
    log.part[t] = (log.part[t] or 0) + 1
    if scatter then log.scatter[t] = true end
    return real_particle(t, a, vx, vy, x, y, owner, scatter)
  end
  Ob.explode = function(s, x, y, owner) log.expl[s] = (log.expl[s] or 0) + 1; return real_explode(s, x, y, owner) end
end
local function uncapture() Ob.particle, Ob.explode = real_particle, real_explode end

local function setup(i, x)
  local a, b = arena(20, 20, 480, 330)
  put(a, x or 60, 300); put(b, 460, 40)
  hold(a); hold(b)
  equip(a, i)
  a.aim = itof(96)
  return a, b
end
local function keep(a, x) a.x, a.y, a.vx, a.vy = itof(x or 60), itof(300), 0, 0 end
local function run(a, n, x, f) ticks(n, function(i) keep(a, x); if f then f(i) end end) end
local function shot_speed(c) return (c.affectByWorm and c.speed < 100) and 100 or c.speed end

test(function()
  expect(#WP == 40 and TCFGW.bazooka and TCFGW.zimm, "the 40 weapons of the TC are loaded")
  local names = {}
  for i, d in ipairs(WP) do
    expect(d.name == TCFGW[d.file].name, "weapon " .. i .. " is " .. TCFGW[d.file].name)
    if i > 1 then expect(names[i - 1] < d.name, "the weapon menu is sorted by name: " .. d.name) end
    names[i] = d.name
  end
  for i, d in ipairs(WP) do
    local c = TCFGW[d.file]
    local a = setup(i)
    Wm.fire(a)
    local s = a.wp[1]
    expect(s.ammo == c.ammo - 1 and s.delay == c.delay, d.name .. ": ammo " .. c.ammo .. " -> " .. s.ammo .. ", delay " .. s.delay .. " (" .. c.delay .. ")")
    expect(#Gm.wo == math.min(c.parts, Ob.MAX.wo), d.name .. ": one shot is " .. c.parts .. " part(s), got " .. #Gm.wo)
    local ex = td(DX[96] * shot_speed(c), 100)
    for _, o in ipairs(Gm.wo) do
      expect(abs(o.vx - ex) <= c.distribution + 1 and abs(o.vy) <= c.distribution + 2, d.name .. ": start velocity " .. ex .. " +- " .. c.distribution .. ", got " .. o.vx .. "," .. o.vy)
      if c.timeToExplo > 0 then expect(o.left <= c.timeToExplo and o.left >= c.timeToExplo - c.timeToExploV, d.name .. ": timer " .. c.timeToExplo .. " - rnd(" .. c.timeToExploV .. "), got " .. o.left) end
    end
    expect(a.vx == -td(DX[96] * c.recoil, 100) and a.vy == -td(DY[96] * c.recoil, 100), d.name .. ": recoil " .. c.recoil)
    expect(a.cone == c.fireCone, d.name .. ": muzzle flash " .. c.fireCone)
    local o = Gm.wo[1]
    expect(abs(ftoi(o.x) - (60 + 5 + c.detectDistance)) <= 1, d.name .. ": the shot starts " .. (5 + c.detectDistance) .. " px ahead of the worm, x " .. ftoi(o.x))
    for _, pct in ipairs({ 50, 100, 200 }) do
      Opt.reload = pct
      s.ammo = 0
      Wm.weapons(a)
      local want = math.max(1, pct * c.loadingTime // 100)
      expect(s.loading == want - 1 and s.ammo == c.ammo, d.name .. ": reload " .. pct .. "% = " .. want .. " ticks, loading " .. s.loading)
    end
    Opt.reload = 100
    yield()
  end
end)

test(function()
  for i, d in ipairs(WP) do
    local c = TCFGW[d.file]
    if c.shotType ~= 4 and c.multSpeed == 100 and shot_speed(c) >= 100 then
      local a = setup(i)
      Wm.fire(a)
      local o = Gm.wo[1]
      capture()
      run(a, 1); local vx1, vy1 = o.vx, o.vy
      run(a, 4)
      uncapture()
      if not o.dead then
        if c.gravity > 0 and c.bounce == 0 and c.shotType ~= 3 then
          expect(abs((o.vy - vy1) - 4 * c.gravity) <= 12, d.name .. ": gravity " .. c.gravity .. " per tick, got " .. (o.vy - vy1) .. " in 4 ticks")
        end
        if c.shotType == 3 and c.distribution == 0 then
          expect(abs((o.vx - vx1) - 4 * td(DX[96] * c.addSpeed, 100)) <= 8, d.name .. ": the rocket gains " .. c.addSpeed .. "/100 px per tick, got " .. (o.vx - vx1))
        end
        if c.shotType == 0 and c.gravity == 0 and c.distribution == 0 and c.addSpeed == 0 then
          expect(o.vx == vx1, d.name .. ": a shot without gravity keeps its speed")
        end
      end
      if c.objTrailType and not o.dead then
        capture(); run(a, 24); local n0 = log.expl[SO[c.objTrailType]] or 0; uncapture()
        expect(n0 >= 24 // c.objTrailDelay - 1, d.name .. ": trail " .. c.objTrailType .. " every " .. c.objTrailDelay .. " ticks: " .. n0 .. " in 24 ticks")
      end
      if c.partTrailObj and not o.dead then
        capture(); run(a, 24); local n1 = log.part[NO[c.partTrailObj]] or 0; uncapture()
        expect(n1 >= 24 // c.partTrailDelay - 1, d.name .. ": particle trail " .. c.partTrailObj .. " every " .. c.partTrailDelay .. " ticks: " .. n1 .. " in 24 ticks")
      end
    end
    yield()
  end
  local a = setup(WI.MISSILE)
  Wm.fire(a)
  local o = Gm.wo[1]
  local fr0 = o.fr
  hold(a, "l"); run(a, 10); hold(a)
  expect((fr0 - o.fr) % 128 >= 10 and (fr0 - o.fr) % 128 <= 30 and not a.movable, "missile: LEFT for 10 ticks turns it 10..30 steps, turned " .. (fr0 - o.fr) % 128)
  hold(a, "r"); run(a, 30); hold(a); run(a, 1)
  expect(a.movable, "the worm can move again when it stops steering")
  a = setup(WI.MISSILE); Wm.fire(a); o = Gm.wo[1]
  run(a, 20)
  local v1 = abs(o.vx) + abs(o.vy)
  hold(a, "u"); run(a, 20); hold(a)
  expect(abs(o.vx) + abs(o.vy) > v1 + 3000, "missile: UP speeds it up (" .. v1 .. " -> " .. abs(o.vx) + abs(o.vy) .. ")")
  a = setup(WI.FAN); Wm.fire(a); o = Gm.wo[1]
  real_particle(NO.shells, 0, 0, 0, o.x + o.vx + itof(1), o.y, 1, true)
  local q = Gm.no[1]
  q.vx, q.vy = 0, 0
  run(a, 1)
  expect(q.vx ~= 0 or o.dead, "fan: a particle next to the shot is blown away")
end)

test(function()
  for i, d in ipairs(WP) do
    local c = TCFGW[d.file]
    if c.timeToExplo > 0 and c.shotType ~= 4 then
      local a = setup(i)
      Wm.fire(a)
      for _, o in ipairs(Gm.wo) do o.left = 1 end
      capture(); run(a, 6)
      local e, sp = log.expl[SO[c.createOnExp] or 0] or 0, log.part[NO[c.splinterType] or 0] or 0
      local scatter = log.scatter[NO[c.splinterType] or 0] or false
      uncapture()
      expect(#Gm.wo == 0 or c.parts > 20, d.name .. ": a shot is gone when its timer ends, " .. #Gm.wo .. " left")
      if c.createOnExp then expect(e >= math.min(c.parts, 5), d.name .. ": explosion " .. c.createOnExp .. " when the timer ends, " .. e) end
      if c.splinterType and c.splinterAmount > 0 then
        expect(sp >= math.min(c.splinterAmount * math.min(c.parts, 5), Ob.MAX.no) * 0.9, d.name .. ": " .. c.splinterAmount .. " splinters " .. c.splinterType .. ", made " .. sp)
        expect(c.partTrailObj == c.splinterType or scatter == (c.splinterScatter ~= 0), d.name .. ": splinters " .. (c.splinterScatter ~= 0 and "scatter around the shot's velocity" or "fly in random directions"))
      end
    end
    if shot_speed(c) >= 150 and c.shotType ~= 4 and c.parts <= 5 then
      local a = setup(i, 435)
      Wm.fire(a)
      for _, o in ipairs(Gm.wo) do o.left = 5000 end
      local o = Gm.wo[1]
      local vx0 = o.vx
      capture()
      local flipped, n = false, 0
      while not o.dead and n < 90 and not flipped do
        run(a, 1, 435); n = n + 1
        if c.bounce > 0 and (o.vx < 0) ~= (vx0 < 0) then flipped = true end
      end
      local made = c.createOnExp and (log.expl[SO[c.createOnExp]] or 0) or 0
      uncapture()
      if c.bounce > 0 then
        expect(flipped or o.dead, d.name .. ": bounce " .. c.bounce .. ": the shot turns round at the wall")
        if flipped and c.bounce == 100 and o.vx ~= 0 then expect(abs(abs(o.vx) - abs(vx0)) <= abs(vx0) // 10 + 2, d.name .. ": bounce 100 keeps the speed (" .. vx0 .. " -> " .. o.vx .. ")") end
      elseif c.explGround then
        expect(o.dead, d.name .. ": explodes at the wall (explGround)")
        if c.createOnExp then expect(made >= 1, d.name .. ": explosion " .. c.createOnExp .. " at the wall") end
      else
        expect(o.dead or (o.vx == 0 and o.vy == 0), d.name .. ": a shot without explGround stops at the wall")
      end
      for k = #Gm.wo, 1, -1 do Gm.wo[k].dead = true end
    end
    if c.hitDamage > 0 and shot_speed(c) >= 150 and c.shotType ~= 4 and c.timeToExplo == 0 then
      local a, b = setup(i)
      put(b, 100, 300)
      Wm.fire(a)
      capture()
      local n = 0
      while b.hp == 100 and n < 80 do run(a, 1, 60, function() b.x, b.y, b.vx, b.vy = itof(100), itof(300), 0, 0 end); n = n + 1 end
      local blood = log.part[NO_BLOOD] or 0
      uncapture()
      expect(100 - b.hp >= c.hitDamage, d.name .. ": a hit costs at least " .. c.hitDamage .. ", got " .. (100 - b.hp))
      if c.bloodOnHit > 0 then expect(blood >= math.min(c.bloodOnHit, 14), d.name .. ": a hit makes blood (" .. c.bloodOnHit .. "), got " .. blood) end
    end
    yield()
  end
end)

test(function()
  for i, d in ipairs(WP) do
    local c = TCFGW[d.file]
    if c.affectByExplosions then
      local a = setup(i)
      Wm.fire(a)
      local o = Gm.wo[1]
      for _, q in ipairs(Gm.wo) do q.vx, q.vy, q.x, q.y, q.left = 0, 0, itof(200), itof(100), 5000 end
      Ob.rwl = { o }
      capture()
      real_explode(SO.large_explosion, 195, 100, 1)
      local chained = log.expl[SO[c.createOnExp] or 0] or 0
      uncapture()
      Gm.so = {}
      expect(o.vx > 0 or o.dead, d.name .. ": a blast pushes it away" .. (c.chainExplosion and " or blows it up" or ""))
      if c.chainExplosion then expect(o.dead and chained >= 1, d.name .. ": chainExplosion: another blast sets it off")
      else expect(not o.dead, d.name .. ": no chain explosion, it survives the blast") end
    end
    if c.dirtEffect >= 0 and c.shotType ~= 4 and shot_speed(c) >= 150 then
      local a = setup(i, 435)
      local before = M.row(300) .. M.row(310) .. M.row(320)
      for _ = 1, 3 do Wm.fire(a); a.wp[1].delay = 0 end
      run(a, 80, 435)
      expect(before ~= M.row(300) .. M.row(310) .. M.row(320), d.name .. ": dirt effect " .. c.dirtEffect .. " changes the level where the shots land")
    end
    yield()
  end
end)

test(function()
  arena(10, 10, 20, 20)
  local n0 = M.count(100, 100, 130, 130, M.dirt)
  M.effect(0, 115, 115)
  local n1 = M.count(100, 100, 130, 130, M.dirt)
  expect(n0 - n1 > 130 and n0 - n1 < 200, "effect 0 (large crater) removes about 170 px of dirt, " .. (n0 - n1))
  local m0 = M.count(145, 100, 175, 130, M.dirt)
  M.effect(2, 160, 115)
  expect(m0 - M.count(145, 100, 175, 130, M.dirt) > 25 and m0 - M.count(145, 100, 175, 130, M.dirt) < 60, "effect 2 (small crater) removes about 40 px, " .. (m0 - M.count(145, 100, 175, 130, M.dirt)))
  M.to_rock(200, 115, 6)
  local r0 = M.count(190, 105, 210, 125, M.rock)
  M.effect(0, 200, 115)
  expect(M.count(190, 105, 210, 125, M.rock) == r0, "a crater leaves rock alone")
  M.air_rect(300, 100, 330, 130)
  M.effect(4, 315, 115)
  expect(M.count(300, 100, 330, 130, M.dirt) > 100, "effect 4 (dirtball) puts dirt on air, " .. M.count(300, 100, 330, 130, M.dirt))
end)

test(function()
  local a, b = arena(20, 20, 480, 330)
  put(a, 60, 300); put(b, 440, 300); hold(a); hold(b)
  Opt.bonuses = 4
  local real = rndi
  local k = 0
  rndi = function(n) k = k + 1; if n == TCK.BonusDropChance then return 0 end; return (k * 37) % n end
  ticks(6, function() keep(a); keep(b, 440) end)
  rndi = real
  expect(#Bn.list == 4, "crates drop (BonusDropChance) up to the option's maximum of 4, got " .. #Bn.list)
  for _, k in ipairs(Bn.list) do
    expect(M.count(ftoi(k.x) - 2, ftoi(k.y) - 2, ftoi(k.x) + 2, ftoi(k.y) + 2, M.solid) == 0, "a crate appears in free air")
    expect(k.frame == 0 or k.frame == 1, "crate type 0 (weapon) or 1 (health)")
    expect(k.timer >= TCD.BONUS[k.frame + 1].timer - 10 and k.timer <= TCD.BONUS[k.frame + 1].timer + TCD.BONUS[k.frame + 1].timerV, "crate timer " .. k.timer)
  end
  Opt.bonuses = 0
  ticks(1)
  Bn.clear()
  Bn.list[1] = { x = itof(200), y = itof(60), vy = 0, frame = 1, timer = 3000 }
  ticks(300, function() keep(a); keep(b, 440) end)
  local k = Bn.list[1]
  expect(k and ftoi(k.y) >= 320 and ftoi(k.y) <= 331, "a crate falls (BonusGravity) and comes to rest on the floor, y " .. (k and ftoi(k.y) or -1))
  Bn.clear()
  Bn.list[1] = { x = itof(60), y = itof(300), vy = 0, frame = 1, timer = 3000 }
  a.hp = 100
  ticks(1, function() keep(a); a.hp = 100 end)
  expect(#Bn.list == 1, "a health crate stays when the worm is unhurt")
  a.hp = 30
  ticks(1, function() keep(a) end)
  expect(#Bn.list == 0 and a.hp >= 40 and a.hp <= 90, "a health crate heals 10..60, hp 30 -> " .. a.hp)
  Bn.list[1] = { x = itof(60), y = itof(300), vy = 0, frame = 0, timer = 3000, weapon = WI.ZIMM }
  a.cur = 3; a.wp[3].loading = 50
  local real2 = rndi; rndi = function(n) return n - 1 end
  ticks(1, function() keep(a) end)
  rndi = real2
  expect(#Bn.list == 0 and a.wp[3].id == WI.ZIMM and a.wp[3].ammo == WP[WI.ZIMM].ammo and a.wp[3].loading == 0, "a weapon crate puts its weapon in the current slot, reloaded")
  expect(a.wp[1].id == WI.BAZOOKA and a.wp[2].id == WI.SHOTGUN, "the other slots are not touched")
  Bn.list[1] = { x = itof(60), y = itof(300), vy = 0, frame = 0, timer = 3000, weapon = WI.ZIMM }
  a.hp = 100
  local real3 = rndi; rndi = function(n) return 0 end
  capture(); ticks(1, function() keep(a) end)
  rndi = real3
  expect(#Bn.list == 0 and (log.expl[SO.large_explosion] or 0) >= 1 and a.hp < 100, "a booby-trapped crate explodes on pickup and hurts")
  uncapture()
  Bn.clear()
  Bn.list[1] = { x = itof(300), y = itof(300), vy = 0, frame = 0, timer = 2, weapon = 1 }
  Bn.list[2] = { x = itof(400), y = itof(300), vy = 0, frame = 1, timer = 2 }
  capture(); ticks(3, function() keep(a); keep(b, 460) end)
  expect(#Bn.list == 0 and (log.expl[SO.large_explosion] or 0) >= 1 and (log.expl[SO.zimm_flash] or 0) >= 1, "expired crates: the weapon crate blows up, the health crate flashes")
  uncapture()
  Bn.list[1] = { x = itof(250), y = itof(300), vy = 0, frame = 1, timer = 3000 }
  Ob.explode(SO.large_explosion, 255, 300, 1)
  expect(#Bn.list == 0, "a blast destroys a crate in range")
  Gm.so = {}
end)

test(function()
  srand(5 / 4096); Opt.bonuses = 0
  Wm.slot = real_slot
  Gm.to_title()
  pad.prev, pad.cur = 0, 0
  local n = 0
  while Gen.co and n < 600 do frames(0, 1); n = n + 1 end
  expect(Gen.co == nil, "the level is cut while the title shows (" .. n .. " frames)")
  expect(Gm.state == "title", "the title is up")
  frames((1 << DOWN), 1); frames(0, 1)
  expect(Mn.opt == 2, "DOWN moves the options cursor")
  frames((1 << RIGHT), 1); frames(0, 1)
  expect(Opt.mode == 2, "RIGHT on MODE switches to Game of Tag")
  frames((1 << LEFT), 1); frames(0, 1)
  expect(Opt.mode == 1, "LEFT switches back")
  frames((1 << DOWN), 1); frames(0, 1); frames((1 << LEFT), 1); frames(0, 1)
  expect(K.LIVES == 10, "LEFT on LIVES: 15 -> 10, got " .. K.LIVES)
  frames((1 << RIGHT), 1); frames(0, 1)
  expect(K.LIVES == 15, "RIGHT: back to 15, got " .. K.LIVES)
  frames((1 << START), 1); frames(0, 1)
  expect(Gm.state == "select", "START on the title opens the weapon selection")
  expect(Mn.sel == 1, "the cursor starts on Randomize")
  local before = Mn.picks[1]
  frames((1 << DOWN), 1); frames(0, 1)
  expect(Mn.sel == 2, "DOWN: first weapon slot")
  frames((1 << RIGHT), 1); frames(0, 1)
  expect(Mn.picks[1] == before % #WP + 1, "RIGHT: the next weapon in the list, " .. WP[Mn.picks[1]].name)
  frames((1 << LEFT), 1); frames(0, 1); frames((1 << LEFT), 1); frames(0, 1)
  expect(Mn.picks[1] == (before - 2) % #WP + 1, "LEFT twice: two weapons back, " .. WP[Mn.picks[1]].name)
  frames((1 << UP), 1); frames(0, 1)
  local old = { table.unpack(Mn.picks) }
  frames((1 << A), 1); frames(0, 1)
  local seen, same = {}, 0
  for i = 1, 5 do expect(not seen[Mn.picks[i]], "Randomize: five different weapons"); seen[Mn.picks[i]] = true; if Mn.picks[i] == old[i] then same = same + 1 end end
  expect(same < 5, "Randomize changes the weapons")
  for _ = 1, 6 do frames((1 << DOWN), 1); frames(0, 1) end
  expect(Mn.sel == 7, "six more DOWN: Done")
  local picks = { table.unpack(Mn.picks) }
  frames((1 << A), 1)
  expect(Gm.state == "play", "A on Done starts the game")
  local p, e = Gm.worms[1], Gm.worms[2]
  for i = 1, 5 do expect(p.wp[i].id == picks[i], "the human worm has the chosen weapon in slot " .. i) end
  local es = {}
  for i = 1, 5 do expect(not es[e.wp[i].id], "the computer worm has five different weapons"); es[e.wp[i].id] = true end
  expect(p.lives == 15 and e.lives == 15, "lives from the options")
  expect(p.wp[1].ammo == 0 and not p.vis and p.killed == K.DEAD_TICKS, "weapons start empty (they reload on first use) and the worms start dead for 150 ticks")
  Gm.picks, Gm.picks_human = nil, nil
  Mn.picks = { WI.BAZOOKA, WI.SHOTGUN, WI.GRENADE, WI.MINIGUN, WI.LASER }
  Wm.slot = full_slot
  ai_on()
end)

test(function()
  srand(9 / 4096); newgame(); ai_off(); Gm.pad_reset()
  local p = Gm.worms[1]
  local off = 0
  for _, pos in ipairs({ { 20, 30 }, { 480, 30 }, { 20, 320 }, { 480, 320 }, { 250, 175 }, { 5, 5 }, { 500, 345 } }) do
    p.x, p.y, p.vx, p.vy = itof(pos[1]), itof(pos[2]), 0, 0
    M.air_rect(pos[1] - 6, pos[2] - 6, pos[1] + 6, pos[2] + 6)
    ticks(2)
    local sx, sy = ftoi(p.x) - Cam.x, ftoi(p.y) - Cam.y
    if not (sx >= 0 and sx < VW and sy >= 0 and sy < VH) then off = off + 1 end
    expect(Cam.x >= 0 and Cam.x <= LW - VW and Cam.y >= 0 and Cam.y <= LH - VH, "the view stays inside the level")
    Gm.draw()
  end
  expect(off == 0, "the human worm is inside the view at all 7 places, off screen " .. off)
  M.air_rect(30, 295, 470, 331)
  put(p, 40, 328)
  ticks(2)
  local lost = 0
  for k = 1, 4 do
    hold(p, k % 2 == 1 and "r" or "l")
    ticks(110, function() local sx = ftoi(p.x) - Cam.x; if sx < 0 or sx >= VW then lost = lost + 1 end end)
  end
  hold(p)
  expect(lost == 0, "walking along the level: the view follows, off-screen ticks " .. lost)
  Wm.damage(p, 100, 2)
  ticks(1)
  until_(function() return p.killed < 0 end, nil, 300)
  local maxstep, px0, py0 = 0, Cam.x, Cam.y
  ticks(20, function() local dx, dy = abs(Cam.x - px0), abs(Cam.y - py0); maxstep = math.max(maxstep, dx, dy); px0, py0 = Cam.x, Cam.y end)
  expect(maxstep <= 4, "the view scrolls up to 4 px per tick while the worm is dead, " .. maxstep)
  ai_on()
end)

test(function()
  local fired = {}
  local real_wfire = Wm.fire
  for _, seed in ipairs({ 31, 32, 33 }) do
    srand(seed / 4096)
    Gen.start(); repeat yield() until Gen.pump()
    Gm.picks, Gm.picks_human = Mn.random_picks(), nil
    Gm.populate_now()
    Opt.bonuses = 0
    local e, p = Gm.worms[2], Gm.worms[1]
    local own = {}
    for i = 1, 5 do own[e.wp[i].id] = true end
    p.hp, p.lives = 100000, 99
    Wm.fire = function(w) if w == e then fired[WP[e.wp[e.cur].id].name] = true; expect(own[e.wp[e.cur].id], "the computer fires a weapon it picked") end return real_wfire(w) end
    hold(p)
    local f = 0
    while f < 1500 do
      Gm.update(); f = f + 1
      if f % 5 == 0 then yield() end
    end
    Wm.fire = real_wfire
  end
  local nfired = 0
  for _ in pairs(fired) do nfired = nfired + 1 end
  expect(nfired >= 2, "over three duels the computer fires at least 2 different weapons, " .. nfired)
  Gm.picks, Gm.picks_human = nil, nil
end)

test(function()
  Opt.mode = 2; Opt.tag = 15
  local a, b = play_arena(30, 100, 370, 200)
  put(a, 100, 197); put(b, 300, 197)
  a.timer, b.timer, Gm.it = 0, 0, nil
  ticks(70 * 3)
  expect(a.timer == 0 and b.timer == 0, "nobody is 'it' at the start: no clock runs")
  Wm.damage(b, 100, 1); ticks(1)
  expect(Gm.it == 2, "the worm that dies becomes 'it' (nobody was)")
  b.ready = true
  until_(function() return b.vis end, nil, 600)
  ticks(70 * 3)
  expect(b.timer >= 2 and b.timer <= 3 and a.timer == 0, "the worm that is 'it' collects a second per 70 ticks, got " .. b.timer)
  Wm.damage(a, 100, 2); ticks(1)
  expect(Gm.it == 1, "'it' passes to a worm that 'it' kills")
  a.once.fire = true
  until_(function() return a.vis end, nil, 600)
  a.timer = 14
  ticks(70 * 3)
  expect(Gm.finished() and Gm.winner == 2, "the worm whose clock reaches the limit loses, winner " .. tostring(Gm.winner))
  a.lives = 0
  expect(Gm.alive(a), "Game of Tag has no lives: a worm with 0 lives still plays")
  Opt.mode = 1
  expect(not Gm.alive(a), "in Kill'em all a worm needs a life")
  Opt.tag = 60
end)

test(function()
  local a, b = arena(20, 20, 480, 330)
  put(a, 200, 300); put(b, 440, 300); hold(a); hold(b)
  capture()
  Wm.damage(a, 100, 2)
  ticks(1)
  local blood, gibs = log.part[NO_BLOOD] or 0, log.part[NO_GIB[1]] or 0
  uncapture()
  expect(gibs == 8, "a dying worm throws 8 gibs, " .. gibs)
  expect(blood == 120, "and 120 blood drops (120 * blood setting 100 %), " .. blood)
  for _, name in ipairs(TCD.SNDNAMES) do expect(Snd.map[name] ~= nil, "original sound " .. name .. " is mapped to an engine tone") end
  for _, d in ipairs(WP) do if d.lsnd then expect(Snd.map[d.lsnd], d.name .. ": launch sound " .. d.lsnd .. " is mapped") end end
  for _, s in pairs(SO) do if s.startSound >= 0 then for k = 0, s.numSounds - 1 do expect(Snd.map[TCD.SNDNAMES[s.startSound + 1 + k]], s.name .. ": start sound is mapped") end end end
end)
