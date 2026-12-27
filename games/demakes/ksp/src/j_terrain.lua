
function low_alt(b) return mid(2000, b.R / 60, 10000) end
TG = {n = 48}
-- Returns latitude, longitude and the track azimuth (direction of the vessel's 2D x axis, from north).
function track_pos(v)
  if v.landed and v.lon then return v.lat or 0, v.lon, PI / 2 end
  return v.lat or 0, vpos_rot(v), PI / 2
end
-- 1-bit patterns per biome kind, from lit to shaded. A 1 bit leaves the paper color.
PAT = {
  {0xff0f, 0xff0f, 0x0f0f, 0x0f0f},
  {0xffff, 0xffff, 0xfffb, 0xfbfe},
  {0xfffe, 0xfefb, 0xfafa, 0xa5a5},
  {0xfef7, 0x7bde, 0x5a5a, 0x1248},
  {0xfffe, 0xfbfe, 0xedb7, 0xa5a5},
}
BIOCAT = {}
function ground_cat(b, lat, lon, h)
  if b.ocean and (h or surf_h(b, lat, lon)) < 0 then return 1 end
  local k = bio_cat(biome(b, lon, 0, lat))
  return (b.ocean and k == 1) and 3 or k
end
function bio_cat(nm)
  local k = BIOCAT[nm]
  if k then return k end
  local function has(...) for w in all({...}) do if string.find(nm, w) then return true end end end
  k = has("Water", "Sea", "Bay", "Shallows") and 1 or has("Ice", "Pol", "Tundra", "Shelf") and 2 or has("Desert", "Dune", "Flats", "Fragipan", "Badlands", "Shores") and 3
    or has("Mountain", "Peak", "Highland", "Ridge", "Range", "Canyon") and 4 or 5
  BIOCAT[nm] = k
  return k
end
function relief_top(b, lat, lon, ext)
  local S = b.surf
  local W, H = S.w, S.h
  local cu, cv = (wrapa(lon) + PI) / TAU * W - 0.5, (lat / PI + 0.5) * H - 0.5
  local du, dv = ext / (b.R * TAU / W * max(0.2, mcos(lat))), ext / (b.R * PI / H)
  local j0, j1, i0, i1 = mid(0, flr(cv - dv), H - 1), mid(0, flr(cv + dv) + 1, H - 1), flr(cu - du), flr(cu + du) + 1
  local M = RELIEF
  if M[1] == b and M[2] == j0 and M[3] == j1 and M[4] == i0 and M[5] == i1 then return M[6] end
  local top = -1e9
  for j = j0, j1 do
    for i = i0, i1 do top = max(top, S.hm[j * W + i % W]) end
  end
  top = S.lo + S.k * top + S.am * 1.5 + 400
  if b.ocean then top = max(0, top) end
  M[1], M[2], M[3], M[4], M[5], M[6] = b, j0, j1, i0, i1, top
  return top
end
RELIEF = {}
function tg_job(v)
  local b = BODY[v.body]
  globe_job(b)
  if b.nosurf then TG.cur = nil return end
  local _, alt = vgeo(v)
  local lat, lon = track_pos(v)
  local agl = max(0, alt - max(0, surf_h(b, lat, lon)))
  local G0 = TG.cur
  TG.top, TG.top_b = max(relief_top(b, lat, lon, 30000), G0 and G0.b == b and G0.top or -1e9), b
  if alt - TG.top > low_alt(b) * 1.2 then return end
  local c = mid(25, agl / 5, 600)
  local G = TG.cur
  local need = not G or G.b ~= b or mabs(c / G.c - 1) > 0.5 or ((lat - G.lat) * b.R) ^ 2 + (wrapa(lon - G.lon) * b.R * G.cl) ^ 2 > (TG.n * G.c / 5) ^ 2
  local N = TG.next
  if need and not N then
    N = tg_new(b, lat, lon, c)
    TG.next = N
  end
  if not N then return end
  local k = TG.k
  if G then
    local cost = stat(1) or 1
    k = cost > FRAME_BUSY and max(4, flr(k * 0.6)) or cost < FRAME_BUSY - 0.12 and min(60, k + 4) or k
    TG.k = k
  end
  if tg_fill(N, G and k or 150) then TG.cur, TG.next = N, nil end
end
TG.k = 12
function tg_new(b, lat, lon, c)
  return {b = b, lat = lat, lon = lon, cl = mcos(lat), c = c, h = array(TG.n * TG.n, "f32"), p = array(TG.n * TG.n, "u8"), i = 0}
end
function tg_fill(N, steps)
  local b, n = N.b, TG.n
  for s = 1, steps do
    local i = N.i
    if i >= n * n then break end
    local gi, gj = i % n, i // n
    local la, lo = N.lat + (gj - n / 2 + 0.5) * N.c / b.R, N.lon + (gi - n / 2 + 0.5) * N.c / (b.R * N.cl)
    local h = surf_h(b, la, lo)
    N.h[i] = b.ocean and max(0, h) or h
    N.top = max(N.top or -1e9, N.h[i])
    N.p[i] = ground_cat(b, la, lo, h)
    N.i = i + 1
  end
  return N.i >= n * n
end
add(LOADQ, function()
  TG.pad = TG.pad or tg_new(BODY[KERBIN], 0, 0, 25)
  return not tg_fill(TG.pad, 200)
end)
PATS_T, PATS_M = array(4 * #PAT, "u16"), array(4 * 35, "u16")
for k, row in ipairs(PAT) do for s, p in ipairs(row) do PATS_T[(k - 1) * 4 + s - 1] = p end end
DET = array(SURF_TEX * SURF_TEX, "u8")
add(LOADQ, function() for i = 0, SURF_TEX * SURF_TEX - 1 do DET[i] = flr((SURF_T[i] + 1) * 127.5) end end)
add(LOADQ, function()
  local b = BODY[PMJ.b]
  if not b then return end
  local S = b.surf
  if S then
    local n = S.w * S.h
    S.pm = S.pm or array(n, "u8")
    local sea = b.ocean and (0 - S.lo) / S.k
    for i = PMJ.i, min(n, PMJ.i + 1024) - 1 do
      local c = bio_cat(b.bio[S.bm[i] - 35] or "")
      if sea then if S.hm[i] < sea then c = 1 elseif c == 1 then c = 3 end end
      S.pm[i] = (c - 1) * 7 + far_tone(b, c, (S.hm[i] - 35) / 89)
    end
    PMJ.i += 1024
    if PMJ.i < n then return true end
  end
  PMJ.b, PMJ.i = PMJ.b + 1, 0
  return true
end)
PMJ = {b = 1, i = 0}
CAMR = array(40, "f32")
FAR_Q0, FAR_Q1 = 0.15, 0.65
-- Tones per body: {middle heights, lowest quarter, highest, sea}.
TONES = {Kerbin = {2, 2, 4, 7}, Mun = {3, 5, 2}, Minmus = {1, 3, 1}, Duna = {4, 6, 3}, Eve = {4, 3, 5, 7}, Laythe = {3, 2, 4, 6}, Moho = {5, 6, 4}, Gilly = {5, 6, 4},
  Ike = {5, 6, 4}, Dres = {3, 5, 2}, Vall = {2, 4, 1}, Tylo = {2, 3, 1}, Bop = {6, 7, 5}, Pol = {3, 5, 2}, Eeloo = {1, 5, 2}}
function far_tone(b, kind, h)
  local t = TONES[b.n] or {3, 5, 2}
  if kind == 1 and t[4] then return t[4] end
  if kind == 2 then return b.n == "Minmus" and 2 or 1 end
  if kind == 3 and b.ocean then return max(1, t[1] - 1) end
  return h < 0.32 and t[2] or h > 0.62 and t[3] or t[1]
end
local BAY = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5}
local MASKQ, TONEP = {}, {}
for q = 0, 16 do local m = 0 for i = 1, 16 do if BAY[i] < q then m |= 1 << (16 - i) end end MASKQ[q] = m end
for t = 1, 7 do
  TONEP[t] = {}
  for k, add_ in ipairs({0, 1, 3, 6}) do TONEP[t][k] = 0xffff & ~MASKQ[min(14, ({0, 1, 3, 5, 7, 9, 11})[t] + add_)] end
end
FARQ = -1
function far_pats(q)
  if q == FARQ then return end
  FARQ = q
  local m = MASKQ[q]
  for kind = 1, 5 do for t = 1, 7 do for k = 1, 4 do
    PATS_M[((kind - 1) * 7 + t - 1) * 4 + k - 1] = PAT[kind][k] & ~m | TONEP[t][k] & m | 0x8020
  end end end
end
GMW, GMH = 192, 96
GM = {h = array(GMW * GMH, "u8"), m = array(GMW * GMH, "u8"), row = 0}
local GU0, GU1, GI, ONE = array(GMW, "i32"), array(GMW, "i32"), array(GMW, "i32"), array(GMW, "i32")
local GUF, GUC, GA, GB, GD, GN = array(GMW, "f32"), array(GMW, "f32"), array(GMW, "f32"), array(GMW, "f32"), array(GMW, "f32"), array(GMW, "f32")
local JB = array(24, "u8")
function globe_row(b, j)
  local W, H, S, k = GMW, GMH, b.surf, j * GMW
  if b.nosurf then
    GA:fill(j / H * 21 + 1)
    GD:copy(GUC) GD:mul(5) GD:add(ONE, j * 0.4 / TAU) GD:op("sin") GA:add(GD, -0.35)
    GD:copy(GUC) GD:mul(11) GD:add(ONE, -j * 0.7 / TAU) GD:op("sin") GA:add(GD, -0.25)
    GA:clamp(1, #JBANDS)
    GI:copy(GA)
    GA:gather(JB, GI)
    GA:add(ONE, 28)
    GM.m:copy(GA, 0, k, W)
    local dj = ((j - 60) / 5) ^ 2
    if dj < 1 then
      for i = 49, 71 do local d = ((i - 60) / 11) ^ 2 + dj if d < 1 then GM.m[k + i] = 28 + (d < 0.45 and 6 or 1) end end
    end
    return
  end
  local v = (j + 0.5) / H * S.h - 0.5
  local v0 = mid(0, flr(v), S.h - 1)
  local v1, f = min(S.h - 1, v0 + 1), mid(0, v - v0, 1)
  local function along(A, row)
    GI:copy(GU0) GI:add(ONE, row * S.w) A:gather(S.hm, GI)
    GI:copy(GU1) GI:add(ONE, row * S.w) GD:gather(S.hm, GI)
    GD:add(A, -1) GD:mul(GUF) A:add(GD)
  end
  along(GA, v0) along(GB, v1)
  GA:lerp(GB, f)
  GM.h:copy(GA, 0, k, W)
  local r1, r2 = (j % 64) * 64, ((j + 23) % 64) * 64
  for q = 0, 2 do GN:copy(SURF_T, r1, q * 64, 64) end
  GB:fill(v + 0.5) GB:add(GN, 0.8) GB:clamp(0, S.h - 1) GB:op("floor")
  GN:copy(SURF_T, r2 + 41, 0, 23)
  for q = 0, 2 do GN:copy(SURF_T, r2, q * 64 + 23, q < 2 and 64 or 41) end
  GD:copy(GUC) GD:mul(S.w) GD:add(GN, 0.8) GD:op("floor") GD:wrap(0, S.w)
  GD:add(GB, S.w)
  GI:copy(GD)
  GA:gather(S.pm, GI)
  GM.m:copy(GA, 0, k, W)
end
function globe_job(b)
  local W, H, S, h, m = GMW, GMH, b.surf, GM.h, GM.m
  if GM.b ~= b then
    GM.b, GM.row, GM.crater, GM.cj, GM.done = b, 0, 0, nil, false
    if b.star or b.i == KERBIN then return end
    ONE:fill(1)
    for i = 0, W - 1 do
      GUC[i] = (i + (b.nosurf and 0 or 0.5)) / W
      if S then local u = GUC[i] * S.w - 0.5 local u0 = flr(u) GU0[i], GU1[i], GUF[i] = u0 % S.w, (u0 + 1) % S.w, u - u0 end
    end
    for i, t in ipairs(JBANDS) do JB[i] = t end
    return
  end
  if GM.done or b.star or b.i == KERBIN then return end
  if GM.row < H then
    for q = 1, 2 do globe_row(b, GM.row) GM.row += 1 end
    return
  end
  if not b.nosurf and not b.atm and (GM.crater < CRATERS or GM.cj) then
    if not GM.cj then
      GM.crater += 1
      local n = GM.crater
      local function rn(k) return (msin(n * 12.9898 + k * 78.233 + b.i * 37.7) * 43758.5453) % 1 end
      GM.rad = 2.2 + 6.5 * rn(1) ^ 3
      GM.cu, GM.cv = rn(2) * W, H * (0.5 + math.asin(rn(3) * 1.8 - 0.9) / PI)
      GM.sx = 1 / max(0.25, mcos((GM.cv / H - 0.5) * PI))
      GM.cj = max(0, flr(GM.cv - GM.rad - 1))
    end
    local rad, cu, cv, sx, cells = GM.rad, GM.cu, GM.cv, GM.sx, 0
    while GM.cj and cells < 60 do
      local j = GM.cj
      for i = flr(cu - (rad + 1) * sx), flr(cu + (rad + 1) * sx) do
        cells += 1
        local d = msqrt((j - cv) ^ 2 + ((i - cu) / sx) ^ 2) / rad
        if d < 1.15 then
          local k = j * W + i % W
          local t = (m[k] - 1) % 7
          m[k] = m[k] - t + (d < 0.75 and min(6, t + 2) or max(0, t - 1))
          h[k] = mid(1, h[k] + (d < 0.75 and -5 or 6), 254)
        end
      end
      GM.cj = j < min(H - 1, flr(cv + rad + 1)) and j + 1 or nil
    end
    return
  end
  GM.done = true
end
CRATERS = 34
JBANDS = {3, 4, 3, 5, 2, 2, 4, 6, 3, 1, 2, 5, 3, 1, 4, 6, 4, 2, 3, 4, 3}
function ground_cam(v, b, alt)
  local C, G, S = CAMR, TG.cur, b.surf
  local lat, lon = track_pos(v)
  local se, su, sn = sun_local(v)
  local camh = alt + CAMY
  local hor = msqrt(2 * b.R * max(1, camh - max(0, surf_h(b, lat, lon))))
  C[3], C[4], C[5], C[6], C[7] = camh, 0, 1, CSB, CCB
  C[8], C[9], C[10], C[11] = CF, BGX, SCY, b.R
  local far = b.nosurf and 1 or mid(0, (alt / b.R - FAR_Q0) / (FAR_Q1 - FAR_Q0), 1)
  far_pats(flr(far * 16 + 0.5))
  local le, ln, lu = lerp(se, -0.62, far), lerp(sn, 0.42, far), lerp(su, 0.66, far)
  local ll = 1 / max(0.05, msqrt(le * le + ln * ln + lu * lu))
  if far > 0 then se, sn, su = le * ll, ln * ll, lu * ll end
  C[15], C[16], C[17], C[19] = se, sn, su, (b.i == KERBIN and lat * lat + wrapa(lon) ^ 2 < 0.004 * 0.004) and 8 or TG.cw
  local agl = camh - max(0, surf_h(b, lat, lon))
  C[20], C[21], C[22], C[23] = (G and G.c or 100) * 0.5, 0.6 * mid(0, 1 - agl / low_alt(b), 1), 0x5a5a, far > 0.5 and 8 or 1 + 2 + 8
  C[24], C[25] = hor * (0.45 + far), hor * 0.4
  C[26], C[27], C[28], C[29] = lat, lon, 0, low3d and 8 or 0
  GM.used = GM.done and GM.b == b
  if GM.used then C[30], C[31], C[32], C[33] = b.nosurf and 0 or S.k, b.nosurf and 0 or S.lo, GMW, GMH
  elseif S then C[30], C[31], C[32], C[33] = S.k, S.lo, S.w, S.h end
  C[34] = 2
  C[2] = 1000
  if G and G.b == b then
    local c, half = G.c, TG.n / 2
    -- Cell centers are at whole numbers in CAMR.
    C[0] = (wrapa(lon - G.lon) * b.R * G.cl + CAMX) / c + half - 0.5
    C[1] = ((lat - G.lat) * b.R + CAMZ) / c + half - 0.5
    C[2], C[12], C[13], C[14] = c, c * 0.4, c * 0.25, 0.25
  end
end
TG.cw = 4
function draw_planet(b)
  if GM.used then planet(GM.h, GM.m, PATS_M, CAMR) elseif b.surf then planet(b.surf.hm, b.surf.pm, PATS_M, CAMR) end
end
function draw_ground(v, b, alt)
  ground_cam(v, b, alt)
  limb_spans(b, alt)
  if not low3d then draw_globe(b, alt) TG.mk = nil return end
  local G = TG.cur
  if DARK then limb_floor() end
  terrain(G.h, G.p, TG.n, PATS_T, CAMR, DET, SURF_TEX)
  if GW * GH > PLAN_W * 300 then
    local top = 9999
    for i = 0, LIMB.n - 1 do if LIMB.t[i] and LIMB.t[i] < top then top = LIMB.t[i] end end
    local y = max(0, (top + 16) // 16 * 16)
    clip(0, 0, GW, y) draw_planet(b)
    CAMR[29] = 16 clip(0, y, GW, GH - y) draw_planet(b)
    clip() CAMR[29] = 8
  else
    draw_planet(b)
  end
  limb_outline()
  local lat, lon = track_pos(v)
  TG.mk = alt - max(0, surf_h(b, lat, lon)) < 1500 and {v, b, alt} or nil
end
function draw_globe(b, alt) globe_rows(b, alt, globe_shape(b, alt)) end
function globe_shape(b, alt)
  local _, n = limb_shape()
  if n >= 8 then
    local area = max(0, min(GW, LIMB.x1) - max(0, LIMB.x0)) * max(0, min(GH, LIMB.y1) - max(0, LIMB.y0))
    CAMR[29] = area < 3600 and 1 or alt > b.R * 0.65 and 2 or 4
  end
  return n
end
function globe_rows(b, alt, n)
  local P = LSHAPE
  if n >= 8 then
    local x0, y0 = max(0, flr((LIMB.x0 - 1) / 8) * 8), max(BY0, max(0, flr((LIMB.y0 - 1) / 4) * 4))
    local x1, y1 = min(GW, LIMB.x1 + 3), min(BY1 + 1, min(GH, LIMB.y1 + 3))
    if y1 > y0 and x1 > x0 then
      clip(x0, y0, x1 - x0, y1 - y0)
      polyfill(P, 0)
      if not b.star and LIMB.x1 - LIMB.x0 > 7 then draw_planet(b) end
      clip()
    end
  end
  draw_sky(alt, b, P, n)
  if n >= 8 and (b.star or not DARK) then
    clip(0, BY0, GW, BY1 - BY0 + 1)
    if b.star then star_rays() else poly(P, 7, n // 2) end
    clip()
  end
end
function star_rays()
  local cx, cy, r = (LIMB.x0 + LIMB.x1) / 2, (LIMB.y0 + LIMB.y1) / 2, (LIMB.x1 - LIMB.x0) / 2
  if r > GW then return end
  for i = 0, 23 do local c, s = cos(i / 24), sin(i / 24) local k = i % 2 == 0 and 1.35 or 1.18 line(cx + c * (r + 3), cy + s * (r + 3), cx + c * (r * k + 5), cy + s * (r * k + 5), 0) end
end
function terrain_marks() if TG.mk then ground_marks(table.unpack(TG.mk)) end end
function ground_marks(v, b, alt)
  local G, C = TG.cur, CAMR
  local n, ex, ez, nm = TG.n, C[0], C[1], 0
  for r = 1, 8 do
    local st = max(1, flr(r / 2))
    for k = -r, r, st do
      local gi, gj = flr(ex + k + 0.5), flr(ez + r + 0.5)
      if gi >= 0 and gj >= 0 and gi < n and gj < n and nm < 40 then
        local kk = gj * n + gi
        local hsh = (gi * 73856093 + gj * 19349663 + flr(G.lon * 1e5) * 83492791) % 997
        local sx, sy, d = cam_project(C, gi - 0.5 + (hsh % 31) / 31, gj - 0.5 + (flr(hsh / 31) % 31) / 31, G.h[kk])
        if sx and sx > -10 and sx < GW + 10 and sy > 0 and sy < 245 then
          local td = terrain_dist(mid(0, flr(sx), GW - 1))
          if td < 0 or td >= d - G.c then
            nm += 1
            local s = min(CF / d, 1.6)
            local cat = G.p[kk]
            local hgt = s * (cat == 2 and 0 or cat == 1 and 0.3 or 3 + (hsh % 5))
            if cat == 1 then line(sx - s * 2, sy, sx + s * 2, sy, 0)
            elseif cat == 5 and b.ocean and hsh % 3 == 0 and s > 0.15 then hspr(TREE, sx, sy - TREE.h * s / 4, 0, s / 2)
            elseif hgt >= 1 then line(sx, sy, sx, sy - hgt, 7) line(sx - hgt * 0.4, sy, sx, sy - hgt * 0.6, 7)
            else pset(sx, sy, 7) end
          end
        end
      end
    end
  end
end

function sun_local(v)
  -- The sun's direction in the vessel's local frame (x along the track, y up, z across). Kerbol is at the origin.
  local bx, by = body_abs(v.body)
  local sx, sy = -(bx + v.x), -(by + v.y)
  local l = msqrt(sx * sx + sy * sy)
  if l == 0 then return 0, 1, 0 end
  sx, sy = sx / l, sy / l
  local r = msqrt(v.x * v.x + v.y * v.y)
  local ux, uy = v.x / r, v.y / r
  return sx * -uy + sy * ux, sx * ux + sy * uy, 0
end
LIMB = {t = {}, b = {}, n = 51, d = 8}
local LQ = {}
local function limb_at(xc)
  local qu, k, A = LQ[1], LQ[2], LQ[3]
  local pu = LQ[4] + xc * LQ[5]
  local Bq = 2 * (pu * qu - k * (LQ[6] + xc * LQ[7]))
  local C = pu * pu - k * (LQ[8] + xc * (LQ[9] + xc * LQ[10]))
  local lo, hi = -1e9, 1e9
  if mabs(qu) > 1e-9 then if qu > 0 then hi = -pu / qu else lo = -pu / qu end elseif pu >= 0 then lo = 1 hi = 0 end
  local d = Bq * Bq - 4 * A * C
  local y0, y1
  if mabs(A) < 1e-12 then
    if mabs(Bq) > 1e-12 then local r = -C / Bq if Bq > 0 then y0, y1 = max(lo, r), hi else y0, y1 = lo, min(hi, r) end
    elseif C > 0 then y0, y1 = lo, hi end
  elseif d > 0 then
    local sq = msqrt(d)
    local r1, r2 = (-Bq - sq) / (2 * A), (-Bq + sq) / (2 * A)
    if r1 > r2 then r1, r2 = r2, r1 end
    if A < 0 then if pu + (r1 + r2) / 2 * qu < 0 then y0, y1 = max(lo, r1), min(hi, r2) end
    elseif pu + r1 * qu < 0 then y0, y1 = lo, min(hi, r1) else y0, y1 = max(lo, r2), hi end
  elseif A > 0 then y0, y1 = lo, hi end
  if y0 and y1 > y0 then return mid(-3000, SCY - CF * y1, 3000), mid(-3000, SCY - CF * y0, 3000), d end
  return nil, nil, d
end
function limb_spans(b, alt)
  local R = b.R + (b.ocean and 0 or max(0, surf_h(b, act_lat, act_lon))) * mid(0, 1 - alt / (b.R * 0.5), 1)
  LIMB.up = R - b.R
  local h = alt + CAMY + b.R - R
  local ox, oz = CAMX, CAMZ
  local oy = R + h
  local ol = msqrt(ox * ox + oy * oy + oz * oz)
  local ux, uy, uz = ox / ol, oy / ol, oz / ol
  local k = (ox * ox + oz * oz + h * (2 * R + h)) / (ol * ol)
  local T, B = LIMB.t, LIMB.b
  LIMB.d = (low3d and 16 or 8) * max(PLAN_W, GW) // PLAN_W
  LIMB.n = (max(PLAN_W, GW) + LIMB.d - 1) // LIMB.d + 1
  local p0x, p0y, p0z, dx, dz, qx, qy, qz = 0, -CSB, CCB, 1, 0, 0, CCB, CSB
  if CYAW then p0x, p0z, dx, dz, qx, qz = CCB * CSY, CCB * CCY, CCY, -CSY, CSB * CSY, CSB * CCY end
  local qu = qx * ux + qy * uy + qz * uz
  LQ[1], LQ[2], LQ[3] = qu, k, qu * qu - k * (qx * qx + qy * qy + qz * qz)
  LQ[4], LQ[5] = p0x * ux + p0y * uy + p0z * uz, dx * ux + dz * uz
  LQ[6], LQ[7] = p0x * qx + p0y * qy + p0z * qz, dx * qx + dz * qz
  LQ[8], LQ[9], LQ[10] = p0x * p0x + p0y * p0y + p0z * p0z, 2 * (p0x * dx + p0z * dz), dx * dx + dz * dz
  for i = 0, LIMB.n - 1 do
    local t, u = limb_at((i * LIMB.d - BGX) / CF)
    if t then t, u = mid(-2, t, GH + 14), mid(-2, u, GH + 14) if t >= u then t, u = nil, nil end end
    T[i], B[i] = t, u
  end
end
LSHAPE = {}
function limb_shape()
  local P, n = LSHAPE, 0
  local _, _, d0 = limb_at(0)
  local _, _, d1 = limb_at(1)
  local w = 1e9
  if d0 > 0 and d1 < d0 and LQ[3] < 0 then w = msqrt(d0 / (d0 - d1)) * CF * 0.99999 end
  local reach = max(BGX, GW - BGX) + 12
  local a1 = w <= reach and PI / 2 or math.asin(reach / w)
  local x0, y0, x1, y1 = 1e9, 1e9, -1e9, -1e9
  local m = w < 12 and 10 or 26
  local bot = {}
  for i = -m, m do
    local x = w * msin(i / m * a1)
    local t, u = limb_at(x / CF)
    if t then
      P[n + 1], P[n + 2] = BGX + x, t n += 2
      add(bot, u)
      x0, x1, y0, y1 = min(x0, BGX + x), max(x1, BGX + x), min(y0, t), max(y1, u)
    end
  end
  for i = #bot, 1, -1 do P[n + 1], P[n + 2] = P[2 * i - 1], bot[i] n += 2 end
  for i = #P, n + 1, -1 do P[i] = nil end
  LIMB.x0, LIMB.y0, LIMB.x1, LIMB.y1 = x0, y0, x1, y1
  return P, n
end
function limb_floor()
  local p, D, E, n = {0, GH}, LIMB.d, LIMB.t, 2
  for i = 0, LIMB.n - 1 do p[n + 1], p[n + 2] = i * D, E[i] or GH n += 2 end
  p[n + 1], p[n + 2] = (LIMB.n - 1) * D, GH
  polyfill(p, 0)
end
function limb_outline()
  if SKY_FULL then return end
  local T, B, D = LIMB.t, LIMB.b, LIMB.d
  for i = 1, LIMB.n - 1 do
    if T[i] and T[i - 1] and terrain_top(min(GW - 1, i * D)) > T[i] + 1 and terrain_top(max(0, i * D - D)) > T[i - 1] + 1 and (T[i] > -2 or T[i - 1] > -2) then
      line((i - 1) * D, T[i - 1], i * D, T[i], 7)
    end
  end
end
