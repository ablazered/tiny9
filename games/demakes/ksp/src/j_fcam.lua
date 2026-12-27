
CF, SCX, SCY = 300, 200, 118
CB, CD, CSB, CCB = 0.05, 30, 0, 1
dbg = {}
function cam_setup(alt)
  local b = BODY[act.body]
  local a = max(0, alt)
  local dep = math.acos(b.R / (b.R + a))
  CB = min(0.04 + 0.56 * (1 - mexp(-a / 60000)), dep + 0.04)
  CB = max(CB, dep - (COMPACT and 0.07 or 0.15))
  local w = mid(0, (dep - 0.85) / 0.6, 1)
  w = w * w * (3 - 2 * w)
  CB = lerp(CB, PI / 2 - 0.05, w)
  local fit = max(30, ((act.kind == "ship" or act.kind == "debris") and act.len or 0) * CF / (COMPACT and 62 or CRAFT_PX))
  if not act.cam_d then act.cam_d = fit
  elseif act.cam_u ~= gframe then act.cam_u = gframe act.cam_d = act.cam_d + (fit - act.cam_d) * 0.06 end
  CD = act.cam_d
  CSB, CCB = msin(CB), mcos(CB)
  CAMX, CAMY, CAMZ, CYAW = 0, CD * CSB, -CD * CCB, nil
  local below = (act.kind == "ship" and act.bot_m or 1) * CF / CD
  SCY = mid(58, 114 - below, 118) + (COMPACT and 0 or DY / 2)
  SCX = COMPACT and (GW - 135) / 2 or GW / 2
  BGX = SCX + (COMPACT and -80 or 105) * w
end
BGX = 200
CRAFT_PX = 74
-- Vessel frame: x along track, y up, z north. CYAW nil looks along z. CB is the down tilt. Returns screen x, y, px/m, or nil behind the camera.
function cam_proj(px, py, pz)
  local rx, ry, rz = px - CAMX, py - CAMY, pz - CAMZ
  if CYAW then rx, rz = rx * CCY - rz * CSY, rx * CSY + rz * CCY end
  local zc = -ry * CSB + rz * CCB
  if zc < 0.5 then return nil end
  local yc = ry * CCB + rz * CSB
  return SCX + CF * rx / zc, SCY - CF * yc / zc, CF / zc
end
-- Surface point: d is the east offset angle (radians), h the height above datum, z the depth.
function surf_proj(d, h, z)
  local Rh = BODY[act.body].R + h
  local s = msin(d / 2)
  local rx, ry, rz = Rh * msin(d) - CAMX, (h - act_alt) - Rh * 2 * s * s - CAMY, (z or 0) - CAMZ
  if CYAW then rx, rz = rx * CCY - rz * CSY, rx * CSY + rz * CCY end
  local zc = -ry * CSB + rz * CCB
  if zc < 0.5 then return nil end
  local yc = ry * CCB + rz * CSB
  return SCX + CF * rx / zc, SCY - CF * yc / zc, CF / zc
end
function rel_local(o)
  local dx, dy = o.x - act.x, o.y - act.y
  return dx * act_ex + dy * act_ey, dx * act_ux + dy * act_uy
end

function sline(x0, y0, x1, y1, c)
  if x0 > x1 then x0, y0, x1, y1 = x1, y1, x0, y0 end
  local xr = GW - 1
  if x1 < 0 or x0 > xr then return end
  if x0 < 0 then y0 = y0 + (y1 - y0) * (0 - x0) / (x1 - x0) x0 = 0 end
  if x1 > xr then y1 = y0 + (y1 - y0) * (xr - x0) / (x1 - x0) x1 = xr end
  line(x0, y0, x1, y1, c)
end
RWY_E, RWY_W = -300, -2400            -- Runway ends, meters east of the launch pad.
-- World decorations around KSC: {e = meters east, z = depth in meters, ppm = art px per meter, key = sprite}
KSC_OBJ = {}
function ksc_objects()
  KSC_OBJ = {}
  for b in all(KSCB) do if b.e then add(KSC_OBJ, {e = b.e, z = b.z, ppm = 0.9, key = b.s}) end end
  table.sort(KSC_OBJ, function(a, b) return a.z < b.z end)
  for i = 1, 26 do add(KSC_OBJ, {e = (i * 977) % 3000 - 1500, z = 120 + (i * 613) % 1400, ppm = 2, s = TREE}) end
  for i = 1, 14 do add(KSC_OBJ, {e = (i * 7919) % 60000 - 30000, z = 2000 + (i * 3331) % 14000, h = 1800 + (i * 431) % 2500, ppm = 0.025, s = CLOUD, cloud = true}) end
end
streaks, puffs, SEPS = {}, {}, {}
STREAKS = 44
for i = 1, STREAKS do add(streaks, {x = rnd(1), y = rnd(1), z = 0.6 + rnd(0.7)}) end
STREAKR = array(STREAKS * 4, "f32")
STARS = {}
for i = 1, 60 do add(STARS, {a = rnd(TAU), y = rnd(1)}) end

CPIC = {}
function craft_pic(o, key, sx, sy, turns, s)
  if o ~= act then return false end
  local C = CPIC
  local tq, sq = flr(turns * 256 + 0.5) % 256, flr(s * 400 + 0.5)
  if C.o ~= o or C.key ~= key or C.t ~= tq or C.s ~= sq then
    C.o, C.key, C.t, C.s, C.u, C.ok = o, key, tq, sq, gframe, false
    return false
  end
  if not C.ok then return false end
  sheet(2) sspr(0, PS.h, C.w, C.h, flr(sx) - C.ax, flr(sy) - C.ay) sheet(0)
  return true
end
function craft_pic_make(o, sx, sy)
  local C = CPIC
  if o ~= act or C.ok or C.u == gframe then return end
  for nd in all(o.stack) do if nd.dep then return end end
  local x0, y0, x1, y1 = 999, 999, -999, -999
  for i = 1, SQN do
    local q = SQ[i]
    if type(q[5]) ~= "number" then return end
    local hw, hh = q[1].w * q[5] / 2 + 2, q[1].h * q[5] / 2 + 2
    if C.t ~= 0 then hw = msqrt(hw * hw + hh * hh) hh = hw end
    x0, y0, x1, y1 = min(x0, q[2] - hw), min(y0, q[3] - hh), max(x1, q[2] + hw), max(y1, q[3] + hh)
  end
  x0, y0 = flr(x0), flr(y0)
  C.w, C.h, C.ax, C.ay = flr(x1) - x0 + 1, flr(y1) - y0 + 1, flr(sx) - x0, flr(sy) - y0
  if C.w > 256 or C.h > 192 then return end
  ps_open()
  sheet(2) sheetop("fill", 0, PS.h, C.w, C.h, 0) sheet(0)
  local n = SQN
  for i = 1, n do local q = SQ[i] q[2], q[3] = q[2] - x0, q[3] - y0 + PS.h end
  -- No part pictures are built during this step because they use the same sheet.
  local new = PS.new
  PS.new = PS_NEW
  target(2) sq_draw() target()
  PS.new = new
  for i = 1, n do local q = SQ[i] q[2], q[3] = q[2] + x0, q[3] + y0 - PS.h end
  SQN = n
  C.ok = true
end
function draw_plasma(o, sx, sy, s, up)
  local avx, avy = vel_mode(o)
  local a = math.atan(avy, avx) - up
  local fx, fy = msin(a), -mcos(a)
  local g = min(1, (o.glow - 0.35) / 1.2)
  local dl = wrapa(o.hd - up) - a
  local along, across = mabs(mcos(dl)), mabs(msin(dl))
  local len, hw = (o.len or 1) * ART * s / 2, (o.hw_m or 1) * ART * s
  local front, w = along * len + across * hw + 5 + 3 * g, along * hw + across * len + 4 + 4 * g
  local tail = front + 26 + 74 * g
  local function shape(k, grow)
    local p = {}
    local function pt(f, c) add(p, sx + fx * f - fy * c) add(p, sy + fy * f + fx * c) end
    for i = -4, 4 do local t = i / 4 * PI / 2 pt(front * k * mcos(t) + grow, w * k * msin(t)) end
    for i = 0, 6 do
      local c = w * k * (1 - i / 3)
      pt(-tail * k * (i % 2 == 0 and 0.45 + rnd(0.3) or 0.8 + rnd(0.35)), c * 0.9)
      if i < 6 then pt(-tail * k * 0.35, w * k * (1 - (i + 0.5) / 3) * 0.95) end
    end
    return p
  end
  light_draw(polyfill, shape(1, 0), 7)
  if not DARK then polyfill(shape(0.72, front * 0.2), 0) end
  for i = 1, 3 + flr(6 * g) do
    local f, c = -rnd(tail * 1.5), (rnd(2) - 1) * w * 1.3
    local x, y = sx + fx * f - fy * c, sy + fy * f + fx * c
    line(x, y, x - fx * (4 + 6 * g), y - fy * (4 + 6 * g), sky_ink(x, y))
  end
end
local FLQ, CHQ = {}, {}
function draw_vessel(o, sx, sy, pm)
  local s = pm / ART
  local up = math.atan(o.y, o.x)
  local dl = wrapa(o.hd - up)
  local turns = -dl / TAU
  local cd, sd = mcos(dl), msin(dl)
  if o.kind == "kerbal" then
    local img = (o.walk and flight_t % 12 < 6) and EVA2 or EVA
    local ks = s * 0.7
    hspr(img, sx, sy - 11 * ks, 0, {(o.face or 1) < 0 and -ks or ks, ks})
    if (o.jet or 0) > 0 then
      for i = 1, 3 do light_draw(line, sx - o.jetx * (6 + i * 3) * s, sy - 10 * s + o.jety * (6 + i * 3) * s, sx - o.jetx * (8 + i * 3) * s, sy - 10 * s + o.jety * (8 + i * 3) * s, 7) end
    end
    return
  end
  if o.kind == "flag" then hspr(FLAG, sx + 7 * s, sy - 10 * s, 0, s) return end
  if s < 0.12 then light_draw(circ, sx, sy, 4, 7) light_draw(circfill, sx, sy, 2, 7) return end
  local com = o.com or 0
  local function at(ox, oy)
    local along, side = (com - oy) * s, ox * s
    return sx + along * sd + side * cd, sy - along * cd + side * sd
  end
  local key = (o.stg or 0) * 10000 + #o.stack
  if o.dq_k ~= key then
    o.dq_k, o.dq = key, {}
    draw_order(o.stack, function(nd, mir) add(o.dq, nd) add(o.dq, mir) end)
  end
  if (o.glow or 0) > 0.35 and not o.chute then draw_plasma(o, sx, sy, s, up) end
  local dq = o.dq
  local pic = not o.chute and craft_pic(o, key, sx, sy, turns, s)
  for qi = 1, #dq, 2 do
    local nd, mir = dq[qi], dq[qi + 1]
    local p = PART[nd.p]
    local x, y = at((nd.ox or 0) * mir, nd.oy or 0)
    if not pic then sq_add((mir < 0 and p.radial) and p.sprf or p.spr, x, y, turns, s) end
    if (nd.lit or 0) > 0 and (p.k == "eng" or p.k == "srb") then
      local L = max(14 * nd.lit, (p.k == "srb" and 46 or 16 + 34 * nd.lit) * (0.85 + rnd(0.3)) * s * (act_patm < 0.1 and 1.4 or 1))
      local bx, by = at((nd.ox or 0) * mir, (nd.oy or 0) + p.hh / 2)
      add(FLQ, {bx, by, L, (p.w / 2 - 1) * s * (act_patm < 0.1 and 1.5 or 1), p.k == "srb"})
    end
    if nd.dep and (p.k == "chute" or p.k == "rchute") then
      local x0, y0 = at((nd.ox or 0) * mir, (nd.oy or 0) - p.hh / 2)
      local L = (nd.dep == 2 and 26 or 18) * s
      local k = nd.dep == 2 and (0.4 + 0.6 * nd.open) or 1
      add(CHQ, {x0, y0, x0, y0 - L, k})
      sq_add(nd.dep == 2 and CANOPY or SEMICANOPY, x0, y0 - L, 0, {s * k, s})
    end
  end
  for c in all(CHQ) do
    ringed_draw(line, c[1], c[2], c[3] - 14 * s * c[5], c[4] + 4 * s, 7) ringed_draw(line, c[1], c[2], c[3] + 14 * s * c[5], c[4] + 4 * s, 7)
  end
  if not pic then craft_pic_make(o, sx, sy) end
  sq_draw()
  local srb, nsrb, k_srb = false, 0, 0
  for f in all(FLQ) do if f[5] then srb = true nsrb += 1 end end
  for fi = 1, #FLQ do
    local f = FLQ[fi]
    local bx, by, L, wdt = f[1], f[2], f[3], f[4]
    local tx, ty = bx - sd * L, by + cd * L
    light_draw(polyfill, {bx + cd * wdt, by + sd * wdt, tx, ty, bx - cd * wdt, by - sd * wdt}, 7)
    if not DARK then polyfill({bx + cd * wdt * 0.5, by + sd * wdt * 0.5, bx - sd * L * 0.6, by + cd * L * 0.6, bx - cd * wdt * 0.5, by - sd * wdt * 0.5}, 0) end
    if o == act and trail_due and (f[5] or not srb) and trail_i % (srb and nsrb or #FLQ) + 1 == (f[5] and k_srb + 1 or fi) then
      trail_i += 1
      trail_puff(tx, ty, s, f[5])
    end
    if f[5] then k_srb += 1 end
  end
  if o == act and #FLQ > 0 and act_patm > 0.02 then pad_smoke(o) end
  for i = #FLQ, 1, -1 do FLQ[i] = nil end
  for i = #CHQ, 1, -1 do CHQ[i] = nil end
end
PAD_H = 25           -- Reach of the exhaust below the craft, in meters.
function pad_smoke(o)
  local b = BODY[o.body]
  local h = act_alt - (o.bot_m or 0) - max(0, surf_h(b, act_lat, act_lon))
  if h >= PAD_H or puff_u == gframe then return end
  puff_u = gframe
  local x, y = o.x - act_ux * ((o.bot_m or 0) + h - 1), o.y - act_uy * ((o.bot_m or 0) + h - 1)
  local c, sn = mcos(-b.rang), msin(-b.rang)
  for side = -1, 1, 2 do
    if #puffs >= 48 then deli(puffs, 1) end
    local p = {qx = x * c - y * sn, qy = x * sn + y * c, body = o.body, age = 0, vu = 0}
    local r = msqrt(p.qx * p.qx + p.qy * p.qy)
    p.ux, p.uy = p.qx / r, p.qy / r
    local vs = 14 + rnd(66)
    p.g, p.lift, p.vs = 0.07 + vs * 0.0022, 3 + vs * 0.14, vs * side
    add(puffs, p)
  end
end
function puff_move(p)
  p.vs *= 0.96
  p.vu += (p.lift - p.vu) * 0.03
  local ux, uy = p.ux, p.uy
  p.qx += (-uy * p.vs + ux * p.vu) / 30
  p.qy += (ux * p.vs + uy * p.vu) / 30
end
function draw_flight_world()
  local v = act
  local b = BODY[v.body]
  local up, alt = vgeo(v)
  act_alt = alt
  act_ux, act_uy = mcos(up), msin(up)
  act_ex, act_ey = -act_uy, act_ux
  act_lat, act_lon = track_pos(v)
  act_patm = pressure(b, alt)
  cam_setup(alt)
  -- Sky and ground are cached in sheet 3. At high altitude the next picture is built one band per frame.
  local K = GC.k
  local same = K and K[1] == v.body and K[2] == flr(act_lat * 1e7) and K[3] == flr(act_lon * 1e7) and K[4] == flr(alt * 10)
    and K[5] == CAMX and K[6] == CAMY and K[7] == CAMZ and K[8] == CB and K[9] == CF and K[10] == TG.cur and K[11] == flr(ut / 60)
  local low = low_view(b, alt)
  local near = K and GC.key and not low and not GC.low3d and K[1] == v.body and mabs(CB - GC.cb) * CF < 3 and mabs(SCY - GC.scy) < 14
    and (mabs(act_lat - GC.lat) + mabs(wrapa(act_lon - GC.lon))) * b.R + mabs(alt - GC.alt) < alt * 0.03
  if near then
    if GC.job or not same then ground_band(v, b, alt, up) end
    show_ground(flr(SCY - GC.scy + 0.5))
  elseif same and GC.key then
    show_ground(0)
    low3d, dbg.hor, dbg.hor_edge = GC.low3d, GC.hor, GC.hor_edge
  else
    GC.job = nil
    BY0, BY1 = 0, GH - 1
    draw_ground_layer(v, b, alt, up)
    if same or not low then
      strip_open()
      grab(3, 0, GC.at, 0, 0, GW, GH)
      GC.key, GC.low3d, GC.hor, GC.hor_edge = true, low3d, dbg.hor, dbg.hor_edge
      GC.cb, GC.scy, GC.lat, GC.lon, GC.alt = CB, SCY, act_lat, act_lon, alt
    else GC.key = nil end
  end
  if not same then
    K = K or {}
    GC.k = K
    K[1], K[2], K[3], K[4], K[5], K[6], K[7], K[8], K[9], K[10], K[11] = v.body, flr(act_lat * 1e7), flr(act_lon * 1e7), flr(alt * 10), CAMX, CAMY, CAMZ, CB, CF, TG.cur, flr(ut / 60)
  end
  if low3d then terrain_marks() end
  draw_ksc_world(v, b, alt)
end
-- GC.at: first row in sheet 3 of the shown picture (0 or GH). The next picture is built in the other half.
GC = {at = 0}
BY0, BY1 = 0, 0
function show_ground(dy)
  sheet(3) sspr(0, GC.at, GW, GH, 0, dy)
  if dy > 0 then sspr(0, GC.at, GW, dy, 0, 0) elseif dy < 0 then sspr(0, GC.at + GH + dy, GW, -dy, 0, GH + dy) end
  sheet(0)
end
function ground_band(v, b, alt, up)
  local J = GC.job
  if not J then
    J = GJOB
    GC.job = J
    sky_dark(b, alt)
    low3d = false
    ground_cam(v, b, alt)
    limb_spans(b, alt)
    J.n = globe_shape(b, alt)
    J.up, J.alt, J.i, J.cb, J.scy, J.lat, J.lon = up, alt, 0, CB, SCY, act_lat, act_lon
    J.of = alt > b.R * 0.65 and 8 or 3
    J.y0, J.y1 = mid(0, LIMB.y0, GH), mid(0, LIMB.y1, GH)
    return
  end
  local function edge(i) return i <= 0 and 0 or i >= J.of and GH or flr((J.y0 + (J.y1 - J.y0) * i / J.of) / 4) * 4 end
  BY0, BY1 = edge(J.i), edge(J.i + 1) - 1
  if BY1 >= BY0 then
    globe_rows(b, J.alt, J.n)
    draw_stars(b, J.alt, J.up)
    grab(3, 0, GH - GC.at + BY0, 0, BY0, GW, BY1 - BY0 + 1)
    rectfill(0, BY0, GW - 1, BY1, 0)
  end
  J.i += 1
  if J.i >= J.of then
    GC.at, GC.job = GH - GC.at, nil
    GC.cb, GC.scy, GC.lat, GC.lon, GC.alt = J.cb, J.scy, J.lat, J.lon, J.alt
  end
end
GJOB = {}
function low_view(b, alt) return TG.cur and TG.cur.b == b and TG.top_b == b and alt - TG.top < low_alt(b) end
DARK, SKY_FULL, SKY_D = false, false, 0
function sky_dark(b, alt)
  SKY_D = b.atm and (alt / b.atm - 0.2) * 2.27 or 2
  DARK, SKY_FULL = SKY_D >= 0.5, SKY_D > 1.25
end
function draw_sky(alt, b, P, n)
  local function sky(c, y0, y1)
    y0, y1 = max(y0, BY0), min(y1, BY1)
    if y0 > y1 then return end
    local top = P and n >= 8 and max(y0, flr(LIMB.y0) - 1) or y1 + 1
    if top > y0 then rectfill(0, y0, GW - 1, min(y1, top - 1), c) end
    if top <= y1 then clip(0, top, GW, y1 - top + 1) polyfill(SKYP, c) clip() end
  end
  if P and n >= 8 then
    -- The screen rectangle and the shape form one path, joined by a doubled edge. The even-odd fill leaves the shape empty.
    local q, w, h = SKYP, GW + 2, GH + 2
    q[1], q[2], q[3], q[4], q[5], q[6], q[7], q[8], q[9], q[10] = -2, -2, w, -2, w, h, -2, h, -2, -2
    for i = 1, n do q[10 + i] = P[i] end
    q[11 + n], q[12 + n] = P[1], P[2]
    for i = #q, n + 13, -1 do q[i] = nil end
  end
  if SKY_FULL then sky(7, 0, GH - 1) return end
  if P then sky(0, 0, GH - 1) end
  if SKY_D <= 0.03 then return end
  for i = 0, 4 do
    local ink = flr(mid(0, SKY_D - i * 0.06, 1) * 16 + 0.5) / 16
    if ink > 0 then dither(ink) sky(7, i * 30, i < 4 and i * 30 + 29 or GH - 1) end
  end
  dither()
end
SKYP = {}
function sky_ink(x, y)
  if not DARK then return 7 end
  local i = mid(0, flr(x / LIMB.d + 0.5), LIMB.n - 1)
  local t = LIMB.t[i]
  return (not t or y < t or y > LIMB.b[i]) and 0 or 7
end
function light_draw(fn, ...)
  if not DARK then return ringed_draw(fn, ...) end
  for d = 1, 4 do camera(HX[d] + CAMOX, HY[d] + CAMOY) fn(...) end
  camera(CAMOX, CAMOY) drawmode("paper") fn(...) drawmode()
end
function draw_stars(b, alt, up)
  local starfade = b.atm and mid(0, (alt - b.atm * 0.45) / (b.atm * 0.3), 1) or 1
  if starfade <= 0 then return end
  for i, st in ipairs(STARS) do
    if i / #STARS < starfade then
      local x, y = ((st.a - up) % TAU) / TAU * 1600 - 600, st.y * STAR_H
      if x > 0 and x < GW and y >= BY0 and y <= BY1 and sky_ink(x, y) == 0 then pset(x, y, 0) if i % 9 == 0 then pset(x + 1, y, 0) pset(x - 1, y, 0) pset(x, y + 1, 0) pset(x, y - 1, 0) end end
    end
  end
end
function draw_ground_layer(v, b, alt, up)
  sky_dark(b, alt)
  low3d = low_view(b, alt)
  if low3d then
    draw_sky(alt, b)
    LIMB.n = 1 LIMB.t[0] = nil
    draw_stars(b, alt, up)
  end
  draw_ground(v, b, alt)
  if not low3d then draw_stars(b, alt, up) end
  if dbg.on then dbg.hor, dbg.hor_edge = LIMB.t[LIMB.n // 2], LIMB.t[2] end
end
function draw_ksc_world(v, b, alt)
  local up = math.atan(v.y, v.x)
  dbg.vab_y, dbg.vab_s, dbg.vab_g = nil, nil, nil
  if b.i == KERBIN then
    local dl0 = wrapa(-act_lon)
    if mabs(dl0) * b.R < 40000 and alt < 400000 then
      for i = #KSC_OBJ, 1, -1 do
        local o = KSC_OBJ[i]
        if o.cloud then
          if b.atm and alt < 12000 then
            local d = dl0 + (o.e + ut * 3) / b.R
            local x, y, s = surf_proj(d, o.h, o.z)
            if x and x > -200 and x < 600 and y > (COMPACT and 56 or -40) and y < 280 then hspr(o.s, x, y, 0, s / o.ppm) end
          end
        else
          if o.key or alt < 68 or (o.z - CAMZ) * CCB * 0.3 * o.ppm <= CF then
          local d = dl0 + o.e / b.R
          local x, y, s = surf_proj(d, 68, o.z)
          if x and x > -300 and x < 700 and y < 320 then
            local sc = s / o.ppm
            local img = o.key and bld_img(o.key) or o.s
            if o.key then if sc > 0.15 then bld_draw(o.key, x, y - img.h * sc / 2, sc) else ringed_draw(pset, x, y, 7) end
            elseif sc >= 0.3 then hspr(img, x, y - img.h * sc / 2, 0, sc) end
            if o.key == "vab" then dbg.vab_y, dbg.vab_s = y, s local _, gy = surf_proj(d, 68, o.z) dbg.vab_g = gy end
          end
          end
        end
      end
      local x, y, s = surf_proj(dl0, 68, 0)
      if x and x > -400 and x < 800 then
        local sc = s / 5
        local pimg = bld_img("pad")
        bld_draw("pad", x, y - pimg.h * sc / 2 + 1, sc)
        dbg.pad_y, dbg.pad_s = y, s
      end
      local r0x, r0y = surf_proj(dl0 + RWY_E / b.R, 68, 0)
      local r1x, r1y = surf_proj(dl0 + RWY_W / b.R, 68, 0)
      if r0x and r1x and max(r0x, r1x) > 0 and min(r0x, r1x) < GW then
        sline(r0x, r0y - 1, r1x, r1y - 1, 0) sline(r0x, r0y, r1x, r1y, 7)
        for m = RWY_W, RWY_E, 60 do
          local x0, y0 = surf_proj(dl0 + m / b.R, 68, 0)
          local x1 = surf_proj(dl0 + (m + ((m < RWY_W + 100 or m > RWY_E - 100) and 50 or 25)) / b.R, 68, 0)
          if x0 and x1 and max(x0, x1) > 0 and min(x0, x1) < GW then sline(x0, y0 + 1, x1, y0 + 1, 7) end
        end
      end
    end
  elseif b.crater then
    for i = -6, 6 do
      local d = (flr(act_lon * b.R / 400) + i) * 400 / b.R
      if (flr(d * b.R / 400) * 37) % 5 < 2 then
        local h = surf_h(b, 0, d)
        local x, y, s = surf_proj(d - act_lon, h, 30 + (i * 97) % 200)
        if x and s > 0.02 and s < 0.12 then rspr(CRATER, x, y, 0, s / 0.2) end
      end
    end
  end
end
function draw_streaks(v)
  if act_patm <= 0.002 or not v.va or v.va <= 30 or #streaks == 0 then return end
  local avx, avy = vel_mode(v)
  local lx, ly = avx * act_ex + avy * act_ey, avx * act_ux + avy * act_uy
  local sp = msqrt(lx * lx + ly * ly)
  local n = flr(min(STREAKS, 14 + sp * 0.06) * min(1, 0.35 + act_patm * 4))
  local move, len = 60 * sp / (sp + 400), 3 + 22 * sp / (sp + 600)
  local ux, uy = lx / sp, -ly / sp
  local W, H, R, m = GW + 40, GH + 40, STREAKR, 0
  local go = streak_u ~= gframe
  streak_u = gframe
  local mx, my, dx, dy = ux * move / W, uy * move / H, ux * len, uy * len
  for i = 1, n do
    local st = streaks[i]
    local z = st.z
    if go then st.x = (st.x - mx * z) % 1 st.y = (st.y - my * z) % 1 end
    local x, y = st.x * W - 20, st.y * H - 20
    if DARK and sky_ink(x, y) == 0 then line(x, y, x + dx * z, y + dy * z, 0)
    else R[m], R[m + 1], R[m + 2], R[m + 3] = x, y, x + dx * z, y + dy * z m += 4 end
  end
  if m > 0 then drawlist("line", R, m // 4, 4, 7) end
end
TRAIL_V, TRAIL_GAP, TRAIL_MAX = 2.4, 6, 36
TRAIL = {}           -- Puffs, oldest first: x, y on screen, age, r0, srb, thin (air thickness when made).
trail_acc, trail_i, trail_thin = 0, 0, 0
trail_due = false
function smoke_trail(v)
  if trail_o ~= v or gframe - (trail_u or 0) > 2 then TRAIL, trail_o, trail_due = {}, v, false end
  if trail_u ~= gframe then
    trail_u = gframe
    local vx, vy = vel_mode(v)
    local lx, ly = vx * act_ex + vy * act_ey, vx * act_ux + vy * act_uy
    local m = msqrt(lx * lx + ly * ly) * CF / CD / 30
    local k = m > 0.01 and TRAIL_V / (m + TRAIL_V) * CF / CD / 30 or 0
    local mx, my = -lx * k + 0.12, ly * k
    for p in all(TRAIL) do
      p.x += mx p.y += my p.age += 1
      if p.y > GH + 34 or p.y < -34 or p.x < -34 or p.x > GW + 34 or p.age > (p.srb and 150 or 60)
        or not p.lone and (p.age == 14 and p.i % 4 > 1 or p.age == 60 and p.i % 4 == 1) then del(TRAIL, p) end
    end
    trail_acc += m * TRAIL_V / (m + TRAIL_V)
    trail_thin = mid(0, ((v.va or 0) - 50) / 350, 1)
    local gap = TRAIL_GAP + 9 * trail_thin
    if trail_acc >= gap then
      trail_acc = trail_acc % gap
      trail_due = act_patm > 0.02 and (v.T or 0) > 0
    end
  end
  for p in all(TRAIL) do
    local a = p.age
    if p.srb then smoke_puff(p.x, p.y, min(34, p.r0 + 4 * msqrt(a)) * p.thin, max(p.lone or 1, a > 125 and 3 or a > 90 and 2 or 1))
    else smoke_puff(p.x, p.y, (p.r0 + 1.6 * msqrt(a)) * p.thin, a > 25 and 3 or 2) end
  end
end
function trail_puff(x, y, s, srb)
  trail_due = false
  if #TRAIL >= TRAIL_MAX then deli(TRAIL, 1) end
  add(TRAIL, {i = trail_i, x = x + rnd(8) - 4, y = y, age = 0, r0 = (srb and 6 or 4) + rnd(3), srb = srb, thin = (0.4 + 0.6 * min(1, act_patm * 4)) * (1 - 0.25 * trail_thin),
    lone = trail_thin > 0.25 and 2 or nil})
end
SHADOW_H, SHADOW_X, SHADOW_Z = 150, 0.9, 1.1
function craft_shadow(v, b)
  if v.kind ~= "ship" or v.dead or v.clamp or b.nosurf then return end
  local g = surf_h(b, act_lat, act_lon)
  if b.ocean then g = max(0, g) end
  local h = act_alt - g - (v.bot_m or 0)
  if h > SHADOW_H then return end
  local _, su = sun_local(v)
  if su < 0.1 then return end
  local a = v.hd - math.atan(v.y, v.x)
  local nx, ny = -msin(a), mcos(a)
  local function at(m)
    local up = max(0, h + (v.bot_m or 0) + ny * m)
    return surf_proj((nx * m + SHADOW_X * up) / b.R, g, SHADOW_Z * up)
  end
  local x0, y0, s0 = at(-(v.bot_m or 0))
  local x1, y1, s1 = at((v.len or 1) - (v.bot_m or 0))
  if not x0 or not x1 or x0 > GW then return end
  local w0, w1 = max(5, (v.hw_m or 1) * s0 * 0.8), max(4, (v.hw_m or 1) * s1 * 0.45)
  dither(flr(10 * (1 - h / SHADOW_H) + 0.5) / 16)
  if mabs(x1 - x0) < 24 then ovalfill((x0 + x1) / 2 - w0 - 3, (y0 + y1) / 2 - 2, (x0 + x1) / 2 + w0 + 3, (y0 + y1) / 2 + 2, 7)
  else polyfill({x0 - w0, y0 + 2, x0 + w0, y0 + 2, x1 + w1, y1 - 2, x1 - w1, y1 - 2}, 7) end
  dither()
end
function draw_flight_objects()
  local v = act
  local b = BODY[v.body]
  local c, sn = mcos(b.rang), msin(b.rang)
  draw_streaks(v)
  craft_shadow(v, b)
  for p in all(puffs) do
    p.age += 1
    if p.age > 110 or p.body ~= v.body then del(puffs, p)
    else
      puff_move(p)
      local dx, dy = p.qx * c - p.qy * sn - v.x, p.qx * sn + p.qy * c - v.y
      local x, y, s = cam_proj(dx * act_ex + dy * act_ey, dx * act_ux + dy * act_uy, 0)
      if x and x > -40 and x < 440 and y > -40 and y < 280 then
        local r = (1.8 + p.age * p.g) * s
        smoke_puff(x, y, r, p.age > 90 and 3 or p.age > 60 and 2 or 1)
      end
    end
  end
  smoke_trail(v)
  if v.kind == "ship" and not v.dead and (v.T or 0) > 0 and act_patm > 0.02 then
    local dl, foot = wrapa(v.hd - math.atan(v.y, v.x)), (v.bot_m or 1) * CF / CD + 8
    spr(GLARE, flr(SCX - msin(dl) * foot) - 28, flr(SCY + mcos(dl) * foot) - 20)
  end
  for o in all(loaded) do
    if o ~= v and not o.dead and o.body == v.body then
      local ex, ey = rel_local(o)
      local x, y, s = cam_proj(ex, ey, 0)
      if x and x > -100 and x < 500 then draw_vessel(o, x, y, s) end
    end
  end
  if not v.dead then
    local x, y, s = cam_proj(0, 0, 0)
    dbg.ship_s = s
    draw_vessel(v, x, y, s)
  end
  for q in all(SEPS) do
    local k = gframe - q.t
    if k > 4 or q.d.body ~= v.body then del(SEPS, q)
    else
      local ex, ey = rel_local(q.d)
      local a = q.d.hd - math.atan(v.y, v.x)
      if q.side then ex, ey = ex + mcos(a) * q.side * (q.d.hw_m or 1), ey + msin(a) * q.side * (q.d.hw_m or 1)
      else ex, ey = ex - msin(a) * q.d.top_m, ey + mcos(a) * q.d.top_m end
      local x, y, s = cam_proj(ex, ey, 0)
      if x then
        local R = (q.side and 4 or 7) + k * 2
        for i = 0, 7 do
          local c, sn = cos(i / 8 + 0.06), sin(i / 8 + 0.06)
          local r1 = i % 2 == 0 and R + 5 or R + 2
          line(x + c * R, y + sn * R, x + c * r1, y + sn * r1, sky_ink(x, y))
        end
        if k < 3 then circfill(x, y, R - 2, 0) end
        if not q.fx then q.fx = true emit("sparks", x, y, 6, {color = sky_ink(x, y)}) end
      end
    end
  end
  for bm in all(fx_booms) do
    if bm.body == v.body then
      local c, sn = mcos(b.rang), msin(b.rang)
      local dx, dy = bm.qx * c - bm.qy * sn - v.x, bm.qx * sn + bm.qy * c - v.y
      local x, y, s = cam_proj(dx * act_ex + dy * act_ey, dx * act_ux + dy * act_uy, 0)
      if x then
        local ink = sky_ink(x, y)
        ringed_draw(boom, x, y, flr(bm.age / 4) + 1, bm.s * 1.7 * max(0.4, s / 10), ink)
        if not bm.fx then bm.fx = true emit("explosion", x, y, 14, {color = ink}) emit("debris", x, y, 10, {speed = 4, color = ink}) flash(2) end
      end
    end
  end
end
