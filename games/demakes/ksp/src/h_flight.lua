
WARP = {1, 5, 10, 50, 100, 1000, 10000, 100000}
-- The lowest altitude for each warp level, per body, is as in the original (KSP wiki, each body's "Reference Frames" table).
WALT = {
  Kerbol = {0, 3270000, 3270000, 6540000, 13080000, 26160000, 52320000, 65400000},
  Moho = {0, 10000, 10000, 30000, 50000, 100000, 200000, 300000},
  Eve = {0, 90000, 90000, 90000, 120000, 240000, 480000, 600000},
  Gilly = {0, 8000, 8000, 8000, 20000, 40000, 80000, 100000},
  Kerbin = {0, 70000, 70000, 70000, 120000, 240000, 480000, 600000},
  Mun = {0, 5000, 5000, 10000, 25000, 50000, 100000, 200000},
  Minmus = {0, 3000, 3000, 6000, 12000, 24000, 48000, 60000},
  Duna = {0, 50000, 50000, 60000, 100000, 300000, 600000, 800000},
  Ike = {0, 5000, 5000, 10000, 25000, 50000, 100000, 200000},
  Dres = {0, 10000, 10000, 30000, 50000, 100000, 200000, 300000},
  Jool = {0, 200000, 200000, 200000, 200000, 300000, 600000, 1200000},
  Laythe = {0, 50000, 50000, 60000, 120000, 240000, 480000, 600000},
  Vall = {0, 24500, 24500, 24500, 40000, 60000, 80000, 100000},
  Tylo = {0, 30000, 30000, 60000, 120000, 240000, 480000, 600000},
  Bop = {0, 24500, 24500, 24500, 40000, 60000, 80000, 100000},
  Pol = {0, 5000, 5000, 5000, 8000, 12000, 30000, 90000},
  Eeloo = {0, 4000, 4000, 20000, 30000, 40000, 70000, 150000},
}
loaded, vessels, act = {}, {}, nil
wi, pw = 1, 1
fx_booms = {}
fmsg, fmsg_t = "", 0
function fnote(s) fmsg, fmsg_t = s, 75 end
function add_boom(v, x, y, s)
  if not act then return end
  local b = BODY[v.body]
  local c, sn = mcos(-b.rang), msin(-b.rang)
  add(fx_booms, {qx = x * c - y * sn, qy = x * sn + y * c, body = v.body, age = 0, s = s})
  if act and v.body == act.body and mabs(x - act.x) + mabs(y - act.y) < 3000 then
    sfx("explosion") shake(4, 10) freeze(2)
  end
end
function flight_hurt() flash(3) shake(5, 12) freeze(3) end
function warp_floor(b, L) return max(b.atm or (b.amp * 1.6 + 1500), WALT[b.n][L]) end
function warp_alt_ok(v, L, now_only)
  if L <= 1 or v.landed then return true end
  local _, alt = vgeo(v)
  return alt > warp_floor(BODY[v.body], L) and (now_only or warp_ahead(v, L))
end
function warp_ahead(v, L)
  local b = BODY[v.body]
  local T = 2 * WARP[L] / 30
  if v.node and v.node.t > ut and v.node.t - ut < T then warp_why = "node" return false end
  local o = v.rails and v.orb or elems(b.mu, v.x, v.y, v.vx, v.vy)
  local pe, ap = pe_ap(o)
  local _, _, _, _, rT = state_of(o, o.M + o.n * T)
  local r0 = msqrt(v.x * v.x + v.y * v.y)
  local rmin, rmax = min(r0, rT), max(r0, rT)
  local M = o.e < 1 and wrapa(o.M) or o.M
  local tp = M < 0 and -M / o.n or (o.e < 1 and (TAU - M) / o.n or 1e30)
  if tp <= T then rmin = pe end
  if o.e < 1 and ((M < PI and (PI - M) / o.n <= T) or (M >= PI and (3 * PI - M) / o.n <= T)) then rmax = ap end
  if rmin - b.R < warp_floor(b, L) then warp_why = "low" return false end
  if b.par and rmax > b.soi then warp_why = "exit" return false end
  for k in all(b.kids) do
    local kb = BODY[k]
    if rmax > kb.a - kb.soi and rmin < kb.a + kb.soi then
      local ox, oy = state_of(o, o.M)
      ox, oy = v.x - ox, v.y - oy
      for i = 0, 16 do
        local t = T * i / 16
        local x, y = state_of(o, o.M + o.n * t)
        x, y = x + ox, y + oy
        local bx, by = body_pos_dt(k, t)
        if (x - bx) ^ 2 + (y - by) ^ 2 < (kb.soi * 0.999) ^ 2 then warp_why = kb.n return false end
      end
    end
  end
  return true
end
function start_flight(v)
  local b = BODY[KERBIN]
  v.body = KERBIN
  v.landed, v.clamp = true, true
  v.lon = 0
  v.lhd = 0
  v.galt = surf_h(b, 0, v.lon) + v.bot_m + 0.6
  set_landed_pos(v)
  act = v
  loaded = {v}
  wi, pw = 1, 1
  fx_booms = {}
  mapview, nodeedit, ymenu, sci_box = 0, false, nil, nil
  flight_t, flight_over = 0, nil
  cam_alt = 0
  TG.cur, TG.next = TG.pad, nil
  fnote(v.name)
  state = "flight"
  music_for_flight(true)
  flight_controls(v)
end
function flight_controls(v)
  controls{A = "stage", B = "SAS mode", X = "map view", Y = "actions", ["left/right"] = "pitch", ["up/down"] = "throttle", start = "warp up", select = "warp down"}
end
function sas_cycle(v)
  v.sas = (v.sas + 1) % 5
  if v.sas == 4 and not v.node then v.sas = 0 end
  v.hold = nil
  sfx{wave = "sq25", freq = 660 + v.sas * 80, ms = 60, vol = 0.4}
  fnote(({[0] = "SAS off", "SAS stability", "SAS prograde", "SAS retrograde", "SAS maneuver"})[v.sas])
end
function music_for_flight(force)
  local b = BODY[act.body]
  local _, alt = vgeo(act)
  local space = not b.atm or alt > b.atm * (flight_space and 0.9 or 1)
  if space ~= flight_space or force then
    flight_space = space
    play_music(space and "space" or nil)
  end
  space_music()
end
function resume_vessel(v)
  v.rails = false
  act = v
  loaded = {v}
  for o in all(vessels) do if o ~= v and o.body == v.body and o.kind ~= "flag" and o.landed and v.landed and mabs(wrapa(o.lon - v.lon)) * BODY[v.body].R < 2500 then add(loaded, o) end end
  del(vessels, v)
  wi, pw = 1, 1
  fx_booms = {}
  mapview, nodeedit, ymenu, sci_box = 0, false, nil, nil
  flight_t, flight_over = 0, nil
  if v.landed then set_landed_pos(v) elseif v.orb then v.x, v.y, v.vx, v.vy = state_of(v.orb) end
  state = "flight"
  music_for_flight(true)
end
function stash_flight()
  for v in all(loaded) do
    if not v.dead and (v.kind == "ship" or v.kind == "kerbal") then
      if not v.landed then v.orb = elems(BODY[v.body].mu, v.x, v.y, v.vx, v.vy) v.rails = true end
      if not v.landed and v.orb and v.orb.e < 1 then
        local pe = pe_ap(v.orb)
        if BODY[v.body].atm and pe < BODY[v.body].R + BODY[v.body].atm then v.doomed = true end
      end
      if not v.doomed then add(vessels, v) end
    end
  end
  loaded, act = {}, nil
end
-- Universal time is integer seconds plus a fraction, so that 1/30 s steps are not lost to float32 rounding after months of warp.
ut_i, ut_f = 0, 0
function add_time(dt)
  if flr(ut) ~= ut_i + flr(ut_f) and mabs(ut - (ut_i + ut_f)) > 2 then ut_i, ut_f = flr(ut), 0 end
  ut_f += dt
  if ut_f >= 1 then local w = flr(ut_f) ut_i += w ut_f -= w end
  ut = ut_i + ut_f
end
function step_all(dt, rails_warp)
  advance_bodies(dt)
  add_time(dt)
  for o in all(vessels) do
    if o.orb and not o.landed then orb_advance(o.orb, dt) end
  end
  for v in all(loaded) do
    if not v.dead then
      if rails_warp then
        if not v.rails then
          if v.landed then set_landed_pos(v) else to_rails(v) end
        end
        if v.rails then rails_step(v, dt) elseif v.landed then set_landed_pos(v) end
      else
        local cr = can_rails(v)
        if v.rails and not cr then v.rails = false end
        if cr and not v.rails then to_rails(v) end
        if v.rails then rails_step(v, dt) else phys_step(v, dt) end
      end
      if not v.dead and not v.landed then
        local changed = soi_check(v)
        if changed and v == act and (wi > 1 or warp_to) then wi, warp_to = 1, nil end
      end
      if v.kind == "debris" then v.life -= 1 if v.life <= 0 then v.dead = true end end
    end
  end
  if act.node and act.T and act.T > 0 and not act.dead then
    local a = act.T / act.m * dt
    act.node.ax += mcos(act.hd) * a act.node.ay += msin(act.hd) * a
  end
end
function flight_update()
  flight_t += 1
  if fmsg_t > 0 then fmsg_t -= 1 end
  for bm in all(fx_booms) do bm.age += 1 if bm.age > 24 then del(fx_booms, bm) end end
  if flight_over then
    flight_over.t += 1
    if flight_over.t > 45 then results_open(flight_over.why) end
    step_physics_frame()
    return
  end
  if sci_box then sci_input() step_physics_frame() return end
  if ymenu then ymenu_input() step_physics_frame() return end
  if nodeedit then node_input() step_physics_frame() return end
  local v = act
  v.input = 0
  if v.kind == "kerbal" then eva_input(v)
  else
    if btn(BTN_LEFT) then v.input = -1 end
    if btn(BTN_RIGHT) then v.input = 1 end
    if btn(BTN_UP) then v.thr = min(1, v.thr + 0.05) end
    if btn(BTN_DOWN) then v.thr = max(0, v.thr - 0.05) end
    if btnp(BTN_A) then
      if v.ctrl or v.stg == 1 then do_stage(v) else sfx("blip") end
    end
    if btnp(BTN_B) then sas_cycle(v) end
  end
  if autopilot then autopilot(v) end      -- Test hook for scripted flights, never set by the game
  if btnp(BTN_X) then map_next() end
  if btnp(BTN_Y) then ymenu_open() end
  if btnp(BTN_START) then warp_up() end
  if btnp(BTN_SELECT) then warp_down() end
  step_physics_frame()
  if state == "flight" and act and not act.dead then
    tg_job(act)
    check_progress(act)
    music_for_flight(false)
    engine_roar(act)
  end
end
MUS_V = 256
function engine_roar(v)
  local on = (v.T or 0) > 0 and wi == 1
  local mv = mid(MUS_V - 10, on and cur_tune and 80 or 256, MUS_V + 6)
  if mv ~= MUS_V then MUS_V = mv music_vol(-1, mv) end
  if not on then return end
  if not v.met_roar then v.met_roar = flight_t shake(2, 45) end
  local air = min(1, (act_patm or 0) * 2)
  local vol = mid(0.5, (v.acc or 0) / G0 / 2, 1) * (flight_t - v.met_roar < 45 and 2 or 1)
  if flight_t % 16 == 0 and air > 0.03 then
    sfx{wave = "noise", freq = 700 + 900 * air + rnd(200), ms = 600, vol = 0.12 * air * vol, attack = 60, release = 80}
  end
  if flight_t % 16 == 8 and air < 0.95 then
    local hull = (1 - air) * vol
    sfx{wave = "tri", freq = 124 + rnd(4), ms = 700, vol = 0.12 * hull, attack = 160, release = 170, vibrato = 2, vibrato_rate = 5}
    sfx{wave = "noise", freq = 300 + rnd(60), ms = 620, vol = 0.07 * hull, attack = 80, release = 90}
  end
end
function map_after(m, stay)
  local b = BODY[act.body]
  local sys = (#b.kids == 0 and b.par) or act.body
  m += 1
  if m == 3 and sys == 1 then m = 4 end
  if m == 4 and not map_goal(act) then m = 5 end
  if m > 4 then m = stay and 1 or 0 end
  return m
end
function map_next(stay)
  mapview = map_after(mapview, stay)
  sfx("blip")
end
function warp_up()
  local v = act
  local allr = true
  for o in all(loaded) do if not o.dead and not o.landed and not can_rails(o) then allr = false end end
  if v.landed and v.kind ~= "kerbal" and v.T and v.T > 0 then allr = false end
  if allr then
    if wi < #WARP and warp_alt_ok(v, wi + 1) then wi += 1 pw = 1 sfx("select") else fnote("Cannot warp faster here") sfx("blip") end
  else
    if pw < 4 then pw += 1 wi = 1 sfx("select") fnote("Physics warp " .. pw .. "x") end
  end
end
function warp_down()
  if wi > 1 then wi -= 1 elseif pw > 1 then pw -= 1 end
  warp_to = nil
  sfx("select")
end
function step_physics_frame()
  if state ~= "flight" or not act then return end
  local v = act
  if wi > 1 then
    local ok = true
    for o in all(loaded) do if not o.dead and not o.landed and not can_rails(o) then ok = false end end
    if not ok then wi = 1 end
    while wi > 1 and not warp_alt_ok(v, wi) do wi -= 1 end
  end
  if warp_to then
    local left = warp_to - ut
    local allr = true
    for o in all(loaded) do if not o.dead and not o.landed and not can_rails(o) then allr = false end end
    wi = 1
    if allr then for L = 2, #WARP do if WARP[L] * 3 < left and warp_alt_ok(v, L) then wi = L end end end
    if left <= 2 then warp_to = nil wi = 1 end
  end
  if wi > 1 then
    local total, done = WARP[wi] / 30, 0
    for i = 1, 80 do
      if done >= total then break end
      local b = BODY[v.body]
      local _, alt = vgeo(v)
      local sp = msqrt(v.vx * v.vx + v.vy * v.vy)
      local safe = b.atm or (b.amp * 1.6 + 1500)
      local dt = min(total - done, max(0.5, (alt - safe) / max(1, sp) * 0.5))
      if v.landed then dt = total - done end
      step_all(dt, true)
      done += dt
      if not v.landed and (not warp_alt_ok(v, wi, true) or not can_rails(v)) then wi = max(1, wi - 1) if not can_rails(v) then wi = 1 end break end
    end
  else
    for i = 1, pw do step_all(1 / 30, false) end
  end
  for o in all(loaded) do
    if o.dead then del(loaded, o)
    elseif o ~= act then
      local far = o.body ~= act.body or mabs(o.x - act.x) + mabs(o.y - act.y) > 2500
      if far then
        del(loaded, o)
        if o.kind == "ship" or o.kind == "kerbal" then add(vessels, o) o.orb = elems(BODY[o.body].mu, o.x, o.y, o.vx, o.vy) o.rails = true end
      end
    end
  end
  if flight_t % 15 == 0 then
    for o in all(vessels) do
      if o.body == act.body and o.kind ~= "flag" then
        if not o.landed and o.orb then o.x, o.y, o.vx, o.vy = state_of(o.orb) elseif o.landed then set_landed_pos(o) end
        if mabs(o.x - act.x) + mabs(o.y - act.y) < 2200 then del(vessels, o) o.rails = false add(loaded, o) end
      end
    end
  end
  if act.dead and not flight_over then
    local other
    for o in all(loaded) do if not o.dead and o.kind == "ship" and o.ctrl then other = o end end
    flight_over = {t = 0, why = "Catastrophic failure!"}
  end
  local nl = act.node and act.node.dvx and msqrt(act.node.dvx ^ 2 + act.node.dvy ^ 2)
  if act.node then act.nodev = node_left(act) if act.nodev and (act.nodev[3] < 0.3 or (act.thr == 0 and act.nodev[3] < max(1, nl * 0.02))) and (act.node.ax ~= 0 or act.node.ay ~= 0) then act.node = nil act.nodev = nil fnote("Maneuver complete") sfx("coin") if act.sas == 4 then act.sas = 1 end end end
end

function eva_input(v)
  local b = BODY[v.body]
  v.jet = 0
  local up = math.atan(v.y, v.x)
  local ux, uy = mcos(up), msin(up)
  local ex, ey = -uy, ux
  if v.landed then
    local dir = (btn(BTN_RIGHT) and 1 or 0) - (btn(BTN_LEFT) and 1 or 0)
    if dir ~= 0 then
      local g = b.mu / (b.R * b.R)
      local spd = g > 3 and 1.6 or 1.1
      v.lon = v.lon + dir * spd / 30 / b.R
      v.face = dir
      if flight_t % 10 == 0 then sfx{wave = "noise", freq = 1800 * (0.94 + rnd(0.12)), ms = 30, vol = 0.2} end
      v.galt = vground(v) + 0.01
      if b.ocean and v.galt < 0 then v.galt = 0 end
    end
    v.walk = dir ~= 0
    if btnp(BTN_A) then
      v.landed = false
      set_landed_pos(v)
      v.vx += ux * 2.6 v.vy += uy * 2.6
      v.x += ux * 0.1 v.y += uy * 0.1
      sfx("jump")
    end
  else
    local jx, jy = 0, 0
    if btn(BTN_LEFT) then jx -= 1 end
    if btn(BTN_RIGHT) then jx += 1 end
    if btn(BTN_UP) then jy += 1 end
    if btn(BTN_DOWN) then jy -= 1 end
    if (jx ~= 0 or jy ~= 0) and v.mono > 0 then
      local l = msqrt(jx * jx + jy * jy)
      v.jetx, v.jety = (ex * jx + ux * jy) / l, (ey * jx + uy * jy) / l
      v.jet = 0.1
      v.mono = max(0, v.mono - 0.01)
      if flight_t % 4 == 0 then sfx{wave = "noise", freq = 2400, ms = 50, vol = 0.15} end
      if jx ~= 0 then v.face = jx end
    end
  end
end
function go_eva(v)
  local name = v.crew[#v.crew]
  local ac = fac_lvl("ac")
  if v.body ~= KERBIN and ac < 2 and gmode ~= 3 then fnote("Upgrade Astronaut Complex for EVA") sfx("blip") return end
  deli(v.crew, #v.crew)
  local up = math.atan(v.y, v.x)
  local ux, uy = mcos(up), msin(up)
  local k = {kind = "kerbal", name = name, body = v.body, x = v.x + uy * (v.hw_m + 1), y = v.y - ux * (v.hw_m + 1), vx = v.vx, vy = v.vy, hd = up, om = 0, m = 0.094, cda = 0.1, mono = 5, crew = {name}, data = {}, log = v.log, vis = v.vis, heat = 0, face = 1, met0 = v.met0}
  if v.landed then
    k.landed = true
    k.lon = v.lon + (v.hw_m + 1.2) / BODY[v.body].R
    k.galt = vground(k) + 0.01
    if BODY[v.body].ocean and k.galt < 0 then k.galt = 0 end
    k.lhd = 0
    set_landed_pos(k)
  end
  add(loaded, k)
  k.mother = v
  act = k
  fnote(name .. " on EVA")
  sfx("powerup")
  vlog(v, name .. " went on EVA")
  controls{A = "jump", Y = "actions", X = "map view", dpad = "walk / jetpack", start = "warp up", select = "warp down"}
end
function board(k, v)
  add(v.crew, k.name)
  k.dead = true
  act = v
  for d in all(k.data) do add_data(v, d) end
  fnote(k.name .. " boarded")
  sfx("pickup")
  flight_controls(v)
end
function plant_flag(k)
  local b = BODY[k.body]
  local f = {kind = "flag", name = b.n .. " Flag", body = k.body, landed = true, lon = k.lon + 1.5 / b.R, galt = vground(k) + 0.01, lhd = 0, crew = {}, data = {}, vis = {}, log = {}, stack = {}, sf = k.sf, lat = k.lat, lon3 = k.lon3, az = k.az}
  if b.ocean and f.galt < 0 then f.galt = 0 end
  set_landed_pos(f)
  add(vessels, f)
  add(loaded, f)
  sfx("powerup") jingle("win")
  emit("confetti", GW // 2, MID_Y, 20)
  fnote("Flag planted on " .. b.n)
  flags_planted[b.i] = true
  world_first("flag" .. b.i)
  contract_event("flag", b.i)
end
