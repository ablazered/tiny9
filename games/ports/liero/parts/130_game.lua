do
-- Game flow. One frame runs 2 or 3 ticks (TICKS) of the 70 Hz logic. The tick order is from OpenLiero Game::processFrame.
local TAP = 8                                          -- frames: START press shorter than TAP = tap
local END_TICKS = 180                                  -- Length of the fade-out after game over, in ticks. The game keeps running during the fade-out.
Gm.pad = { held = true, t = 0, tainted = true }
Gm.picks = nil
Gm.zone = { w = 50, h = 34 }

function Gm.pad_reset()                                -- START can be down here because START starts or resumes the game. That release does not count as a tap.
  Gm.pad = { held = true, t = 0, tainted = true }
end

function Gm.alive(w) return (Opt.mode ~= 1 and Opt.mode ~= 4) or w.lives > 0 end

function Gm.make_level()
  if Opt.level > 0 then srand((1000 + Opt.level) / 4096) end
  Gen.start()
  Gm.gen_level = Opt.level
end

function Gm.to_title()                                 -- The next level is generated in slices, one slice per frame, while the options are shown.
  Gm.state = "title"
  Ob.clear(); Bn.clear()
  Gm.shake, Gm.it, Gm.zone_co, Gm.end_t = 0, nil, nil, nil
  Gm.worms[1], Gm.worms[2] = nil, nil
  Cam.center(LW // 2, LH // 2)
  Gm.make_level()
end

function Gm.populate()                                 -- Worms start dead (killedTimer 150) and appear when fire is pressed.
  Ob.clear(); Bn.clear()
  Gm.shake, Gm.it, Gm.changed, Gm.tick_n, Gm.end_t = 0, nil, false, 0, nil
  local p, e = Wm.new(1, true, Gm.picks_human), Wm.new(2, false, Gm.picks)
  p.lives, e.lives = K.LIVES, K.LIVES
  Gm.worms[1], Gm.worms[2] = p, e
  Cam.center(0, 0)
  Gm.pad_reset()
  Snd.play("begin")
  Gm.state = "play"
  if Opt.mode == 3 then Gm.zone_start() end
end

function Gm.populate_now()
  Gm.populate()
  local p, e = Gm.worms[1], Gm.worms[2]
  local px, py = Gen.spawn(nil, nil, nil, nil)
  p.x, p.y = itof(px), itof(py); Wm.place(p)
  local ex, ey = Gen.spawn(px, py, nil, nil)
  e.x, e.y = itof(ex), itof(ey); Wm.place(e)
  Cam.center(px, py)
end

function Gm.new_game() Gen.level(); Gm.populate_now() end

function Gm.input(w)
  local c, o, pd = w.c, w.once, Gm.pad
  c.l, c.r, c.u, c.d = btn(LEFT), btn(RIGHT), btn(UP), btn(DOWN)
  c.fire, c.jump = btn(A), btn(B)
  o.l, o.r, o.jump, o.fire, o.next = btnp(LEFT, -1), btnp(RIGHT, -1), btnp(B, -1), btnp(A, -1), false
  local dig = btn(SELECT)
  if dig then c.l, c.r = true, true end                -- Digging is LEFT and RIGHT together, so SELECT presses both.
  local s = btn(START)
  if s then
    if not pd.held then pd.t, pd.tainted = 0, false end
    pd.t = pd.t + 1
    if c.l or c.r or c.u or c.d or c.fire or c.jump then pd.tainted = true end
  elseif pd.held and not pd.tainted and pd.t < TAP then
    o.next = true
  end
  pd.held = s
  c.change = s and (pd.tainted or pd.t >= TAP)         -- "change" is START held long or with another button. LEFT/RIGHT then change the weapon, and B/UP/DOWN control the rope.
end

function Gm.tick()
  for _, w in ipairs(Gm.worms) do if not w.human then Ai.think(w) end end
  Bn.process()
  Ob.step()
  Gm.tick_n = Gm.tick_n + 1
  Bn.step()
  for _, w in ipairs(Gm.worms) do Wm.process(w) end
  for _, w in ipairs(Gm.worms) do Rp.process(w) end
  Gm.mode_tick()
  Hud.banner_tick()
  Cam.process(Gm.worms[1])
  if Gm.end_t then
    Gm.end_t = Gm.end_t - 1
  elseif Gm.finished() then
    Gm.end_t = END_TICKS
  end
end

function Gm.finished()
  for _, w in ipairs(Gm.worms) do
    if Opt.mode == 1 or Opt.mode == 4 then
      if w.lives <= 0 then Gm.winner = 3 - w.id; return true end
    elseif w.timer >= Opt.tag then Gm.winner = Opt.mode == 3 and w.id or 3 - w.id; return true end
  end
end

function Gm.play_frame()
  Gm.input(Gm.worms[1])
  for _ = 1, TICKS[Gm.frame % 3 + 1] do if not Gm.end_t or Gm.end_t > 0 then Gm.tick() end end
  if Gm.shake > 0 then Gm.shake = Gm.shake - 1 end
  if Gm.end_t and Gm.end_t <= 0 then Gm.state = "over" end
end

function Gm.update()
  Gm.frame = Gm.frame + 1
  local s = Gm.state
  if s == "play" then Gm.play_frame()
  elseif s == "title" then
    if Gm.gen_level ~= Opt.level then Gm.make_level() end
    local ready = Gen.pump()
    if Mn.title_input() and ready then
      Gm.picks, Gm.state = Mn.random_picks(), "select"
      Snd.play("select")
    end
  elseif s == "weapons" then Mn.weapons_input()
  elseif s == "select" then
    if Mn.select_input() then Gm.picks_human = Mn.picks; Gm.populate() end
  elseif btnp(START, -1) then Gm.to_title(); Snd.play("select") end
end

function Gm.draw()
  local s = Gm.state
  if s == "title" or s == "select" or s == "weapons" then
    Rn.world()
    if s == "title" then Hud.title(Gen.co == nil) elseif s == "select" then Hud.select() else Hud.weapons() end
    return
  end
  Rn.world()
  Hud.strip()
  Hud.banners()
  if s == "over" then Hud.over() end
end
end
