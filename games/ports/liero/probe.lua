-- Test probe for liero_test.c, which prepends PROBE_MODE: 1 random, 2 stress, 3 scripted, 4 AI vs AI, 5 lasers, 6 gen, 7 weapons, 8 bench.
local live_kb
local real_update = _update
local STALL = 1500
local dead, tracked, was_vis = { 0, 0 }, {}, {}
local deaths, respawns, dead_max, stalled, last_tick = 0, 0, 0, 0, 0
local function put(s) save_put(0, s .. string.rep(" ", 140 - #s) .. "|") end   -- The fixed width overwrites all text of a longer report.

local function track()
  local dt = Gm.tick_n - last_tick
  last_tick = Gm.tick_n
  for i = 1, 2 do
    local w = Gm.worms[i]
    if not w then tracked[i] = nil
    elseif tracked[i] ~= w then tracked[i], was_vis[i], dead[i] = w, w.vis, 0
    else
      if was_vis[i] and not w.vis then deaths = deaths + 1 elseif w.vis and not was_vis[i] then respawns = respawns + 1 end
      was_vis[i] = w.vis
      if not w.vis and w.lives > 0 then
        dead[i] = dead[i] + dt
        if dead[i] > dead_max then dead_max = dead[i] end
        if dead[i] > STALL then stalled = stalled + 1 end
      else dead[i] = 0 end
    end
  end
end

local function lives(i) local w = Gm.worms[i]; return w and w.lives or 0 end
local function kills(i) local w = Gm.worms[i]; return w and w.kills or 0 end
local function report(extra)
  put("ticks=" .. Gm.tick_n .. " state=" .. Gm.state .. " lives=" .. lives(1) .. ":" .. lives(2) .. " kills=" .. kills(1) .. ":" .. kills(2)
    .. " stalled=" .. stalled .. " dead_max=" .. dead_max .. " deaths=" .. deaths .. " respawns=" .. respawns .. extra
    .. "; kb=" .. math.floor(collectgarbage("count")))
end

local function hold5(p, e)
  for _, w in ipairs({ p, e }) do
    w.hp, w.lives = 100000, 99
    w.cur, w.vx, w.vy = 5, 0, 0
    w.wp[5].ammo, w.wp[5].loading, w.wp[5].delay = 99, 0, 0
  end
  p.x, p.y, p.dir, p.aim = itof(30), itof(150), 1, itof(96)
  e.x, e.y, e.dir, e.aim = itof(370), itof(128), 0, itof(32)
end

if PROBE_MODE == 7 then
  Ai.think = function() end
  Gm.input = function(w) w.c.fire = true end
end
if PROBE_MODE == 4 then
  K.HEALTH = 10
  Wm.begin_respawn = function(w)
    local o = Gm.worms[3 - w.id]
    local x, y = clamp(ftoi(o.x) + 70, 30, LW - 30), ftoi(o.y)
    M.air_rect(x - 10, y - 8, x + 10, y + 6)
    w.x, w.y, w.killed = itof(x), itof(y), -1
    w.lrx, w.lry = clamp(x - 80, 0, LW - 158), clamp(y - 80, 0, LH - 158)
  end
  Gm.input = function() end
elseif PROBE_MODE == 5 then
  Ai.think = function() end
  Gm.input = function(w) w.c.fire = true end
end


local BENCH, bench_i = {}, 0
if PROBE_MODE == 8 then
  local function bench(name, reps, setup, fn) BENCH[#BENCH + 1] = { name = name, reps = reps, setup = setup, fn = fn } end
  local function w1() return Gm.worms[1] end
  local function particles(n) Ob.clear(); for _ = 1, n do Ob.particle(NO_BLOOD, rndi(128), 0, 0, itof(250), itof(100), 1) end end
  local function open_air() M.air_rect(10, 10, LW - 11, LH - 11) end
  bench("empty frame", 1, nil, function() end)
  bench("td(a, b) call", 200, nil, function() for i = 1, 200 do local _ = td(-i * 7, 3) end end)
  bench("M.solid(x, y)", 200, nil, function() for i = 1, 200 do local _ = M.solid(i, 100) end end)
  bench("Ob.worm_hit (sprite mask)", 100, nil, function() local w = w1(); for i = 1, 100 do local _ = Ob.worm_hit(ftoi(w.x) + i % 5, ftoi(w.y), 1, w) end end)
  bench("M.any_rock 33x33", 20, nil, function() for i = 1, 20 do local _ = M.any_rock(100, 100 + i, 133, 133 + i) end end)
  bench("Wm.process (worm on the ground)", 20, function() local w = w1(); w.c = {}; end, function() local w = w1(); for _ = 1, 20 do Wm.process(w) end end)
  bench("Ai.think", 20, nil, function() local e = Gm.worms[2]; for _ = 1, 20 do Ai.think(e) end end)
  bench("Ob.step, 200 blood particles in flight", 5, function() open_air(); particles(200) end, function() for _ = 1, 5 do Ob.step(); Gm.tick_n = Gm.tick_n + 1 end end)
  bench("Ob.step, 50 shots in flight", 5, function() open_air(); Ob.clear(); for _ = 1, 50 do Ob.fire(WP[WI.MINIGUN], rndi(128), 0, 0, itof(250), itof(100), 1, 150) end end, function() for _ = 1, 5 do Ob.step() end end)
  bench("M.effect (a crater mask)", 20, nil, function() for i = 1, 20 do M.effect(2, 100 + i, 150) end end)
  bench("Ob.explode large_explosion in dirt", 5, function() Ob.clear(); M.clear() end, function() for i = 1, 5 do Ob.explode(SO.large_explosion, 100 + i * 40, 150, 1) end end)
  bench("Ob.explode large_explosion in air", 5, function() Ob.clear(); open_air() end, function() for i = 1, 5 do Ob.explode(SO.large_explosion, 100 + i * 40, 150, 1) end end)
  if M.strip then
    bench("M.strip, all visible rows rebuilt", 1, function() for y = 0, LH - 1 do DIRTY[y] = true end end, function() M.strip(0, VH - 1) end)
    bench("M.strip, nothing changed", 5, nil, function() for _ = 1, 5 do M.strip(0, VH - 1) end end)
  else
    bench("M.draw (the view), nothing changed", 5, nil, function() for _ = 1, 5 do M.draw(50, 50) end end)
    bench("M.air_rect over the level + M.draw", 1, nil, function() M.air_rect(0, 0, LW - 1, LH - 1); M.draw(50, 50) end)
  end
  bench("Bn.create, 100 tries in solid dirt", 1, function() M.clear(); Bn.tries = 0 end, function() Bn.create() end)
  bench("Wm.begin_respawn, 40 tries", 1, function() M.clear(); local w = w1(); w.tries = nil; w.killed = 0 end, function() Wm.begin_respawn(w1()) end)
  bench("Gen.pump, first slice of a level", 1, function() Gen.start() end, function() Gen.pump() end)
  bench("zone search, one slice (10 rows)", 1, function() Gm.zone_start() end, function() coroutine.resume(Gm.zone_co) end)
  bench("Rn.world (draw)", 1, nil, function() Rn.world() end)
  bench("Hud.strip (draw)", 1, nil, function() Hud.strip(); Hud.banners() end)
end

local function bench_update()
  local f = Gm.frame
  if f < 70 then
    Gm.frame = f + 1
    if f == 0 then Gen.start() end
    Gen.pump(); put("bi=0 gen"); return
  end
  if f == 70 then Gm.frame = f + 1; while not Gen.pump() do end; Gm.populate_now(); put("bi=0 populate"); return end
  local k, phase = (f - 71) // 2 + 1, (f - 71) % 2
  Gm.frame = f + 1
  local b = BENCH[k]
  if not b then put("bi=0 done"); return end
  if phase == 0 then
    if b.setup then b.setup() end
    put("bi=0 setup " .. k)
  else
    b.fn()
    put("bi=" .. k .. " reps=" .. b.reps .. " " .. b.name)
  end
end

function _update()
  if PROBE_MODE == 8 then return bench_update() end
  if PROBE_MODE == 6 then
    if Gen.pump() then Gm.to_title() end
    report(" gen"); return
  end
  if Gm.state == "title" or Gm.state == "over" then
    if Gm.state == "over" then Gm.to_title(); return end
    if not Gen.pump() then return end
    Gm.populate_now()
    local p, e = Gm.worms[1], Gm.worms[2]
    if PROBE_MODE == 3 then
      for _, sl in ipairs(p.wp) do sl.ammo = WP[sl.id].ammo end
      M.clear(); M.air_rect(30, 100, 370, 140)
      p.x, p.y, e.x, e.y = itof(100), itof(130), itof(350), itof(130)
      p.dir, p.aim = 1, itof(96)
      Ai.think = function() end
    elseif PROBE_MODE == 4 then
      local x, y = ftoi(e.x), ftoi(e.y)
      M.air_rect(x - 80, y - 30, x + 80, y + 10)
      p.x, p.y, p.vx, p.vy = e.x + itof(60), e.y, 0, 0
      p.human = false
    elseif PROBE_MODE == 5 then
      M.clear(); M.air_rect(10, 100, 389, 200)
    elseif PROBE_MODE == 7 then
      M.clear(); M.air_rect(10, 10, LW - 11, LH - 11)
    end
  end
  local p, e = Gm.worms[1], Gm.worms[2]
  if PROBE_MODE == 2 then
    for _, w in ipairs(Gm.worms) do w.hp, w.lives = 100000, 99 end
    for i, w in ipairs(Gm.worms) do
      local s = w.wp[1]
      local id = (Gm.frame // 30 + (i - 1) * 9) % #WP + 1
      if s.id ~= id then s.id, s.ammo, s.loading, s.delay = id, 99, 0, 0 end
      s.ammo, w.cur = math.max(s.ammo, 2), 1
    end
    real_update()
    p.c.fire = true; e.c.fire = true
    if Gm.frame % 100 == 0 then collectgarbage("collect"); live_kb = math.floor(collectgarbage("count")) end
    track(); report(" wo=" .. #Gm.wo .. " no=" .. #Gm.no .. " so=" .. #Gm.so .. " live=" .. (live_kb or 0))
    return
  end
  if PROBE_MODE == 7 then
    local id = Gm.frame // 90 % #WP + 1
    for i, w in ipairs(Gm.worms) do
      local s = w.wp[1]
      if s.id ~= id then s.id, s.ammo, s.loading, s.delay = id, WP[id].ammo, 0, 0 end
      w.hp, w.lives, w.cur, w.vx, w.vy = 100000, 99, 1, 0, 0
      w.x, w.y, w.dir, w.aim = itof(i == 1 and 120 or 380), itof(300), i == 1 and 1 or 0, itof(i == 1 and 88 or 40)
      if s.ammo < 2 then s.ammo = 2 end
    end
    real_update()
    track(); report(" wi=" .. id .. " wo=" .. #Gm.wo .. " no=" .. #Gm.no .. " so=" .. #Gm.so)
    return
  end
  if PROBE_MODE == 5 then
    hold5(p, e)
    real_update()
    track(); report(" wo=" .. #Gm.wo)
    return
  end
  real_update()
  if PROBE_MODE == 3 then put("x=" .. ftoi(p.x) .. " y=" .. ftoi(p.y) .. " ammo=" .. p.wp[p.cur].ammo .. " hp=" .. p.hp .. " st=" .. Gm.state .. " vy=" .. p.vy .. " wo=" .. #Gm.wo); return end
  track()
  report("")
end
