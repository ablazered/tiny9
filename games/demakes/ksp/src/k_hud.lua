
HUD_ROWS = 130
HUDS = {clock = {0, 0, 1, 1, 128, 22}, stage = {0, 25, 0, 112, 138, 101}, ball = {141, 0, 171, 162, 59, 59}, face = {204, 0, 339, 186, 60, 41}}
function strip_open()
  if GC.made ~= GH then
    sheet(3, GW, 2 * GH + HUD_ROWS) sheet(0)
    GC.made, GC.key, GC.job, GC.at = GH, nil, nil, 0
    for _, S in pairs(HUDS) do S.f = nil end
  end
end
function hud_part(S, f, a, b, c, d, e, g, h, i)
  strip_open()
  local sx, sy = S[1], 2 * GH + S[2]
  sx += (S[3] - CAMOX - sx) % 4 sy += (S[4] - CAMOY - sy) % 4
  if S.f ~= f or S.a ~= a or S.b ~= b or S.c ~= c or S.d ~= d or S.e ~= e or S.g ~= g or S.h ~= h or S.i ~= i then
    S.f, S.a, S.b, S.c, S.d, S.e, S.g, S.h, S.i = f, a, b, c, d, e, g, h, i
    local ox, oy = CAMOX, CAMOY
    sheet(3) sheetop("fill", sx, sy, S[5], S[6], 0) sheet(0)
    target(3) move_to(sx - S[3], sy - S[4])
    f(a, b, c, d, e, g, h, i)
    target() move_to(-ox, -oy)
  end
  sheet(3) sspr(sx, sy, S[5], S[6], S[3], S[4]) sheet(0)
end
function digits_box(x, y, n, val)
  local s = string.format("%0" .. n .. "d", flr(val))
  if #s > n then s = sub(s, #s - n + 1) end
  for i = 1, n do
    local cx = x + (i - 1) * 11
    rectfill(cx, y, cx + 9, y + 13, 7)
    print(sub(s, i, i), cx + 2, y + 2, 0)
  end
end
function warn_on() return flight_t % 30 < 20 end
ALT_SET = nil
function alt_agl(v)
  if BODY[v.body].nosurf then return nil end
  local _, alt = vgeo(v)
  return max(0, alt - max(BODY[v.body].ocean and 0 or -1e9, vground(v)) - (v.kind == "ship" and not v.landed and v.bot_m or 0))
end
function alt_is_agl(v)
  local b = BODY[v.body]
  ALT_SET = ALT_SET or dget(21)
  if b.nosurf or ALT_SET == 1 then return false end
  if ALT_SET == 2 then return true end
  if b.atm then return false end
  if v.landed then ALT_AUTO = true return true end
  local h = alt_agl(v)
  if h > 6000 then ALT_AUTO = false elseif h < 5000 and v.vx * v.x + v.vy * v.y < 0 then ALT_AUTO = true end
  return ALT_AUTO
end
ALT_NAMES = {[0] = "Altitude: automatic", "Altitude: sea level", "Altitude: ground"}
function alt_switch()
  ALT_SET = ((ALT_SET or dget(21)) + 1) % 3
  dset(21, ALT_SET)
  fnote(ALT_NAMES[ALT_SET]) sfx("select")
end
function draw_altimeter()
  local v = act
  local b = BODY[v.body]
  local _, alt = vgeo(v)
  local agl = alt_is_agl(v)
  if agl then alt = v.landed and 0 or alt_agl(v) end
  local val, unit = alt, "m"
  if alt >= 1e6 then val, unit = alt / 1000, "k" end
  if val >= 1e6 then val, unit = val / 1000, "M" end
  box(138, 1, 262, 30)
  digits_box(142, 4, 6, max(0, val))
  rectfill(210, 4, 219, 17, 0) rect(210, 4, 219, 17, 7) print(unit, 213, 6, 7)
  local svx, svy = vel_mode(v)
  local r = msqrt(v.x * v.x + v.y * v.y)
  local vs = (v.vx * v.x + v.vy * v.y) / r
  circ(242, 15, 12, 7)
  local a = 0.5 - mid(-1, vs / 300, 1) * 0.4
  line(242, 15, 242 + cos(a) * 10, 15 + sin(a) * 10, 7)
  pset(242, 15, 7)
  local _, h0 = vgeo(v)
  local pa = pressure(b, h0)
  print(agl and "AGL" or "ASL", 202, 21, 7)
  rect(142, 21, 198, 27, 7)
  if pa > 0 then rectfill(143, 22, 143 + flr(54 * min(1, pa / max(1, b.p0 or 1) ^ 0.25)), 26, 7) end
  if not b.nosurf and h0 < low_alt(b) * 2 then local la, lo = track_pos(v) local s = biome(b, lo, 0, la) box(138, 30, 262, 40) print(s, MID_X, 31, 7, "center") end
end
function draw_clock() hud_part(HUDS.clock, clock_pic, flr(ut - (act.met0 or ut)), wi, pw) end
function clock_pic(met, wi, pw)
  box(1, 1, 128, 22)
  local s = "T+ " .. fclock(met)
  if #s > 20 then s = "T+" .. string.gsub(fclock(met), ",", "") end
  print(s, 4, 3, 7)
  local n = wi > 1 and wi or pw
  for i = 1, 8 do
    local x = 4 + (i - 1) * 9
    if (wi > 1 and i <= wi - 1) or (wi == 1 and pw > 1 and i <= pw - 1) then trifill(x, 13, x, 19, x + 6, 16, 7) else tri(x, 13, x, 19, x + 6, 16, 7) end
  end
  local w = wi > 1 and (WARP[wi] .. "x") or (pw > 1 and (pw .. "x phys") or "1x")
  print(w, 80, 12, 7)
end
function navball_marker(cx, cy, R, ang, kind)
  local d = wrapa(ang)
  if mabs(d) > PI / 2 then return end
  local x, y = cx, cy - msin(d) * R * 0.95
  if kind == "pro" then circ(x, y, 4, 0) circ(x, y, 3, 7) pset(x, y, 7) line(x, y - 4, x, y - 7, 7) line(x - 4, y, x - 7, y, 7) line(x + 4, y, x + 7, y, 7)
  elseif kind == "retro" then circ(x, y, 4, 7) line(x - 2, y - 2, x + 2, y + 2, 7) line(x - 2, y + 2, x + 2, y - 2, 7) line(x, y + 4, x, y + 7, 7) line(x - 5, y - 3, x - 7, y - 5, 7) line(x + 5, y - 3, x + 7, y - 5, 7)
  elseif kind == "node" then rectfill(x - 4, y - 4, x + 4, y + 4, 0) rect(x - 4, y - 4, x + 4, y + 4, 7) rect(x - 2, y - 2, x + 2, y + 2, 7)
  elseif kind == "rad" then circ(x, y, 4, 7) pset(x - 1, y, 7) pset(x + 1, y, 7) pset(x, y - 1, 7) pset(x, y + 1, 7) end
end
function ball_at() if COMPACT then return GW - 46, GH - 28, 20 end return 200, 191, 26 end
function ball_pic(hy, ...)
  local cx, cy, R = ball_at()
  circfill(cx, cy, R + 3, 0)
  local function on_ball(y0, y1) clip(cx - R - CAMOX, y0 - CAMOY, 2 * R + 1, y1 - y0 + 1) end
  local gy = mid(cy - R, hy, cy + R + 1)
  if gy <= cy + R then
    on_ball(gy, cy + R)
    fillp(0x0F0F) circfill(cx, cy, R, 7) fillp()
  end
  on_ball(cy - R, cy + R)
  line(cx - R, hy, cx + R, hy, 7) line(cx - R, hy - 1, cx + R, hy - 1, 7)
  for i = 1, 4 do
    local yy = select(i, ...)
    if yy then rectfill(cx - 9, yy - 1, cx + 9, yy + 1, 0) line(cx - 8, yy, cx + 8, yy, 7) end
  end
  clip()
  circ(cx, cy, R, 7) circ(cx, cy, R + 2, 7)
end
function draw_navball()
  local v = act
  local cx, cy, R = ball_at()
  local up = math.atan(v.y, v.x)
  local dl = wrapa(v.hd - up)
  local east = msin(dl) >= 0
  local pitch = PI / 2 - mabs(dl)
  local S = HUDS.ball
  S[3], S[4], S[5], S[6] = cx - R - 3, cy - R - 3, 2 * R + 7, 2 * R + 7
  local function row(k)
    local p = pitch - k * PI / 6
    return mabs(p) < PI / 2 and flr(cy + msin(p) * R) or nil
  end
  hud_part(S, ball_pic, flr(cy + msin(pitch) * R), row(-2), row(-1), row(1), row(2))
  local vx, vy = vel_mode(v)
  local sp = msqrt(vx * vx + vy * vy)
  if sp > 0.5 then
    local va = math.atan(vy, vx)
    local rel = wrapa(va - v.hd)
    local sg = east and 1 or -1
    navball_marker(cx, cy, R, rel * sg, "pro")
    navball_marker(cx, cy, R, wrapa(rel + PI) * sg, "retro")
  end
  if v.nodev then navball_marker(cx, cy, R, wrapa(math.atan(v.nodev[2], v.nodev[1]) - v.hd) * (east and 1 or -1), "node") end
  line(cx - 12, cy, cx - 5, cy, 0) line(cx - 5, cy, cx - 2, cy + 3, 0) line(cx - 2, cy + 3, cx, cy, 0) line(cx, cy, cx + 2, cy + 3, 0) line(cx + 2, cy + 3, cx + 5, cy, 0) line(cx + 5, cy, cx + 12, cy, 0)
  line(cx - 12, cy - 1, cx - 5, cy - 1, 7) line(cx - 5, cy - 1, cx - 2, cy + 2, 7) line(cx - 2, cy + 2, cx, cy - 1, 7) line(cx, cy - 1, cx + 2, cy + 2, 7) line(cx + 2, cy + 2, cx + 5, cy - 1, 7) line(cx + 5, cy - 1, cx + 12, cy - 1, 7)
  local sx, sy, ax, ay, hx, hy2 = 168, 144, 130, 166, 176, 217
  if COMPACT then sx, sy, ax, ay, hx, hy2 = cx - R - 91, cy - 26, cx - R - 91, cy - 1, cx - R - 91, cy + 14 end
  box(sx, sy, sx + 64, sy + 21)
  local mode = surface_mode(v) and "Surface" or "Orbit"
  local mx = sx + 32
  print(mode, mx, sy + 2, 7, "center")
  local s = fmt1(sp) .. "m/s"
  print(s, mx, sy + 10, 7, "center")
  local hdg = east and 90 or 270
  if mabs(dl) < 0.01 then hdg = 90 end
  box(hx - 1, hy2, hx + 50, hy2 + 10)
  print("HDG " .. hdg .. "°", hx + 2, hy2 + 1, 7)
  local gy0, gh = COMPACT and cy - R or 180, COMPACT and 2 * R or 36
  local function gauge(x, f, label)
    box(x, gy0, x + 14, gy0 + gh)
    rect(x + 4, gy0 + 3, x + 10, gy0 + gh - 10, 7)
    local h = flr((gh - 14) * mid(0, f, 1))
    if h > 0 then rectfill(x + 5, gy0 + gh - 10 - h, x + 9, gy0 + gh - 11, 7) end
    print(label, x + 8, gy0 + gh - 8, 7, "center")
  end
  gauge(cx - R - (COMPACT and 22 or 22), v.thr, "T")
  gauge(cx + R + (COMPACT and 6 or 8), (v.acc or 0) / G0 / 8, "G")
  local sasl = {"STAB", "PRO", "RETRO", "NODE"}
  local bw = 22
  box(ax, ay, ax + bw, ay + 10)
  if v.sas > 0 then rectfill(ax + 1, ay + 1, ax + bw - 1, ay + 9, 7) print("SAS", ax + 3, ay + 1, 0) else print("SAS", ax + 3, ay + 1, 7) end
  local mx2, my2 = COMPACT and ax + 24 or 118, COMPACT and ay or 178
  if v.sas > 0 then box(mx2, my2, mx2 + 34, my2 + 10) print(sasl[v.sas], mx2 + 18, my2 + 1, 7, "center") end
  local bx2, by2 = COMPACT and sx + 30 or 228, COMPACT and sy - 38 or 166
  if v.brake then box(bx2, by2, bx2 + 34, by2 + 10) rectfill(bx2 + 1, by2 + 1, bx2 + 33, by2 + 9, 7) print("BRAKE", bx2 + 3, by2 + 1, 0) end
  if (v.heat or 0) > 1.2 then
    if v.brake then bx2 += 36 end
    box(bx2, by2, bx2 + 28, by2 + 10)
    if warn_on() then rectfill(bx2 + 1, by2 + 1, bx2 + 27, by2 + 9, 7) print("HEAT", bx2 + 3, by2 + 1, 0) end
  end
end
function draw_node_box()
  local v = act
  if v.nodev then
    local bt = burn_time(v, v.nodev[3])
    box(260, 172, 338, 204) print("ΔV " .. fmt1(v.nodev[3]) .. "m/s", 263, 174, 7)
    print("Burn: " .. (bt and fdur(bt) or "N/A"), 263, 184, 7)
    print("T" .. (v.node.t > ut and "-" or "+") .. fdur(v.node.t - ut), 263, 194, 7)
  end
end
HUD_BURN = {}
function draw_staging()
  local v = act
  if v.kind ~= "ship" then return end
  local key = v.stg * 1000 + v.nst * 10 + #v.stack
  if v.hud_ik ~= key then
    v.hud_ik, v.hud_ic = key, {}
    for s = v.stg, min(v.nst, v.stg + 3) do
      local icons = {}
      each_node(v.stack, function(nd) if nd.stage == s and #icons < 4 then add(icons, PART[nd.p]) end end)
      add(v.hud_ic, icons)
    end
  end
  local lf, lfmax, sf, sfmax = 0, 0, 0, 0
  local L, burn = vparts(v), HUD_BURN
  local N, K = L.n, L.k
  for k in pairs(burn) do burn[k] = nil end
  for i = 1, #L.eng do
    local nd, k = N[L.eng[i]], K[L.eng[i]]
    if nd.on then
      local p = PART[nd.p]
      if p.k == "eng" then burn[nd.pool] = true else sf += nd.fuel * k sfmax += p.fuel * k end
    end
  end
  for i = 1, #L.tank do
    local nd, k = N[L.tank[i]], K[L.tank[i]]
    if burn[nd.pool] then lf += nd.fuel * k lfmax += PART[nd.p].fuel * k end
  end
  -- Fuel bar lengths in px. -1 means no bar.
  local lw, sw = lfmax > 0 and flr(38 * lf / lfmax) or -1, sfmax > 0 and flr(38 * sf / sfmax) or -1
  local lo, so = lf > lfmax * 0.15 or warn_on(), sf > sfmax * 0.15 or warn_on()
  if COMPACT then stage_pic(v, v.hud_ic, lw, lo, sw, so) else hud_part(HUDS.stage, stage_pic, v, v.hud_ic, lw, lo, sw, so) end
end
function stage_pic(v, ic, lw, lo, sw, so)
  local cur = max(0, v.nst - v.stg + 1)
  box(1, 182, 54, 210)
  print("STAGE", 6, 184, 7)
  digits_box(8, 194, 3, cur)
  local y = 174
  local ns = COMPACT and -1 or 3
  for s = v.stg, min(v.nst, v.stg + ns) do
    local icons = ic[s - v.stg + 1] or {}
    rectfill(0, y - 13, 15 + #icons * 12, y + 1, 0)
    rectfill(1, y - 12, 14, y, 0) rect(1, y - 12, 14, y, 7)
    print(v.nst - s, 5, y - 10, 7)
    for i, p in ipairs(icons) do
      local ic = SICON[p.k]
      if ic then spr(ic, 18 + (i - 1) * 11, y - 10) end
    end
    y -= 15
  end
  local function bar(label, w, on, yy)
    rectfill(56, yy - 1, 136, yy + 8, 0)
    if on then print(label, 58, yy, 7) end
    rect(94, yy + 1, 134, yy + 7, 7)
    rectfill(95, yy + 2, 95 + w, yy + 6, 7)
  end
  local fx, fy = COMPACT and (GW - 46 - 20 - 91) - 72 or 0, COMPACT and (GH - 28 - 26 - 25) - DY - 194 or 0
  local ox, oy = CAMOX, CAMOY
  move_to(fx - ox, fy - oy)
  if lw >= 0 then bar("LF+OX", lw, lo, 194) end
  if sw >= 0 then bar("Solid", sw, so, 204) end
  move_to(-ox, -oy)
end
function draw_portrait()
  local v = act
  local outside = v.kind == "kerbal"
  local name, n = outside and v.name or v.crew[1], #v.crew
  if not name then return end
  local eyes, mouth, quake = face_mood(v, face_kind(name))
  local gx, gy = face_gaze(face_kind(name), eyes)
  hud_part(HUDS.face, crew_pic, name, outside, n, eyes, mouth, gx * 8 + gy, quake and flight_t // 2 % 2 or 0, face_sky_key())
end
function crew_pic(name, outside, n, eyes, mouth, gaze, dx)
  local gx = flr((gaze + 4) / 8)
  draw_crew_box(339, 186, name, outside, not outside and n > 1 and n - 1 or nil, eyes, mouth, gx, gaze - gx * 8, dx)
end
function draw_flight_hud()
  local v = act
  if v.kind == "ship" and v.stg <= v.nst and warn_on() then
    local _, alt = vgeo(v)
    local want = v.clamp
    local nxt = false
    each_node(v.stack, function(nd) if nd.stage == v.stg and (PART[nd.p].k == "chute" or PART[nd.p].k == "rchute") then nxt = true end end)
    if nxt and not v.landed and (v.vx * v.x + v.vy * v.y) < 0 and BODY[v.body].atm and alt < BODY[v.body].atm * 0.4 then want = true end
    if want then
      local bx, by = SCX + 36, SCY - 30
      box(bx, by, bx + 22, by + 16) print("Ⓐ", bx + 8, by + 4, 7)
      trifill(bx, by + 5, bx, by + 11, bx - 6, by + 8, 7)
    end
  end
  draw_clock()
  move_to(DX // 2, 0) draw_altimeter() move_to(0, 0)
  local ball = mapview == 0 or (v.T or 0) > 0
  move_to(COMPACT and 0 or DX / 2, COMPACT and 0 or DY)
  if ball then draw_navball() end
  if COMPACT then move_to(GW - 340, 26 - 172) end
  if mapview == 0 or not ball then draw_node_box() end
  if mapview == 0 and not COMPACT then move_to(DX, DY) draw_portrait() end
  move_to(0, DY)
  draw_staging()
  move_to(0, 0)
  if fmsg_t > 0 then
    local w = text_width(fmsg) + 8
    box(GW // 2 - w / 2, 43, GW // 2 + w / 2, 55)
    print(fmsg, GW // 2, 45, 7, "center")
  end
  if gmode ~= 3 then
    local x = GW - max(70, 18 + 6 * max(gmode == 1 and #fmoney(funds) or 0, #fmt1(sci)))
    box(x, 1, GW - 2, 22)
    if gmode == 1 then icon(ICON_F, x + 3, 3) print(fmoney(funds), x + 13, 3, 7) end
    icon(ICON_S, x + 3, 12) print(fmt1(sci), x + 13, 12, 7)
  end
  if #act.data > 0 then local s = "Data: " .. #act.data box(1, 24, 8 + text_width(s), 35) print(s, 5, 26, 7) end
end
