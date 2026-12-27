local BODY_PTS = {
  20, -17.6, 20, -17.6,
  16.5, -20.4, 13.4, -22.2,
  10, -24.2, 6.4, -24.4, 3.4, -22.2,
  1, -20, -5, -18.6, -10, -17.2,
  -21.6, -15.6, -21.6, -15.6,
  -21.2, -11.6, -21.2, -11.6,
  -10.6, -10.8, -4, -7, 3, -6.6,
  8.4, -9.4, 11.4, -13, 13.6, -15.6,
  15.4, -16.6, 15.4, -16.6,
}
local BODY_S = {20, -17, 12, -23, 4, -22.5, -8, -18, -21, -14.5, -10, -10, 0, -7, 9, -10, 14, -15.5}
local MANTLE = {2.5, -21.6, -5, -18.6, -10, -17.2, -14, -16.6, -10.6, -11.4, -4, -7.6, 3, -7.2, 8.2, -9.8, 10, -12.6, 7.4, -17}

-- Wing frame: u runs from the shoulder (0) to the tip (1), v across the wing (negative: leading edge).
local function wing_template(prim)
  local t = {{0, -0.10, 0}, {0.25, -0.16, 0}, {0.55, -0.15, 0}, {0.8, -0.10, 0}, {1.0, -0.04, 0}}
  for i = 1, prim do
    local f = (i - 1) / prim
    local u_tip = 1.0 - f * 0.42
    local u_notch = u_tip - 0.42 / prim * 0.55
    t[#t + 1] = {u_tip, 0.02 + f * 0.30, 0}
    t[#t + 1] = {u_notch, 0.02 + f * 0.30 + 0.06, 1}          -- A third value of 1 marks a point that the notch depth pulls into the wing.
  end
  t[#t + 1] = {0.5, 0.34, 0} t[#t + 1] = {0.3, 0.30, 0} t[#t + 1] = {0.12, 0.22, 0}
  return t
end
local SHOULDER = {-0.5, -18.6}
local WT = {[1] = wing_template(0), [2] = wing_template(3), [3] = wing_template(6)}

local FOLD_A, OPEN_A = math.pi - 0.12, 2 * math.pi - 2.25
local function wing_shape(tmpl, open, flap, far, out)
  local a = FOLD_A + (OPEN_A - FOLD_A) * open + flap * open
  if far then a += 0.95 * open end
  local len = (22 + 12 * open) * (far and 0.9 or 1)
  local wid = 26 * (0.4 + 0.6 * open)
  local ca, sa = math.cos(a), math.sin(a)
  local notch = 0.16 * open
  local n = 0
  for _, p in ipairs(tmpl) do
    local u, v = p[1] - p[3] * notch, p[2] - p[3] * notch * 0.2
    local du, dv = u * len, v * wid
    out[n] = SHOULDER[1] + du * ca - dv * sa
    out[n + 1] = SHOULDER[2] + du * sa + dv * ca
    n += 2
  end
end

local BODY3 = f32(spline(BODY_PTS, 2))
local BODY2 = f32(BODY_PTS)
local BODY1 = f32(BODY_S)
local MANT = f32(spline(MANTLE, 2))
local function buf(n) return array(n, "f32") end
local CW = {}
for l = 1, 3 do
  CW[l] = {near = buf(2 * #WT[l]), far = buf(2 * #WT[l]), onear = buf(2 * #WT[l]), ofar = buf(2 * #WT[l])}
end
local O_BODY3, O_BODY2, O_BODY1, O_MANT = buf(#BODY3), buf(#BODY2), buf(#BODY1), buf(#MANT)
local LEGS = {f32({-2.4, -7.6, -0.8, -7.6, -1.6, 0.2, -3.2, 0.2}), f32({1.8, -7.8, 3.4, -7.8, 3.2, 0.2, 1.6, 0.2})}
local O_LEGS = {buf(8), buf(8)}
local RING1 = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}}
local RING_S = {{2, 0}, {-2, 0}, {0, 2}, {0, -1}}
local RING2 = {{2, 0}, {-2, 0}, {0, 2}, {0, -2}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}}
local function fill_ring(q, r, c)   -- sprite_outline outlines only sprites, so a polygon outline is drawn with offset fills.
  for _, o in ipairs(r) do camera(o[1], o[2]) polyfill(q, c) end
  camera()
end

local LID_LOOK = {["Mayo lid"] = {1}, ["Bottle cap"] = {0.7}, ["Tin lid"] = {1.15}, ["Pot lid"] = {1.2, knob = true},
                  ["Cookie tin lid"] = {1.35}, ["Gold lid"] = {1, gold = true}}
local LT = {}
for i = 0, 19 do
  local a = i / 20 * TAU
  LT[#LT + 1] = 0.5 + math.cos(a) * 12.5
  LT[#LT + 1] = -0.3 + math.sin(a) * 2
end
local LB = {-12, -0.3, 13, -0.3, 13, 1.2, 12, 1.9, -11, 1.9, -12, 1.2}
local LBAND, LTOP, O_LBAND, O_LTOP = f32(LB), f32(LT), buf(#LB), buf(#LT)
local KNOB, O_KNOB = f32({7.5, -0.3, 11.5, -0.3, 12, -3.3, 7, -3.3}), buf(8)
local P_GRAY = 0x5F5F                  -- Fill pattern with a quarter of the pixels inked. A 1 bit in fillp leaves the pixel unchanged.

WEARS = {"Scarf", "Knitted hat", "Goggles", "Backpack"}
WEAR = 0
local HAT = f32({1.6, -21.6, 2.4, -26.4, 5.8, -29.6, 10.2, -29.2, 13.2, -25.6, 12.6, -22.6, 7, -24.4, 2.8, -21.2})
local HAT_RIB = f32({2.4, -23.6, 12.8, -24.6})
local PACK = f32({-12.6, -18.6, -1.6, -21.8, 0.2, -14.4, -11, -12.6})
local PACK_V = f32({-12.6, -18.6, -6, -15.6, -1.6, -21.8})
local NECK = f32({1.4, -22.4, 13.4, -18.2, 13, -14, 0.4, -17.2})
local SCARF, O_SCARF = buf(20), buf(20)
local O_HAT, O_RIB, O_PACK, O_PV, O_NECK = buf(16), buf(4), buf(8), buf(6), buf(8)
local P1, P2 = buf(2), buf(2)
local function at(px, py, t, k, x, y) P1[0] = px P1[1] = py xform(P1, 1, t, k, x, y, P2) return P2[0], P2[1] end
local function draw_wear(l, t, k, x, y, v)
  if WEAR == 0 then return end
  if WEAR == 1 then
    local len, ph = 10 + math.min(22, v * 1.4), T * (0.12 + v * 0.02)
    if l < 3 then
      local ex, ey = -len, math.sin(ph + 5.2) * 2.4 + 1.8
      local ax, ay = at(1.6, -19.2, t, k, x, y)
      local bx, by = at(1.6 + ex, -19.2 + ey, t, k, x, y)
      line(ax, ay, bx, by, 0)
      if l == 2 then line(ax, ay + 1, bx, by + 1, 0) end
      return
    end
    for i = 0, 4 do
      local u = i / 4
      local wy = math.sin(ph + i * 1.3) * 2.4 * u
      SCARF[2 * i] = 1.6 - u * len SCARF[2 * i + 1] = -21 + wy + u * 1.4
      SCARF[18 - 2 * i] = 1.6 - u * len SCARF[19 - 2 * i] = -17.4 + wy + u * 2.2
    end
    xform(SCARF, 10, t, k, x, y, O_SCARF) polyfill(O_SCARF, 0) poly(O_SCARF, 7)
    xform(NECK, 4, t, k, x, y, O_NECK) polyfill(O_NECK, 0) poly(O_NECK, 7)
  elseif l == 1 then return
  elseif WEAR == 2 then
    xform(HAT, 8, t, k, x, y, O_HAT) polyfill(O_HAT, 0) poly(O_HAT, 7)
    xform(HAT_RIB, 2, t, k, x, y, O_RIB) line(O_RIB[0], O_RIB[1], O_RIB[2], O_RIB[3], 7)
    local bx, by = at(5.6, -31.2, t, k, x, y)
    circfill(bx, by, math.max(1, k * 2.6), 0) circ(bx, by, math.max(1, k * 2.6), 7)
  elseif WEAR == 3 then
    local ex, ey = at(9.8, -20.6, t, k, x, y)
    local sx, sy = at(2.4, -21.2, t, k, x, y)
    line(ex, ey, sx, sy, 0) line(ex, ey + 1, sx, sy + 1, 0)
    local r = math.max(1.5, k * 3.6)
    circfill(ex, ey, r, 0) circ(ex, ey, r, 7) circfill(ex, ey, math.max(0, r - 2), 7)
  elseif WEAR == 4 then
    xform(PACK, 4, t, k, x, y, O_PACK) polyfill(O_PACK, 0) poly(O_PACK, 7)
    xform(PACK_V, 3, t, k, x, y, O_PV)
    line(O_PV[0], O_PV[1], O_PV[2], O_PV[3], 7) line(O_PV[2], O_PV[3], O_PV[4], O_PV[5], 7)
  end
end

local LOD = {cur = 2}
local function lod_for(px)
  local l = LOD.cur
  if l < 3 and px >= 28 then l = 3 elseif l == 3 and px < 25 then l = 2 end
  if l == 2 and px < 14 then l = 1 elseif l == 1 and px >= 16 then l = 2 end
  LOD.cur = l
  return l
end

function draw_crow_pose(x, y, px, lid, pose, lod)
  local k = px / CROW_LEN
  local l = lod or lod_for(px)
  local ang = pose.ang
  local t = -ang / TAU                 -- xform turns counterclockwise on the screen, but ang is clockwise (y down).
  local look = LID_LOOK[lid and lid.name or "Mayo lid"]
  local w = CW[l]
  wing_shape(WT[l], pose.open, pose.flap, false, w.near)
  wing_shape(WT[l], pose.open, -pose.flap * 0.6, true, w.far)
  local nw = #WT[l]
  xform(w.near, nw, t, k, x, y, w.onear)
  xform(w.far, nw, t, k, x, y, w.ofar)
  local src = l == 1 and BODY1 or l == 2 and BODY2 or BODY3
  local body = l == 1 and O_BODY1 or l == 2 and O_BODY2 or O_BODY3
  xform(src, #src // 2, t, k, x, y, body)
  xform(LBAND, #LBAND // 2, t, k * look[1], x, y, O_LBAND)
  xform(LTOP, #LTOP // 2, t, k * look[1], x, y, O_LTOP)
  local ring = px >= 28 and RING2 or RING_S
  local col = math.floor(x / STEP)
  local over_sky = not lod and col >= 0 and col < N and y + 8 * k < MID.fw[col] - 2
  if not over_sky then
    if l == 3 then fill_ring(w.ofar, ring, 0) end
    fill_ring(body, ring, 0) fill_ring(w.onear, ring, 0)
  end
  if l == 1 then
    local hw = 11 * k * look[1]
    local lx, ly = at(0, 4.2, t, k, x, y)
    local hx, hy = rot(hw, 0, t)
    rectfill(lx - hw - 1, ly - 2, lx + hw + 1, ly + 1, 0)
    line(lx - hx, ly - hy, lx + hx, ly + hy, 7)
  else
    if l == 3 then fill_ring(O_LBAND, RING1, 0) end
    polyfill(O_LBAND, 7)
    if look.knob and l == 3 then xform(KNOB, 4, t, k * look[1], x, y, O_KNOB) polyfill(O_KNOB, 7) end
    polyfill(O_LTOP, 0)
    if look.gold then fillp(0x5A5A) polyfill(O_LTOP, 7) fillp() end
    poly(O_LTOP, 7)
    if l == 3 then for i, g in ipairs(LEGS) do xform(g, 4, t, k, x, y, O_LEGS[i]) polyfill(O_LEGS[i], 7) end end
  end
  polyfill(w.ofar, 7)
  polyfill(body, 7)
  if l == 3 then
    xform(MANT, #MANT // 2, t, k, x, y, O_MANT)
    polyfill(O_MANT, 0) fillp(P_GRAY) polyfill(O_MANT, 7) fillp()
    fill_ring(w.onear, RING1, 0)
  end
  polyfill(w.onear, 7)
  if l == 3 then
    local ex, ey = at(9.8, -20.6, t, k, x, y)
    circfill(ex, ey, math.max(1, k * 0.6), 0)
  end
  draw_wear(l, t, k, x, y, pose.v or 0)
end

function pose_reset()
  C.pose = {open = 0, flap = 0, ang = 0, phase = 0, t_vis = 0, hi = 0}
end
local OPEN_STEP, ANG_STEP, FLAP_STEP = 0.06, 0.05, 0.12
function pose_update(press)
  local P = C.pose
  local h = math.max(0, ground(C.x) - C.y)
  local hpx = h * s
  if C.air and not C.wire and hpx > 3 then P.hi += 1 else P.hi = 0 end
  local vis = C.air and not C.wire and (P.hi > 4 or (P.t_vis > 0 and hpx > 1))
  if vis then P.t_vis += 1 else P.t_vis = 0 end
  local target = 0
  if vis then
    target = math.min(1, P.t_vis / 18, 0.25 + h / CROW_LEN)
    local m = ground_slope(C.x)
    local closing = C.vy - C.vx * m
    if closing > 0.2 then target = math.min(target, 0.25 + 0.75 * math.min(1, h / closing / 14)) end
    if press then target = math.min(target, 0.45) end
  elseif C.wire then
    target = 0.3
  end
  P.v = speed()
  local o0, f0, a0 = P.open, P.flap, P.ang
  P.open = approach(P.open, target, OPEN_STEP)
  P.phase += vis and 0.16 or 0.08
  local amp = 0.08 + 0.32 * math.exp(-P.t_vis / 28)
  local fl = math.sin(P.phase) * amp
  P.flap = approach(P.flap, fl, FLAP_STEP)
  local a = math.atan(C.vy / math.max(0.1, C.vx)) * (vis and 0.6 or 0.8)
  P.ang = approach(P.ang, P.ang + (a - P.ang) * 0.25, ANG_STEP)
  -- Largest pose change in one update, for test.sh: open (0..1), wing angle and tilt (radians).
  RUN.dpose = math.max(RUN.dpose or 0, math.abs(P.open - o0))
  RUN.dwing = math.max(RUN.dwing or 0, math.abs((P.open - o0) * (OPEN_A - FOLD_A) + P.flap * P.open - f0 * o0))
  RUN.dang = math.max(RUN.dang or 0, math.abs(P.ang - a0))
end
function crow_screen() return sxy(C.x, C.y) end

