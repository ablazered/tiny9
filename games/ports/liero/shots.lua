-- Screenshot scenes. A scene runs at frame S, and liero_test.c takes its screenshot at frame S + 2.
local scene_at, update_game = {}, _update
local real_think = Ai.think
local function off_ai() Ai.think = function(w) for _, k in ipairs({ "l", "r", "u", "d", "fire", "change", "jump", "dig" }) do w.c[k] = false; w.once[k] = false end end end
local function angle_idx(dx, dy) return math.floor(math.atan(-dx, dy) * 128 / 6.2831853 + 0.5) % 128 end
local function slot(id) local s = Wm.slot(id); s.ammo = WP[id].ammo; return s end
local function stage(seed)
  srand(seed / 4096)
  M.clear(); Ob.clear(); Bn.clear()
  Gm.shake, Gm.it, Gm.state = 0, nil, "play"
  Opt.bonuses = 0
  for _ = 1, 70 do M.effect(1, rndi(LW), rndi(LH)) end
  for _ = 1, 10 do M.stone(rndi(LW), rndi(LH), 4 + rndi(8)) end
  off_ai()
  local p, e = Wm.new(1, true), Wm.new(2, false)
  Gm.worms[1], Gm.worms[2] = p, e
  p.vis, e.vis, p.killed, e.killed = true, true, -1, -1
  Gm.pad_reset()
  return p, e
end
local function aim_at(w, t)
  local dx, dy = ftoi(t.x) - ftoi(w.x), ftoi(t.y) - ftoi(w.y)
  w.dir = dx < 0 and 0 or 1
  local idx = angle_idx(dx, dy)
  if w.dir == 1 then idx = clamp(idx, K.AimMinRight, K.AimMaxRight) else idx = clamp(idx, K.AimMaxLeft, K.AimMinLeft) end
  w.aim, w.aimv = itof(idx), 0
end
local function ticks(n) for _ = 1, n do Gm.tick() end end
local function duel(seed, name, gap)
  local p, e = stage(seed)
  M.air_rect(30, 250, 480, 320)
  p.x, p.y, e.x, e.y = itof(150), itof(317), itof(150 + gap), itof(317)
  p.vx, p.vy, e.vx, e.vy = 0, 0, 0, 0
  if name then p.wp[1] = slot(WI[name]); p.cur = 1 end
  aim_at(p, e); aim_at(e, p)
  Cam.center(ftoi(p.x) + 60, ftoi(p.y))
  return p, e
end
local function follow(p, n) for _ = 1, n do Gm.tick(); Cam.center(ftoi(p.x) + 60, ftoi(p.y)) end end
local function until_boom(max) local n = 0; while n < max do Gm.tick(); n = n + 1; for _, s in ipairs(Gm.so) do if s.s.damage > 0 then return end end end end

scene_at[90] = function() Gm.state = "select"; Mn.sel = 3; Mn.picks = { WI.BAZOOKA, WI.CHIQUITA_BOMB or WI["CHIQUITA BOMB"], WI.LARPA, WI.NAPALM, WI["BIG NUKE"] } end
scene_at[120] = function() local p, e = duel(21, "BAZOOKA", 150); e.x = itof(300); Cam.center(220, 300) end
scene_at[150] = function() local p, e = duel(22, "BAZOOKA", 250); Wm.fire(p); follow(p, 40) end
scene_at[180] = function() local p, e = duel(23, "BAZOOKA", 110); Wm.fire(p); until_boom(200); follow(p, 6); Cam.center(ftoi(e.x) - 30, 300) end
scene_at[210] = function() local p, e = duel(24, "GRENADE", 200); p.aim = itof(80); Wm.fire(p); until_boom(300); follow(p, 8); Cam.center(ftoi(p.x) + 90, 290) end
scene_at[240] = function() local p, e = duel(25, "MINIGUN", 190); for _ = 1, 40 do p.c.fire = true; Gm.tick(); p.vx = 0 end; p.c.fire = false; Cam.center(ftoi(p.x) + 70, 300) end
scene_at[270] = function() local p, e = duel(26, "LASER", 200); p.c.fire = true; Gm.tick(); e.hurt = 5 end
scene_at[300] = function()
  local p, e = duel(27, "BAZOOKA", 200)
  M.air_rect(60, 220, 340, 320)
  p.x, p.y = itof(150), itof(260); p.vy = 0; p.aim, p.dir = itof(72), 1
  Rp.throw(p); follow(p, 60); p.vx = itof(1) // 2; follow(p, 25)
end
scene_at[330] = function()
  local p, e = stage(28)
  M.clear(); M.air_rect(30, 230, 90, 270)
  M.add_dirt(220, 250, 12); M.to_rock(220, 250, 9)
  p.x, p.y, e.x, e.y = itof(60), itof(266), itof(430), itof(60)
  p.vx, p.vy, p.dir, p.aim = 0, 0, 1, itof(96)
  for i = 1, 330 do p.c.l, p.c.r = i % 2 == 0, true; Gm.tick(); Cam.center(ftoi(p.x) + 40, ftoi(p.y)) end   -- Pressing LEFT + RIGHT digs once per press. Holding RIGHT alone walks.
  p.c.l, p.c.r = false, false
end
scene_at[360] = function()
  local p, e = duel(29, "BAZOOKA", 220)
  for _ = 1, 3 do p.wp[1].delay = 0; Wm.fire(p) end
  follow(p, 60)
  p.wp[1].loading = 300
  e.hp, p.hp = 63, 81
end
scene_at[390] = function() local p, e = duel(30, "SHOTGUN", 120); Wm.damage(e, 100, 1); ticks(3); Cam.center(ftoi(e.x), ftoi(e.y)) end
local real_btn = btn
scene_at[420] = function()
  btn = real_btn
  local p, e = duel(31, "BAZOOKA", 200)
  e.lives, e.vis, e.killed, p.kills, Gm.winner = 0, false, 0, 4, 1
  Gm.state = "over"
end
scene_at[450] = function()
  local p, e = duel(32, "BAZOOKA", 170)
  Ai.think = real_think
  for _ = 1, 20 do Gm.play_frame() end
end
scene_at[480] = function()
  local p, e = duel(33, "BAZOOKA", 260)
  Bn.list = { { x = itof(190), y = itof(300), vy = 0, frame = 0, timer = 3000, weapon = 1 }, { x = itof(215), y = itof(300), vy = 0, frame = 1, timer = 3000 },
    { x = itof(240), y = itof(300), vy = 0, frame = 0, timer = 100, weapon = 2 } }
  Cam.center(ftoi(p.x) + 60, 300)
end
scene_at[510] = function() local p, e = duel(34, "CLUSTER BOMB", 260); p.aim = itof(80); Wm.fire(p); until_boom(300); follow(p, 12); Cam.center(ftoi(p.x) + 100, 290) end
scene_at[540] = function()
  local p, e = duel(35, "BIG NUKE", 300); p.aim = itof(80); Wm.fire(p)
  local n = 0
  while #Gm.no < 3 and n < 400 do Gm.tick(); n = n + 1 end
  follow(p, 22); Cam.center(ftoi(p.x) + 100, 290)
end
scene_at[570] = function()
  local p, e = duel(36, "NAPALM", 240); p.aim = itof(80); Wm.fire(p)
  local n = 0
  while #Gm.no < 3 and n < 400 do Gm.tick(); n = n + 1 end
  follow(p, 14); Cam.center(ftoi(p.x) + 110, 300)
end
scene_at[600] = function()
  local p, e = duel(37, "MISSILE", 300)
  p.aim = itof(80); Wm.fire(p)
  p.c.r = true; for _ = 1, 30 do Gm.tick(); Cam.process(p) end; p.c.r = false
  follow(p, 5)
end
scene_at[630] = function() local p, e = duel(38, "ZIMM", 250); p.aim = itof(90); Wm.fire(p); follow(p, 50) end
scene_at[660] = function()
  local p, e = stage(39)
  M.air_rect(380, 280, 480, 330)
  p.x, p.y, e.x, e.y = itof(440), itof(325), itof(100), itof(60)
  p.dir, p.aim = 0, itof(32)
  follow(p, 3)
end
scene_at[690] = function()
  local p, e = duel(40, "BAZOOKA", 250)
  Opt.mode = 3; Opt.tag = 600
  local Z = Gm.zone
  Z.x1, Z.y1, Z.x2, Z.y2, Z.holder, Z.contender, Z.frames, Z.timeout = 120, 270, 170, 304, 1, 1, 70, 900
  p.x, p.y = itof(145), itof(300); p.timer = 12; e.timer = 3
  Cam.center(ftoi(p.x) + 60, ftoi(p.y))
end
scene_at[720] = function()
  Opt.mode = 1
  Gm.state = "weapons"; Mn.avail = 9
  Opt.wtab[9], Opt.wtab[10], Opt.wtab[12], Opt.wtab[13] = 1, 2, 2, 1
end
local done = {}
function _update()
  local f = frame()
  for at, fn in pairs(scene_at) do
    if f >= at and not done[at] then done[at] = true; fn() end
  end
  update_game()
end
