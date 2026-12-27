
local function lcg(s) s = (s * 1103515245 + 12345) % 2147483648 return s, s / 2147483648 end
SURF_TEX = 64
-- Integer wave numbers make the texture tile. Values are in -1..1.
SURF_T = array(SURF_TEX * SURF_TEX, "f32")
local wv, norm, sd, r = {}, 0, 7, 0
for k = 1, 7 do
  sd, r = lcg(sd) local kx = flr(r * 6) + 1
  sd, r = lcg(sd) local ky = flr(r * 6) - 2
  sd, r = lcg(sd) add(wv, {kx, ky, r * TAU, 1 / (kx + mabs(ky))}) norm += 1 / (kx + mabs(ky))
end
for j0 = 0, SURF_TEX - 1, 2 do add(LOADQ, function()
  local n = SURF_TEX
  for j = j0, min(n - 1, j0 + 1) do for i = 0, n - 1 do
    local v = 0
    for w in all(wv) do v += msin((w[1] * i + w[2] * j) / n * TAU + w[3]) * w[4] end
    SURF_T[j * n + i] = v / norm
  end end
end) end
-- Per body: hill amplitude (m), hill texel (m), fine bump amplitude (m), fine bump texel (m).
STYLE = {Kerbin = {350, 1100, 20, 80}, Mun = {220, 800, 30, 70}, Minmus = {40, 600, 4, 50}, Duna = {160, 350, 12, 40}, Eve = {220, 900, 15, 60}, Laythe = {120, 400, 10, 50}}
add(LOADQ, function()
  -- Map character codes: biome = code - 35, height level = code - 35 (one less above "]", which is a skipped character).
  for bi, e in pairs(SURF_INDEX) do
    local b = BODY[bi]
    local st = STYLE[b.n] or {b.amp * 0.06, 700, b.amp * 0.006, 60}
    local n = e[1] * e[2]
    local k = (e[4] - e[3]) / 89
    local km = {}
    for i, nm in ipairs(b.bio) do
      local function has(...) for w in all({...}) do if string.find(nm, w) then return true end end end
      km[i + 35] = has("Mountain", "Peak", "Ridge", "Range", "Canyon", "Crater") and 2.5 or has("Highland", "Badlands", "Slopes", "Dunes") and 1 or 0.25
    end
    b.surf = {w = e[1], h = e[2], lo = e[3] - 35 * k, k = k, hm = array(n, "u8", SURF_DATA, e[5]), bm = array(n, "u8", SURF_DATA, e[5] + n), am = st[1], lm = st[2], af = st[3], lf = st[4], km = km}
  end
  -- KSC tile: 2 km cells centered on lat 0, lon 0
  local e = SURF_TILE
  local n, k = e[2] * e[2], (e[5] - e[4]) / 89
  BODY[e[1]].surf.tile = {n = e[2], c = e[3], half = e[2] * e[3] / 2, lo = e[4] - 35 * k, k = k, hm = array(n, "u8", SURF_DATA, e[6]), bm = array(n, "u8", SURF_DATA, e[6] + n)}
  -- Free the map string: the Lua heap is only 2 MB in the console and on the web page.
  SURF_DATA = nil
  collectgarbage()
end)
function tex_at(x, y)
  local n = SURF_TEX
  local i, j = x // 1, y // 1
  local fx, fy = x - i, y - j
  i, j = i % n, j % n
  local i1, j1 = (i + 1) % n, (j + 1) % n
  local t = SURF_T
  return (t[j * n + i] * (1 - fx) + t[j * n + i1] * fx) * (1 - fy) + (t[j1 * n + i] * (1 - fx) + t[j1 * n + i1] * fx) * fy
end
local function map_h(S, lat, lon)
  local W, H = S.w, S.h
  local u, v = (wrapa(lon) + PI) / TAU * W - 0.5, (lat / PI + 0.5) * H - 0.5
  local i, j = u // 1, mid(0, v // 1, H - 2)
  local fu, fv = u - i, mid(0, v - j, 1)
  local i0, i1 = i % W, (i + 1) % W
  local hm = S.hm
  local h = S.lo + S.k * ((hm[j * W + i0] * (1 - fu) + hm[j * W + i1] * fu) * (1 - fv) + (hm[(j + 1) * W + i0] * (1 - fu) + hm[(j + 1) * W + i1] * fu) * fv)
  local T = S.tile
  if T then
    local lo = wrapa(lon)
    local e = max(mabs(lat), mabs(lo)) / T.half
    if e < 1 then
      local n = T.n
      local tu, tv = (lo + T.half) / T.c - 0.5, (lat + T.half) / T.c - 0.5
      local ti, tj = mid(0, tu // 1, n - 2), mid(0, tv // 1, n - 2)
      local gu, gv = mid(0, tu - ti, 1), mid(0, tv - tj, 1)
      local th = T.hm
      local k = tj * n + ti
      local hh = T.lo + T.k * ((th[k] * (1 - gu) + th[k + 1] * gu) * (1 - gv) + (th[k + n] * (1 - gu) + th[k + n + 1] * gu) * gv)
      h = e < 0.9 and hh or lerp(hh, h, (e - 0.9) / 0.1)
    end
  end
  return h, u, v
end
local function map_bio(S, lat, lon)
  local T = S.tile
  local lo = wrapa(lon)
  if T and mabs(lat) < T.half * 0.9 and mabs(lo) < T.half * 0.9 then
    return T.bm[mid(0, (lat + T.half) / T.c // 1, T.n - 1) * T.n + mid(0, (lo + T.half) / T.c // 1, T.n - 1)]
  end
  local i = (lo + PI) / TAU * S.w // 1 % S.w
  local j = mid(0, (lat / PI + 0.5) * S.h // 1, S.h - 1)
  return S.bm[j * S.w + i]
end
function surf_top(b)
  local S = b.surf
  if not S.top then
    local km = 1
    for _, k in pairs(S.km) do km = max(km, k) end
    S.top = max(68, max(S.lo + S.k * 127, S.tile and S.tile.lo + S.tile.k * 127 or -1e9)) + S.am * (km * 1.16 + 0.6) + S.af * km
  end
  return S.top
end
local HB, HLAT, HLON, HH
function surf_h(b, lat, lon, coarse)
  if b.nosurf then return 0 end
  lat = lat or 0
  if coarse then return surf_height(b, lat, lon, true) end
  if b == HB and lat == HLAT and lon == HLON then return HH end
  HH = surf_height(b, lat, lon)
  HB, HLAT, HLON = b, lat, lon
  return HH
end
function surf_height(b, lat, lon, coarse)
  local kd = b.i == KERBIN and msqrt(lat * lat + wrapa(lon) ^ 2)
  if kd and kd < 0.002 then return 68 end
  local S = b.surf
  local h, u, v = map_h(S, lat, lon)
  local W, H = S.w, S.h
  local x, y = lon * b.R, lat * b.R
  local km = S.km[map_bio(S, lat, lon)] or 1
  h = h + S.am * km * tex_at(x / 1500, y / 1500)
  if km > 1.5 then h = h + S.am * 1.2 * (0.5 - mabs(tex_at(x / 700 + 9.1, y / 700 + 2.3))) end
  if not coarse then h = h + S.am * 0.16 * km * tex_at(x / 200 + 17.3, y / 200 + 5.1) + S.af * km * tex_at(x / 30 + 3.7, y / 30 + 11.9) end
  -- KSC plateau: flat 68 m within 1.2 km of the pad, blended into the map over the next 1.2 km
  if kd and kd < 0.004 then h = lerp(68, h, (kd - 0.002) / 0.002) end
  return h
end
function surf_bio(b, lat, lon)
  lat = lat or 0
  if b.nosurf then return b.bio[1] end
  if b.i == KERBIN and lat * lat + wrapa(lon) ^ 2 < 0.004 * 0.004 then return "KSC" end
  return b.bio[map_bio(b.surf, lat, lon) - 35] or b.bio[1]
end
