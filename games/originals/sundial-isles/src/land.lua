SUNP = 0
SX, SY, SZ, SEL = 0, 0.5, 0.8, 0.9
NEG = false
SHX, SHY = 0, 0                 -- screen offset of a shadow per unit of height
SPAT = 0x4A1A

function sun_vec(p)
  local el = (10 + 48 * math.sin(3.14159 * p)) * 0.017453
  local th = 3.14159 * (1 - p)
  local hx, hy = math.cos(th), math.sin(th)
  local hl = hypot(hx, hy)
  local ce, se = math.cos(el), math.sin(el)
  return hx / hl * ce, hy / hl * ce, se, el
end
function light_class(p) if NEG then return 4 end return p < 0.38 and 1 or (p < 0.62 and 2 or 3) end
function set_light(p)
  SUNP = p
  local lx, ly, lz, lel = sun_vec(p)
  -- The ground direction points from the island center to the drawn sun (resting view), so every shadow lies straight opposite the sun.
  local ux, uy = sun_xy(p)
  local cx, cy = P(NC / 2, NR / 2, LZ)
  ux -= flr((SCRW - PW) / 2) + cx uy -= flr((SCRH - PH) / 2) + cy
  local gy = -uy / CH
  local gx = (ux - gy * SK) / CW
  local gl = hypot(gx, gy) + 0.0001
  local ce = math.cos(lel)
  lx, ly = gx / gl * ce, gy / gl * ce
  SX, SY, SZ, SEL = lx, ly, lz, lel
  local k = min(0.15, 1 / max(0.05, math.tan(lel)) / 17)
  local hl = hypot(lx, ly) + 0.0001
  local dx, dy = -lx / hl * k, -ly / hl * k
  SHX, SHY = dx * CW + dy * SK, -dy * CH
end

local function lcell(i, j) local q = at(i, j) return q and TER[q] ~= 0 and not DIKE[q] end
local function hcell(i, j) return lcell(i, j) and lcell(i - 1, j) and lcell(i + 1, j) and lcell(i, j - 1) and lcell(i, j + 1) and noise(i * 0.45 + 2, j * 0.5) > 0.36 end
COAST = {}                       -- loops of {x, y, nx, ny} in cells, land on the left
local TRC
local function trace(grow, amp, rounds, test)
  local from, loops = {}, {}
  local land = test or lcell
  local W = NC + 2
  local function edge(x0, y0, x1, y1) local key = y0 * W + x0 local t = from[key] if not t then t = {} from[key] = t end t[#t + 1] = {x0, y0, x1, y1} end
  for j = 0, NR - 1 do for i = 0, NC - 1 do if land(i, j) then
    if not land(i, j - 1) then edge(i, j, i + 1, j) end
    if not land(i + 1, j) then edge(i + 1, j, i + 1, j + 1) end
    if not land(i, j + 1) then edge(i + 1, j + 1, i, j + 1) end
    if not land(i - 1, j) then edge(i, j + 1, i, j) end
  end end if j % 3 == 2 then coroutine.yield() end end
  for j = 0, NR do for i = 0, NC do
    local t = from[j * W + i]
    while t and #t > 0 do
      local e = deli(t) local L = {}
      local sx, sy = e[1], e[2]
      local x, y, dx, dy = e[3], e[4], e[3] - e[1], e[4] - e[2]
      L[1] = {sx, sy, dx, dy}
      while x ~= sx or y ~= sy do
        local c = from[y * W + x] local b = 1
        for q = 1, #c do if dx * (c[q][4] - c[q][2]) - dy * (c[q][3] - c[q][1]) > 0 then b = q end end
        local n = deli(c, b) dx, dy = n[3] - n[1], n[4] - n[2]
        L[#L + 1] = {x, y, dx, dy} x, y = n[3], n[4]
      end
      local n, G = #L, {}
      for q = 1, n do
        local p, c = L[(q - 2) % n + 1], L[q]
        local ox, oy = p[4] + c[4], -p[3] - c[3]
        G[q] = {c[1] + ox * grow * 0.5, c[2] + oy * grow * 0.5}
      end
      for _ = 1, rounds do
        local R, m = {}, #G
        for q = 1, m do
          local a, b = G[q], G[q % m + 1]
          R[#R + 1] = {a[1] * 0.75 + b[1] * 0.25, a[2] * 0.75 + b[2] * 0.25} R[#R + 1] = {a[1] * 0.25 + b[1] * 0.75, a[2] * 0.25 + b[2] * 0.75}
        end
        G = R
      end
      local m = #G
      local H = {}
      for q = 1, m do
        local a, b, c = G[(q - 2) % m + 1], G[q % m + 1], G[q]
        local tx, ty = b[1] - a[1], b[2] - a[2] local l = hypot(tx, ty) + 0.001
        local nx, ny = ty / l, -tx / l
        local d = (noise(c[1] * 1.3 + 20, c[2] * 1.3 + 7) - 0.5) * amp + (noise(c[1] * 4 + 3, c[2] * 4) - 0.5) * amp * 0.7
        H[q] = {c[1] + nx * d, c[2] + ny * d, nx, ny}
        if q % 60 == 0 then coroutine.yield() end
      end
      loops[#loops + 1] = H
    end
  end end
  return loops
end
-- One polygon per island. A line straight down and back joins each lagoon to the shore. The line stays on land and is not visible.
function coast_poly(loops, z)
  local out, holes = {}, {}
  for _, L in ipairs(loops) do
    local o, area = {}, 0
    for q = 1, #L do
      local x, y = P(L[q][1], L[q][2], z) o[q * 2 - 1], o[q * 2] = flr(x), flr(y)
      local d = L[q % #L + 1] area += L[q][1] * d[2] - d[1] * L[q][2]
    end
    if area > 0 then out[#out + 1] = o else holes[#holes + 1] = o end
  end
  for _, h in ipairs(holes) do
    local lo = 2
    for q = 4, #h, 2 do if h[q] > h[lo] then lo = q end end
    local x, y = h[lo - 1], h[lo]
    local best, bp, bq = 9999, nil, 0
    for _, o in ipairs(out) do
      for q = 1, #o, 2 do
        local r = q + 2 > #o and 1 or q + 2
        local x0, y0, x1, y1 = o[q], o[q + 1], o[r], o[r + 1]
        if (x0 <= x) ~= (x1 <= x) then
          local c = y0 + (y1 - y0) * (x - x0) / (x1 - x0)
          if c >= y and c < best then best, bp, bq = c, o, q end
        end
      end
    end
    if bp then
      local n, c, m = {}, flr(best), 0
      local function put(u, v) n[m + 1], n[m + 2] = u, v m += 2 end
      for q = 1, bq, 2 do put(bp[q], bp[q + 1]) end
      put(x, c)
      for q = 0, #h, 2 do local r = (lo - 2 + q) % #h put(h[r + 1], h[r + 2]) end
      put(x, c)
      for q = bq + 2, #bp, 2 do put(bp[q], bp[q + 1]) end
      for q = 1, #bp do bp[q] = nil end
      for q = 1, m do bp[q] = n[q] end
    end
  end
  return out
end
local function coast_fill(ps, c) for _, p in ipairs(ps) do polyfill(p, c) end end
local R8 = {1, 0, 0.7, 0.7, 0, 1, -0.7, 0.7, -1, 0, -0.7, -0.7, 0, -1, 0.7, -0.7}

CLIFF = 11
local function shape(dx, dy, c)
  sheet(3) drawmode(c == 0 and "paper" or "ink")
  sspr(IX0, IY0, IX1 - IX0, IY1 - IY0, IX0 + flr(dx + 0.5), IY0 + flr(dy + 0.5))
  drawmode("ink") sheet(0)
end
local CPT, IPT, ILOOPS, HLOOPS
function land_step(s, night)
  local D, L = night and 0 or 7, night and 7 or 0
  if s <= 1 then
    if night then return end
    if not TRC then
      TRC = coroutine.create(function()
        COAST = trace(0.42, 0.42, 2) CPT = coast_poly(COAST, LZ) coroutine.yield()
        ILOOPS = trace(0.04, 0.3, 2) IPT = coast_poly(ILOOPS, LZ) coroutine.yield()
        HLOOPS = trace(0.12, 0.5, 2, hcell)
      end)
    end
    local ok, err = coroutine.resume(TRC)
    if not ok then printh("coast: " .. tostr(err)) end
    if coroutine.status(TRC) == "dead" then TRC = nil return end
    return false, true
  elseif s == 2 then
    if not night then
      target(3) clip() camera() sheet(3) sheetop("fill", 0, 0, PW, PH, 0) sheet(0) coast_fill(CPT, 7)
      camera() target()
    end
  elseif s == 3 or s == 3.5 then
    if not night then for q = s == 3 and 1 or 9, s == 3 and 7 or 15, 2 do shape(R8[q] * 10, CLIFF + R8[q + 1] * 7, D) end end
  elseif s == 4 or s == 4.2 then for q = s == 4 and 1 or 9, s == 4 and 7 or 15, 2 do shape(R8[q] * (night and 4 or 8), CLIFF + R8[q + 1] * (night and 3 or 5), L) end
  elseif s == 4.5 then
    for q = 1, 9, 2 do shape(R8[q], CLIFF + R8[q + 1], D) end
  elseif s == 4.7 then
    for d = 0, CLIFF - 3, 3 do shape(0, d + 1, D) end
  elseif s == 5 then
    for _, C in ipairs(COAST) do
      for q = 1, #C, night and 2 or 1 do
        local c = C[q]
        if c[4] < -0.25 then
          local x, y = P(c[1], c[2], LZ)
          local r = noise(q * 3.7, c[1] * 2)
          line(x, y + 2, x + (r - 0.5) * 3, y + 3 + r * (CLIFF - 4), L)
          if r > 0.5 and not night then line(x + 3, y + CLIFF - 1, x + 3, y + CLIFF - 4 * r, L) end
        end
      end
    end
  elseif s == 6 then
    coast_fill(CPT, L)
    fillp(night and T87 or T12) coast_fill(CPT, D) fillp()
    for _, C in ipairs(COAST) do
      local x0, y0 = P(C[#C][1], C[#C][2], LZ)
      for q = 1, #C do local x, y = P(C[q][1], C[q][2], LZ) line(x0, y0, x, y, night and L or D) x0, y0 = x, y end
    end
  elseif s == 7 then
    for _, C in ipairs(ILOOPS) do
      for q = 1, #C do
        local c, d = C[q], C[q % #C + 1]
        if c[4] < 0.1 then
          for u = 0, 0.8, 0.25 do
            local x, y = P(c[1] + (d[1] - c[1]) * u, c[2] + (d[2] - c[2]) * u, LZ)
            line(x, y, x + c[3] * 2, y + 2 + (0.1 - c[4]) * 2.5, D)
          end
        end
      end
    end
    coast_fill(IPT, L) if night then fillp(T87) coast_fill(IPT, D) fillp() end
  elseif s == 8 then
    if night then
      for _, C in ipairs(HLOOPS) do
        for q = 1, #C, 2 do local c = C[q] if c[4] < 0 then local x, y = P(c[1], c[2], LZ) line(x, y, x + c[3] * 2, y + 1 - c[4] * 2, L) end end
      end
      return
    end
    fillp(T12)
    for k = 0, NC * NR - 1 do
      if TER[k] ~= 0 and not DIKE[k] and noise((k % NC) * 0.6 + 9, (k // NC) * 0.7) > 0.5 then
        local x, y = P(k % NC + 0.5, k // NC + 0.5, LZ) local u = VAR[k] * 4
        if lcell(k % NC, k // NC - 1) then ovalfill(x - 15 - u, y - 9, x + 15 + u, y + 10, 7) end
      end
    end
    fillp()
    if #HLOOPS > 0 then
      for _, C in ipairs(HLOOPS) do
        for q = 1, #C do
          local c, d = C[q], C[q % #C + 1]
          local x0, y0 = P(c[1], c[2], LZ) local x1, y1 = P(d[1], d[2], LZ)
          if c[4] < 0.2 then
            line(x0, y0, x1, y1, D)
            local n = max(1, flr(abs(x1 - x0) / 2.5))
            for u = 0, n - 1 do
              local x, y = x0 + (x1 - x0) * u / n, y0 + (y1 - y0) * u / n
              line(x, y, x + c[3] * 3, y + 2 + (0.2 - c[4]) * 3.4 + (u % 2) * 1.5, D)
            end
          elseif q % 3 ~= 0 then line(x0, y0, x1, y1, D) end
        end
      end
    end
  elseif s == 9 then
    for k = 0, NC * NR - 1 do
      if TER[k] == 1 and not DIKE[k] and not night then
        local v = VAR[k]
        for q = 0, 2 do
          local u, w = (v * 7.3 + q * 0.41) % 1, (v * 13.7 + q * 0.29) % 1
          local x, y = P(k % NC + 0.1 + u * 0.8, k // NC + 0.1 + w * 0.8, LZ)
          if noise(x * 0.03, y * 0.05) > 0.42 then pset(x, y, D) pset(x + 2, y, D) pset(x + 1, y + 1, D) if q == 0 then pset(x + 4, y + 1, D) pset(x + 5, y, D) end end
        end
      end
    end
  else return true end
end
function land_mask() coast_fill(CPT, 7) end

-- Shadow boxes {x0, x1, v0, v1, height} in cell pixels. x runs along the front, v is the depth.
local SB = {
  {{4, 21, 3, 15, 10}, {9, 16, 3, 15, 17}}, {{9, 25, 8, 20, 9}, {13, 21, 8, 20, 16}, {1, 9, 6, 12, 20}},
  {{6, 21, 3, 11, 20}, {9, 19, 4, 10, 26}}, {{3, 13, 3, 11, 26}, {6, 10, 5, 9, 44}, {9, 24, 5, 17, 14}},
  {{2, 24, 2, 19, 5}}, {{2, 26, 7, 18, 14}, {3, 5, 9, 11, 28}}, {{2, 24, 6, 17, 16}}, {{1, 25, 2, 14, 14}},
  {{2, 22, 4, 14, 14}, {10, 17, 5, 13, 22}}, {{8, 20, 2, 11, 28}, {10, 18, 4, 9, 40}}, {{3, 25, 4, 16, 24}},
  nil, {{2, 26, 4, 19, 20}, {2, 10, 4, 12, 34}, {18, 26, 4, 12, 34}}, nil, {{2, 26, 4, 15, 30}, {1, 7, 2, 8, 36}, {20, 26, 2, 8, 36}},
}
local CX, CY, HXP, ST = {}, {}, {}, {}
local function boxshadow(X, Y, b)
  local ox, oy = SHX * b[5], SHY * b[5]
  local s0, s1 = b[3] * 0.21, b[4] * 0.21
  CX[1], CY[1] = X + b[1] + s0, Y - b[3] CX[2], CY[2] = X + b[2] + s0, Y - b[3]
  CX[3], CY[3] = X + b[2] + s1, Y - b[4] CX[4], CY[4] = X + b[1] + s1, Y - b[4]
  for q = 1, 4 do local r = q % 4 + 1 ST[q] = ((CY[r] - CY[q]) * ox - (CX[r] - CX[q]) * oy) < 0 end
  local n = 0
  for q = 1, 4 do
    local pv = ST[(q + 2) % 4 + 1]
    if pv ~= ST[q] then n += 1 HXP[n * 2 - 1] = CX[q] + (pv and ox or 0) HXP[n * 2] = CY[q] + (pv and oy or 0) end
    n += 1 HXP[n * 2 - 1] = CX[q] + (ST[q] and ox or 0) HXP[n * 2] = CY[q] + (ST[q] and oy or 0)
  end
  for q = n * 2 + 1, #HXP do HXP[q] = nil end
  polyfill(HXP, 7)
end
local TS1, TS2, TS3 = {4, 14, 9, 15, 11}, {13, 23, 5, 11, 12}, {-14, 26, -2, 8, 20}
local RS1 = {3, 22, 4, 10, 7}
function cast(k)
  local X, Y = P(k % NC, k // NC, LZ) X, Y = flr(X), flr(Y)
  local t = BLD[k]
  if t > 0 then
    local s = SB[t]
    if s then for _, b in ipairs(s) do boxshadow(X, Y, b) end return #s end
  elseif TER[k] == 2 then boxshadow(X, Y, TS1) boxshadow(X, Y, TS2) return 2
  elseif TER[k] == 3 then boxshadow(X, Y, k == VOLC and TS3 or RS1) return 1 end
  return 1
end
function top_of(t) local h = 0 if SB[t] then for _, b in ipairs(SB[t]) do h = max(h, b[5]) end end return h end
