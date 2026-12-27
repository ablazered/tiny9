local function sample_near()
  local e = NEAR.fw
  local wx0, dwx = camx - 150 / s, STEP / s
  local wx1 = wx0 + (N - 1) * dwx
  local j = find_seg(wx0)
  while j < #TX and TX[j] <= wx1 do
    local x0, x1, y0, y1 = TX[j], TX[j + 1], TY[j], TY[j + 1]
    local ia = math.max(0, math.ceil((x0 - wx0) / dwx))
    local ib = math.min(N - 1, math.floor((x1 - wx0) / dwx))
    if ib >= ia then
      local n, w = ib - ia + 1, x1 - x0
      if TK[j] == 1 then
        e:fill(((y0 + (y1 - y0) * (wx0 - x0) / w) - camy) * s + 120, ia, n)
        e:add(RAMP, (y1 - y0) / w * dwx * s, ia, n)
      else
        -- The argument of the engine cos is in turns, so cos(u / 2) here equals cos(pi u), with u = (wx0 + i dwx - x0) / w.
        e:fill((wx0 - x0) / w / 2, ia, n) e:add(RAMP, dwx / w / 2, ia, n)
        e:op("cos", nil, ia, n)
        local h = (y1 - y0) / 2
        e:mul(-h * s, ia, n) e:add(ONES, (y0 + h - camy) * s + 120, ia, n)
      end
    end
    j += 1
  end
  for i = #CHASMS, 1, -1 do
    local c = CHASMS[i]
    if c[2] >= wx0 and c[1] <= wx1 then
      local ia = math.max(0, math.ceil((c[1] - wx0) / dwx))
      local ib = math.min(N - 1, math.floor((c[2] - wx0) / dwx))
      if ib >= ia then e:fill(1e4, ia, ib - ia + 1) end
    end
    if c[2] < wx0 - 4000 then break end
  end
  e:clamp(-20, 300)
end

local function fir_shape(x, base, hgt)
  local w = hgt * 0.19
  trifill(x, base - hgt, x - w, base - hgt * 0.12, x + w, base - hgt * 0.12, 7)
  rectfill(x - math.max(0.5, hgt * 0.03), base - hgt * 0.14, x + math.max(0.5, hgt * 0.03), base + 2, 7)
end
local FIRS = {}
function firs_init()
  sheet(2, 1024, 104)
  target(2)
  cls(0)
  local x, y = 0, 0
  for h = 6, 100, 2 do
    local w = math.ceil(h * 0.19) * 2 + 3
    if x + w > 1024 then x, y = 0, y + 52 end
    fir_shape(x + w // 2, y + h - 2, h - 2)
    FIRS[h] = {x, y, w}
    x += w
  end
  target()
  sheet(0)
end
-- The caller selects sheet 2 before a run of firs and sheet 0 after the run.
local function fir(x, base, hgt)
  local h = hgt < 6 and 6 or hgt > 100 and 100 or (hgt + 1) // 2 * 2
  local f = FIRS[h]
  sspr(f[1], f[2], f[3], h, x - f[3] // 2, base - h + 2)
end

local FIR_SHAPE = {0.5, 1, 0.75, 0.4, 0.9, 0.6, 0.3}
local function ridge_firs(k)
  if k < 0.15 then return end
  skyline(HILL)
  sheet(2)
  local SP = 170
  local e, hw, f = NEAR.fw, HILL.fw, HILL.f
  local cf = camx * f
  local i0 = math.floor((cf - 160 / k) / SP)
  for i = i0, i0 + math.ceil(430 / (SP * k)) + 1 do
    local r = (i * 7919 + 13) % 17
    if r < 5 then
      local n = 2 + (r * 3) % 4
      local gap = 14 + r % 3 * 5
      local tall = (46 + (r * 37 % 6) * 12) * k
      for j = 0, n - 1 do
        local px = (i * SP + j * gap + r * 3 - cf) * k + 150
        local ci = px // STEP
        if ci >= 0 and ci < N then
          local base = hw[ci] + 4
          local hgt = tall * FIR_SHAPE[(j + r) % 7 + 1]
          if base <= e[ci] and hgt >= 5 then fir(px, base, hgt) end
        end
      end
    end
  end
  sheet(0)
end

local function smoke(x, y, sc, id)
  for j = 0, 3 do
    local u = ((T * 0.5 + j * 25 + id * 17) % 100) / 100
    local px, py = x + u * (5 + sc * 2) + math.sin(u * 4 + id) * sc * 0.5, y - 2 - u * (12 + sc * 4)
    local r = 1.5 + u * (1 + sc * 0.5)
    if u < 0.75 then
      circfill(px, py, r, 0) circ(px, py, r, 7)
    else
      rectfill(px - 1, py - 1, px, py, 7)
    end
  end
end

D = {d0 = 1}
local function on_slope()
  local x0, x1 = camx - 170 / s, camx + 270 / s
  local dec = DECOR
  while D.d0 > 1 and dec[D.d0][2] > x0 do D.d0 -= 1 end
  while D.d0 < #dec and dec[D.d0][2] < x0 do D.d0 += 1 end
  sheet(2)
  for i = D.d0, #dec do
    local d = dec[i]
    if d[2] > x1 then break end
    fir((d[2] - camx) * s + 150, (d[4] - camy) * s + 122, 70 * d[3] * s)
  end
  sheet(0)
  for i = #HOUSES, 1, -1 do
    local h = HOUSES[i]
    if h[2] > x0 and h[1] < x1 then
      local w = h[2] - h[1]
      local lx, ly = sxy(h[1], h[5])
      local rx, ry = sxy(h[3], h[4])
      local ex, ey = sxy(h[2], h[5])
      local inset = w * 0.08 * s
      rectfill(lx + inset, ly + 1, ex - inset, SCREEN_H - 1, 7)
      trifill(lx, ly, rx, ry, rx, ly, 0)
      line(lx, ly, rx, ry, 7) line(lx, ly + 1, rx, ry + 1, 7)
      local ws = math.max(1, w * s * 0.06)
      for k = 0, 1 do
        local wx, wy = lx + (ex - lx) * (0.3 + k * 0.4), ly + w * s * 0.18
        rectfill(wx - ws, wy - ws, wx + ws, wy + ws, 0)
      end
      local cx, cy = sxy(h[3] + w * 0.25, ground(h[3] + w * 0.25))
      rectfill(cx - ws * 0.7, cy - ws * 3, cx + ws * 0.7, cy - 2, 7)
      if ws >= 1.6 then smoke(cx, cy - ws * 3, ws, i) end
    end
    if h[2] < x0 - 2000 then break end
  end
  for i = #CHASMS, 1, -1 do
    local c = CHASMS[i]
    if c[4] ~= "gap" and c[2] > x0 and c[1] < x1 then
      local ax, ay = sxy(c[1], ground(c[2]) + 30)
      local bx = sxy(c[2], 0)
      if ay < SCREEN_H then
        rectfill(ax, ay, bx, SCREEN_H - 1, 7)
        for k = 0, 2 do
          local wy = ay + 4 + k * 5
          local off = (T // 4 + k * 7) % 12
          for wx = ax + off, bx - 6, 16 do line(wx, wy, wx + 5, wy, 0) end
        end
      end
    end
    if c[2] < x0 - 3000 then break end
  end
  for i = #WIRES, 1, -1 do
    local w = WIRES[i]
    if w[3] > x0 and w[1] < x1 then
      local ax, ay = sxy(w[1], w[2]) local bx, by = sxy(w[3], w[4])
      local _, ga = sxy(w[1], ground(w[1])) local _, gb = sxy(w[3], ground(w[3]))
      rectfill(ax - 1, ay, ax, ga, 7) rectfill(bx - 1, by, bx, gb, 7)
      local lx, ly = ax, ay
      local fs = math.max(4, 30 * s)
      for j = 1, 12 do
        local wx = w[1] + (w[3] - w[1]) * j / 12
        local nx, ny = sxy(wx, wire_y(w, wx))
        line(lx, ly, nx, ny, 7) line(lx, ly + 1, nx, ny + 1, 7)
        if j < 12 and j % 2 == 1 then trifill(nx - fs * 0.5, ny, nx + fs * 0.5, ny, nx, ny + fs, 7) end
        lx, ly = nx, ny
      end
    end
    if w[3] < x0 - 3000 then break end
  end
end

function draw_sun(day_left, day_full, sx)
  local p = mid(0, day_left / day_full, 1)
  local x, y = sx or 330, 150 - p * 120
  fillp(0x5A5A) circfill(x, y, 11, 7) fillp()
  circ(x, y, 11, 7) circ(x, y, 12, 7)
  return x, y
end

local STARS = {}
do
  local r = 12345
  for i = 1, 40 do
    r = r ~ (r << 13) r = r ~ (r >>> 17) r = r ~ (r << 5)
    STARS[i] = {(r & 0xffff) % 400, ((r >>> 16) & 0xffff) % 120}
  end
end
function draw_stars() for _, p in ipairs(STARS) do pset(p[1], p[2], 7) end end

local CLOUDS = {{80, 30, 80}, {420, 44, 96}}
local T_CLOUD = tone(4)
local function clouds()
  fillp(T_CLOUD)
  for _, c in ipairs(CLOUDS) do
    local w = c[3]
    local x = (c[1] - camx * 0.035 * s - T * 0.012) % (400 + w + 120) - w
    rectfill(x + w * 0.25, c[2], x + w * 0.7, c[2], 7)
    rectfill(x, c[2] + 1, x + w, c[2] + 2, 7)
    rectfill(x + w * 0.4, c[2] + 3, x + w * 0.85, c[2] + 3, 7)
  end
  fillp()
end

local PLANE_LIST = {FAR, MID, HILL}
local SUNP = {}
local function sun_hide(x, y)
  local r, yb = 14, y + 14
  if FAR.yb0 - FAR.rk >= yb then return end
  local c0, c1 = math.max(0, (x - r) // STEP), math.min(N - 1, (x + r) // STEP + 1)
  if c1 <= c0 then return end
  local n = 0
  for i = c0, c1 do SUNP[n + 1] = i * STEP SUNP[n + 2] = math.min(FAR.fw[i], yb) n += 2 end
  SUNP[n + 1] = c1 * STEP SUNP[n + 2] = yb SUNP[n + 3] = c0 * STEP SUNP[n + 4] = yb
  polyfill(SUNP, 0, n // 2 + 2)
end

function draw_world(sun_left, sun_full, sun_x, silhouettes)
  for _, l in ipairs(PLANE_LIST) do edge(l) end
  skyline(FAR) skyline(MID)
  sample_near()
  local ground = math.min(SCREEN_H - 1, prep(NEAR.fw, NEAR.lows)) - 1
  clouds()
  local sx, sy = draw_sun(sun_left, sun_full, sun_x)
  sun_hide(sx, sy)
  -- Planes are drawn from far to near. Each tone has every dot of the previous tone, so overlapping planes need no paper under them.
  local b1, b2 = math.min(MID.yb0, HILL.yb0, ground), math.min(HILL.yb0, ground)
  fillp(T_FAR) draw_rects(FAR, FAR.body, 7, b1) fillp()
  if not silhouettes then skyline_line(FAR.fw) end
  draw_rects(MID, MID.cap, 0, b2)
  fillp(T_MID) draw_rects(MID, MID.body, 7, b2) fillp()
  fillp(T_HILL) draw_rects(HILL, HILL.body, 7, ground) fillp()
  ridge_firs(s * (0.4 + 0.6 * HILL.f))
  fill_profile(NEAR.fw, NEAR.lows, 0, ground)
  crest(NEAR.fw, 7)
  on_slope()
end

-- These effects do not use emit: emit particles are in world units, and the camera zooms.
FX = {}
function fx_good(x, y)
  for i = 1, 6 do FX[#FX + 1] = {x = x, y = y, vx = -1 - rnd(3), vy = -1 - rnd(2.5), t = 20 + rndi(10)} end
end
function fx_draw()
  for p in all(FX) do
    p.t -= 1 p.x += p.vx p.y += p.vy p.vy += 0.15
    if p.t <= 0 then del(FX, p) else
      local px, py = sxy(p.x, p.y)
      rectfill(px, py, px + 1, py + 1, 7)
    end
  end
end

function wind_draw(x, y)
  for i = 0, 5 do
    local u = ((T * 7 + i * 37) % 120) / 120
    local wx, wy = x + 60 - u * 140, y - 14 + (i * 11) % 30
    line(wx, wy, wx + 14, wy, 7)
  end
end
