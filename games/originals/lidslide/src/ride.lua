-- Values per update (60 updates per second) in crow units. LIDS in meta.lua scales some of the values.
PH = {
  G = 0.10,
  DIVE = 4.0,
  GLIDE = 0.72,
  VMIN = 3.5, VMAX = 30,
  FRICTION = 0.9994,
  GOOD = 1.05,
  BAD = 0.88,
  GOOD_ANGLE = 0.5,                   -- radians between the flight and the slope for a good landing
  COYOTE = 6,                         -- updates after leaving the snow during which a press keeps the lid down
  TAIL = 240, TAIL_V = 1.25, TAIL_PUSH = 0.03,   -- tailwind: duration in updates, speed limit factor, push per update
}

C = {}
RUN = {}

function ride_reset(seed, lid)
  terrain_reset(seed)
  terrain_extend(9000)
  if D then D.d0 = 1 end
  local L = lid or LIDS[1]
  C = {x = 100, y = ground(100), vx = 8 * L.start, vy = 0, air = false, t_air = 0, ang = 0, tail = 0, lid = L,
       vmax = PH.VMAX * L.vmax, glide = PH.GLIDE * L.glide, dive = PH.DIVE * L.dive, bad = 1 - (1 - PH.BAD) * L.bad,
       tailt = PH.TAIL * L.tail}
  pose_reset()
  RUN = {frames = 0, accel = 0, good = 0, bad = 0, neutral = 0, streak = 0, best_streak = 0, streaks = {}, falls = 0,
         speed_sum = 0, wire = 0, wires = 0, airtime = 0, landings = 0, roofs = 0, chasms = 0, jumps = 0, tails = 0,
         best_air = 0, villages = 0, bad_before2 = 0, dzoom = 0, ddzoom = 0, jerks = 0, badsec = {}, row_min = 999, row_max = -999}
end

function speed() return hypot(C.vx, C.vy) end

local function streak_end()
  if RUN.streak > 0 then RUN.streaks[#RUN.streaks + 1] = RUN.streak end
  RUN.streak = 0
end

local function land()
  local m = ground_slope(C.x)
  local l = hypot(1, m)
  local tx, ty = 1 / l, m / l
  local v = C.vx * tx + C.vy * ty
  local diff = math.abs(math.atan(C.vy / math.max(0.01, C.vx)) - math.atan(m))
  if C.t_air > 8 then
    RUN.landings += 1
    if C.t_air > RUN.best_air then RUN.best_air = C.t_air end
    if m > 0.1 and diff < PH.GOOD_ANGLE then
      v *= PH.GOOD RUN.good += 1 RUN.streak += 1
      if on_roof(C.x) then RUN.roofs += 1 end
      if RUN.streak > RUN.best_streak then RUN.best_streak = RUN.streak end
      if RUN.streak % 3 == 0 then C.tail = C.tailt RUN.tails += 1 sfx("powerup") end
      sfx{wave = "tri", freq = 392 * 2 ^ (math.min(RUN.streak, 12) / 12), ms = 90, vol = 0.3, release = 60}
      fx_good(C.x, C.y)
    elseif m < -0.05 then
      v *= C.bad RUN.bad += 1
      RUN.badsec[#RUN.badsec + 1] = section_kind(C.x)
      if RUN.villages < 2 then RUN.bad_before2 += 1 end
      streak_end() shake(2, 6)
      sfx{wave = "noise", freq = 140, ms = 110, vol = 0.35}
    else
      RUN.neutral += 1
      sfx{wave = "tri", freq = 196, ms = 60, vol = 0.2}
    end
  end
  v = math.max(PH.VMIN, v)
  C.vx, C.vy = v * tx, v * ty
  C.air, C.t_air = false, 0
end

function wire_y(w, x)
  local u = (x - w[1]) / (w[3] - w[1])
  return w[2] + (w[4] - w[2]) * u + w[5] * (w[3] - w[1]) * 4 * u * (1 - u)
end

function ride_step(press)
  local v0 = speed()
  local g = PH.G * (press and C.dive or 1)
  local vmax = C.tail > 0 and C.vmax * PH.TAIL_V or C.vmax
  if C.tail > 0 then C.tail -= 1 end
  if C.wire then
    local w = WIRES[C.wire]
    local m = (wire_y(w, C.x + 1) - wire_y(w, C.x - 1)) / 2
    local l = hypot(1, m)
    local v = math.min(vmax, speed() + g * m / l + 0.02)
    C.vx, C.vy = v / l, v * m / l
    C.x += C.vx
    C.y = wire_y(w, C.x)
    RUN.wire += 1
    if C.x >= w[3] then C.wire, C.air, C.t_air = nil, true, 9 end
  elseif not C.air then
    local m = ground_slope(C.x)
    local l = hypot(1, m)
    local v = speed() * PH.FRICTION + g * m / l
    if C.tail > 0 then v += PH.TAIL_PUSH end
    v = math.min(vmax, math.max(PH.VMIN, v))
    C.vx, C.vy = v / l, v * m / l
    local nx, ny = C.x + C.vx, C.y + C.vy
    -- A held button keeps the heavy lid on the snow over a crest. Only a gap or a kicker's lip throws the lid off.
    local c = chasm_at(nx)
    if c or (not press and ground(nx) - ny > g * 0.5 + 0.05) then
      C.air, C.t_air, C.x, C.y = true, 0, nx, ny
      if c then C.over = c end
    else
      C.x, C.y = nx, ground(nx)
      local m2 = ground_slope(C.x) local l2 = hypot(1, m2)
      C.vx, C.vy = v / l2, v * m2 / l2
    end
  else
    C.t_air += 1
    if not press and C.vy > 0 then g = PH.G * C.glide end
    C.vy += g
    if C.tail > 0 then C.vx = math.min(vmax, C.vx + PH.TAIL_PUSH * 0.5) end
    C.vx *= 0.9998
    local px, py = C.x, C.y
    C.x += C.vx C.y += C.vy
    for i = #WIRES, 1, -1 do
      local w = WIRES[i]
      if C.x > w[1] and C.x < w[3] and C.vy > 0 and py <= wire_y(w, px) and C.y >= wire_y(w, C.x) then
        C.wire, C.y, C.air = i, wire_y(w, C.x), false
        RUN.wires += 1
        sfx{wave = "saw", freq = 880, slide = 200, ms = 160, vol = 0.18}
        break
      end
      if w[3] < C.x - 3000 then break end
    end
    if not C.wire then
      local ch = chasm_at(C.x)
      if ch then
        C.over = ch
        if C.y > ground(ch[2]) + ch[3] then
          RUN.falls += 1 streak_end()
          RUN.badsec[#RUN.badsec + 1] = "fall:" .. section_kind(C.x)
          C.x = ch[2] + 30 C.y = ground(C.x) C.vx = math.max(PH.VMIN, C.vx * 0.5) C.vy = 0 C.air = false C.t_air = 0
          C.over = nil
          sfx{wave = "noise", freq = 90, slide = -60, ms = 300, vol = 0.4} shake(3, 10)
        end
      elseif C.over and px <= C.over[2] and C.y > ground(C.over[2]) + (C.over[4] == "gap" and 45 or 10) then
        RUN.falls += 1 streak_end()
        RUN.badsec[#RUN.badsec + 1] = "fall:" .. section_kind(C.x)
        C.y = ground(C.x) C.vx = math.max(PH.VMIN, C.vx * 0.5) C.vy = 0 C.air = false C.t_air = 0 C.over = nil
        sfx{wave = "noise", freq = 90, slide = -60, ms = 300, vol = 0.4} shake(3, 10)
      elseif C.y >= ground(C.x) then
        if C.over then
          if C.over[4] == "river" then RUN.chasms += 1 end
          if C.over[4] == "jump" then RUN.jumps += 1 end
          C.over = nil
        end
        C.y = ground(C.x)
        land()
      end
    end
  end
  if C.air then RUN.airtime += 1 end
  local v1 = speed()
  if v1 > v0 + 1e-4 then RUN.accel += 1 end
  RUN.frames += 1
  RUN.speed_sum += v1
end

-- DELAY: reaction delay of the bot in updates, per accuracy level. Levels 2 to 4 also hold the wrong input at times (SLIP).
local BOTD = {DELAY = {4, 7, 11, 15}, SLIP = {0, 0.004, 0.012, 0.025}, queue = {}, slip_t = 0, slip_v = false, cache = false, t = 0}
function predict_good()
  local x, y, vx, vy = C.x, C.y, C.vx, C.vy
  local over = false
  for _ = 1, 300 do
    vy += PH.G * (vy > 0 and C.glide or 1) * 3 vx *= 0.9994
    x += vx * 3 y += vy * 3
    local ch = chasm_at(x)
    if ch then
      over = over or ch[4] ~= "gap"
      if y > ground(ch[2]) + ch[3] then return "fall" end
    elseif y >= ground(x) then
      local m = ground_slope(x)
      return (m > 0.1 and math.abs(math.atan(vy / math.max(0.01, vx)) - math.atan(m)) < PH.GOOD_ANGLE) and "good" or (over and "fall" or "bad")
    end
  end
  return "bad"
end
function bot_press(acc)
  local want
  if C.wire then want = false
  elseif not C.air then want = ground_slope(C.x) > 0.02 and not chasm_at(C.x + C.vx * 20)
  else
    BOTD.t += 1
    if BOTD.t % 3 == 0 or C.t_air < 2 then BOTD.cache = predict_good() == "bad" end
    want = BOTD.cache
  end
  if BOTD.slip_t > 0 then BOTD.slip_t -= 1 want = BOTD.slip_v
  elseif rnd(1) < BOTD.SLIP[acc] then BOTD.slip_t, BOTD.slip_v = 8 + rndi(12), not want end
  local q = BOTD.queue
  q[#q + 1] = want
  while #q > BOTD.DELAY[acc] + 1 do table.remove(q, 1) end
  if #q > BOTD.DELAY[acc] then return table.remove(q, 1) end
  return false
end

CAM = {lz = math.log(0.45), vz = 0, x = 0, vx = 0, y = 0, vy = 0, last = nil, dl = 0}
local Z_NEAR, Z_FAR = 0.46, 0.13
local function spring(p, v, target, k)
  local a = (target - p) * k * k - v * 2 * k
  return p + v + a, v + a
end
function camera_update(snap)
  local gnow = ground(C.x)
  local alt = math.max(0, gnow - C.y)
  local v = speed()
  local zt = Z_NEAR * 14 / (14 + math.max(0, v - 6) * 1.1)
  zt = math.min(zt, 150 / (alt + 120))
  zt = mid(Z_FAR, zt, Z_NEAR)
  local cs = math.exp(CAM.lz)
  local gm = 0
  for i = 0, 4 do gm += ground(C.x + (i * 160 - 120) / cs) end
  gm /= 5
  if snap then CAM.lz, CAM.x, CAM.y, CAM.vz, CAM.vx, CAM.vy = math.log(zt), C.x, gm, 0, 0, 0 end
  CAM.lz, CAM.vz = spring(CAM.lz, CAM.vz, math.log(zt), 0.035)
  s = math.exp(CAM.lz)
  CAM.x, CAM.vx = spring(CAM.x, CAM.vx, C.x + 30 / s + C.vx * 8, 0.09)
  local yt = math.min(gm - 76 / s, C.y + 84 / s)
  CAM.y, CAM.vy = spring(CAM.y, CAM.vy, yt, 0.06)
  local lo, hi = C.y - 95 / s, C.y + 84 / s
  CAM.y = mid(lo, CAM.y, hi)
  camx, camy = CAM.x, CAM.y
  local row = (C.y - CAM.y) * s + 120
  if row < RUN.row_min then RUN.row_min = row end
  if row > RUN.row_max then RUN.row_max = row end
  if CAM.last and not snap then
    local d = CAM.lz - CAM.last
    RUN.dzoom = math.max(RUN.dzoom, math.abs(d))
    RUN.ddzoom = math.max(RUN.ddzoom, math.abs(d - CAM.dl))
    CAM.dl = d
  end
  CAM.last = CAM.lz
end
