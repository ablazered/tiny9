-- Sheets: 0 town (two buffers), 1 pictures (art.lua), 2 ground by day and night and two shadowed buffers, 3 shadow scratch, land mask, title.
PW, PH = 400, 240
sheet(0, PW, PH * 2)
sheet(1, 960, 792)
sheet(2, PW * 2, PH * 2)
sheet(3, PW, PH * 2 + 48)
sheet(0)
FRONT = 0
REB = nil
DIRTY = true
SHOWN = {}
BUD = 8.0                         -- Rebuild time budget per frame, in ms on the chip
f = 0                             -- time in 60ths of a second: +2 per update at 30 fps
CHIMS, MILLS, LAMPS = {}, {}, {}
VCRATER = nil

-- Separate random stream, so that drawing does not change the game's rnd sequence
local HS = 1
function hrnd(n) HS = (HS * 1103515245 + 12345) & 0x7fffffff return (HS >> 8) % 65536 / 65536 * (n or 1) end
function hseed(s) HS = s end

GJOB = nil
IX0, IY0, IX1, IY1 = 0, 0, PW, PH
function build_ground()
  GJOB = {st = 0, n = 0} SHORE = nil
  local a, b, c, d = PW, PH, 0, 0
  for k = 0, NC * NR - 1 do
    if TER[k] ~= 0 then local x, y = P(k % NC, k // NC, 0) a, b, c, d = min(a, x), min(b, y - CH), max(c, x + CW + SK), max(d, y) end
  end
  IX0, IX1 = max(0, (flr(a) - 34) // 8 * 8), min(PW, flr(c) + 36) IY0, IY1 = max(0, flr(b) - 22), min(PH, flr(d) + 26)
end
function show_ground(sx, sy) sheet(2) sspr(sx + IX0, sy + IY0, IX1 - IX0, IY1 - IY0, IX0, IY0) sheet(0) end
function show_town() local y = max(0, IY0 - 62) sheet(0) sspr(IX0, FRONT * PH + y, IX1 - IX0, IY1 - y, IX0, y) end
local NEXT = {[0] = 2, [3] = 3.5, [3.5] = 4, [4] = 4.2, [4.2] = 4.5, [4.5] = 4.7, [4.7] = 5}
function step_ground()
  local J = GJOB
  if J.st == 0 and J.n == 0 then sheet(2) sheetop("fill", 0, 0, PW * 2, PH, 0) sheet(0) end
  noise_seed(flr(VAR[0] * 9973) + 1)
  target(2) clip(J.n * PW, 0, PW, PH) camera(-J.n * PW, 0)
  local done, again = land_step(J.st, J.n == 1)
  camera() clip() target()
  if again then return end
  J.st = NEXT[J.st] or J.st + 1
  if done then J.st = 2 J.n += 1 end
  if J.n == 2 then
    sheet(3) sheetop("fill", 0, PH, PW, PH, 0) sheet(0)
    target(3) clip(0, PH, PW, PH) camera(0, -PH) land_mask() camera() clip() target()
    GJOB = nil
    for k = NC * NR - 1, 0, -1 do if BLD[k] == F_ or BLD[k] == B_ or DIKE[k] then stamp_flat(k) end end
    SDIRTY = true
  end
end
function dike_v(k) local i, j = k % NC, k // NC local q = at(i, j - 1) return (q and TER[q] ~= 0) and 0.7 or 0.2 end
function pier_type(k)
  local c = PIER[k]
  if not c then return end
  local di, dj = c % NC - k % NC, c // NC - k // NC
  return dj < 0 and 22 or (di > 0 and 23 or (di < 0 and 24 or 25))
end
function stamp_flat(k)
  local x, y = P(k % NC, k // NC, LZ) x, y = flr(x), flr(y)
  local function one(t, v)
    for n = 0, 1 do
      local lt = n == 0 and 2 or 4
      bake(t, v, lt) target(2) clip(n * PW, 0, PW, PH) camera(-n * PW, 0) pict(t, v, lt, x, y) camera() clip() target()
    end
  end
  if DIKE[k] then
    SHORE = nil
    for q = NC * NR - 1, 0, -1 do if DIKE[q] and q // NC <= k // NC then local a, b = P(q % NC, q // NC, LZ) x, y = flr(a), flr(b) one(14, dike_v(q)) end end
    x, y = P(k % NC, k // NC, LZ) x, y = flr(x), flr(y)
    target(3) clip(0, PH, PW, PH) camera(0, -PH) polyfill({x, y, x + CW, y, x + CW + SK, y - CH, x + SK, y - CH}, 7) camera() clip() target()
  end
  if BLD[k] == F_ then one(21, 0) elseif BLD[k] == B_ then local t = pier_type(k) if t then one(t, 0) end end
end

local function ptype(k)
  local b = BLD[k]
  if b > 0 then
    if b == R_ then
      local i, j = k % NC, k // NC
      local function land(q) return q and (TER[q] ~= 0 or BLD[q] == R_) end
      return (land(at(i - 1, j)) or land(at(i + 1, j))) and 12 or 20
    end
    return b
  end
  if b == 0 then if TER[k] == 2 then return 17 elseif TER[k] == 3 then return k == VOLC and 19 or 18 end end
end
function draw_obj(k, z, lt)
  local t = ptype(k)
  if not t or t == D_ then return end
  local i, j = k % NC, k // NC
  local x, y = P(i, j, TER[k] ~= 0 and LZ or 0)
  x, y = flr(x), flr(y) - (z or 0)
  local v = VAR[k]
  bake(t, v, lt)
  local s = pict(t, v, lt, x, y)
  if lt == 4 then pict_lights(s, x, y, v, NIGHTLIT * 1.2) end
  if t == B_ and PIER[k] and (z or 0) == 0 then
    local c = PIER[k]
    local a, b = P(c % NC + 0.62, c // NC + 0.35, 0)
    bake(16, 0, lt) pict(16, 0, lt, flr(a), flr(b))
  end
  local r = PRET[s]
  if r and (not z or z == 0) then
    if t == H_ or t == I_ then CHIMS[k] = {x + r[1], y + r[2]}
    elseif t == M_ then MILLS[k] = {x + r[1], y + r[2]}
    elseif t == L_ then LAMPS[k] = {x + r[1], y + r[2]}
    elseif t == 19 then VCRATER = {x + r[1], y + r[2]} end
  end
end
local RK, RINC = {}, {}
RN, OBJ_DIRTY = 0, true
SITEMS = {} SN = 0
local function refresh_objects()
  local n, m = 0, 0
  for k = NC * NR - 1, 0, -1 do
    local kk = (k // NC) * NC + (NC - 1 - k % NC)
    local t = ptype(kk)
    if t then
      n += 1 RK[n] = kk
      if t ~= 12 and t ~= 20 then m += 1 SITEMS[m] = kk end
    end
    RINC[kk] = BLD[kk] > 0 or DIKE[kk] or false
  end
  RN, SN, OBJ_DIRTY = n, m, false
end
BKEY, BLIT = 0, -1
function start_rebuild(lt)
  if OBJ_DIRTY then refresh_objects() end
  REB = {n = RN, pos = 0, back = 1 - FRONT, lt = lt}
end
local POOL
local function pools()
  local X, Y = 104, 10 * BH + 8
  if not POOL then
    POOL = true
    target(ASH) clip(X, Y, 32, 14)
    sheet(ASH) sheetop("fill", X, Y, 32, 14, 0) sheet(0)
    fillp(T62) ovalfill(X, Y, X + 28, Y + 12, 7) fillp(T37) ovalfill(X + 6, Y + 2, X + 22, Y + 9, 7) fillp()
    clip() target()
  end
  sheet(ASH)
  for q = 1, RN do
    local k = RK[q] local b = BLD[k]
    if b > 0 and b ~= V_ and b ~= R_ and VAR[k] * 0.8 < NIGHTLIT then
      local x, y = P(k % NC + 0.52, k // NC, LZ)
      sspr(X, Y, 29, 13, flr(x) - 14, flr(y) - 5)
    end
  end
  sheet(0)
end
function step_rebuild(bud)
  local R = REB
  local oy = R.back * PH
  local used = 0
  if R.pos == 0 then
    sheet(0) sheetop("fill", 0, oy, PW, PH, 0)
    R.pos = 1 used = 0.4
    if R.lt == 4 then
      if not POOL then pools() end
      target(0) clip(0, oy, PW, PH) camera(0, -oy) pools() used += 1.5
    end
    
  end
  while R.pos <= R.n and used < bud do
    local k = RK[R.pos]
    local t = ptype(k)
    if t and t ~= D_ then
      if not is_baked(t, VAR[k], R.lt) then bake(t, VAR[k], R.lt) used += 4 end
      if t == B_ and not is_baked(16, 0, R.lt) then bake(16, 0, R.lt) used += 4 end
      target(0) clip(0, oy, PW, PH) camera(0, -oy)
      draw_obj(k, 0, R.lt)
      used += R.lt == 4 and 0.7 or 0.5
    end
    R.pos += 1
  end
  camera() clip() target() fillp()
  if R.pos > R.n then
    R.done = true
    if (R.lt == 4) == NEG then
      FRONT = R.back BKEY = R.lt
      for k = 0, NC * NR - 1 do if RINC[k] then SHOWN[k] = true end end
      REB = nil BUILT += 1
    end
  end
end

SFRONT, SREB, SDIRTY, SHP = 0, nil, true, -1
function start_shadows(p)
  if OBJ_DIRTY then
    refresh_objects()
    if REB then REB.n, REB.pos, REB.done = RN, 0, false end      -- Restart the rebuild because the object list changed. Otherwise a building counts as shown without being drawn.
  end
  set_light(p)
  SREB = {n = SN, pos = 1, ph = 0, back = 1 - SFRONT, shx = SHX, shy = SHY}
  SHP = p SDIRTY = false
end
function step_shadows(bud)
  local R = SREB
  local bx = R.back * PW
  local ph = R.ph
  if ph == 0 then
    sheet(2) sheetop("copy", IX0, IY0, IX1 - IX0, IY1 - IY0, bx + IX0, PH + IY0) sheet(3) sheetop("fill", IX0, IY0, IX1 - IX0, IY1 - IY0, 0) sheet(0)
    R.ph = 1
  elseif ph == 1 then
    target(3) clip(0, 0, PW, PH)
    SHX, SHY = R.shx, R.shy
    fillp(SPAT)
    local n = 0
    while R.pos <= R.n and n < bud do n += cast(SITEMS[R.pos]) R.pos += 1 end
    fillp()
    clip() target()
    if R.pos > R.n then R.ph = 2 end
  elseif ph == 2 then
    sheet(3) sheetop("and", IX0, PH + IY0, IX1 - IX0, IY1 - IY0, IX0, IY0) sheet(0)
    R.ph = 3
  elseif ph == 3 then
    sheet(3) target(2) clip(bx, PH, PW, PH) sspr(IX0, IY0, IX1 - IX0, IY1 - IY0, bx + IX0, PH + IY0) clip() target() sheet(0)
    SFRONT = R.back SREB = nil SBUILT += 1 SHT = SHT * 0.7 + (gtick - SHT0) * 0.3
  end
end

STAMPQ = {}
SHT, SHT0, gtick = 8, 0, 0
local BQ
local ADAPT, LASTC = 1, 0
function work()
  gtick += 1
  local st = stat(1) ADAPT = mid(0.4, ADAPT * (st > 0.92 and 0.8 or (st < 0.84 and 1.08 or 1)), 1.2)
  if SKIPW then SKIPW = nil return end
  if CLEARBUF then
    if CLEARBUF == true then CLEARBUF = 1 return end
    if CLEARBUF == 1 then CLEARBUF = 2 sheetop("fill", 0, 0, PW, PH * 2, 0)
    else CLEARBUF = false sheet(2) sheetop("fill", 0, PH, PW * 2, PH, 0) sheet(0) end
    return
  end
  if GJOB then step_ground() return end
  local c = (sel * NC + ci) * NR + cj
  if c ~= LASTC and state == "play" and not COVER and BKEY > 0 and (BKEY == 4) == NEG then LASTC = c return end
  while #STAMPQ > 0 do stamp_flat(deli(STAMPQ, 1)) SDIRTY = true end
  local want = AHEAD or light_class(sun_show)
  if NEG and not AHEAD then want = 4 end
  if REB and REB.done and (REB.lt == 4) == NEG then step_rebuild(0) return end
  if REB and REB.lt ~= want then REB = nil DIRTY = true end
  if not REB and (DIRTY or want ~= BKEY) then DIRTY = false start_rebuild(want) end
  local busy = REB and not REB.done
  if (NEG and not AHEAD and want ~= BKEY) or (not NEG and not AHEAD and BKEY == 4) then
    while REB do step_rebuild(999) end busy = false
  end
  if busy and (gtick % 4 > 0 or COVER) then
    step_rebuild(COVER and 13 or ((tally or #drops > 0) and BUD * 0.75 or BUD) * ADAPT)
    return
  end
  if not SREB then
    local p = AHEAD == 1 and 0 or sun_show
    if SDIRTY or (abs(p - SHP) > 0.0015 and (not NEG or AHEAD)) then
      -- SHT is the number of updates that recent casts took. Shadows stay on screen until the next cast ends, so aim at the middle of that time.
      SHT0 = gtick
      start_shadows((state == "play" and not AHEAD) and mid(0, sun_show + SUNV * SHT * 1.5, max(sun_goal, sun_show)) or p)
    end
  end
  if SREB then step_shadows(COVER and 34 or ((tally or #drops > 0) and 14 or 22) * ADAPT) return end
  if not BQ then
    BQ = {}
    for _, lt in ipairs({2, 1, 4, 3}) do for t = 1, 20 do if A[t] and t ~= 14 then for q = 1, NVAR[t] do BQ[#BQ + 1] = {t, (q - 0.5) / NVAR[t], lt} end end end end
  end
  while #BQ > 0 do local e = deli(BQ, 1) if not is_baked(e[1], e[2], e[3]) then bake(e[1], e[2], e[3]) break end end
end

HOR = 27
local WV, NW
local WM = {}
local GL, NG
local STARS
local function build_waves()
  hseed(77)
  local w, h = SCRW, SCRH
  local L, y = {}, HOR + 3
  while y < h do
    local d = (y - HOR) / 212
    local x = hrnd(40) - 20
    while x < w do
      local len = 5 + hrnd(12) + d * 26 * hrnd()
      L[#L + 1] = {x + len, y, len, hrnd()}
      x += len * 2 + 6 + d * 26 + hrnd(12 + d * 60)
    end
    y += 3 + flr(d * 5 + hrnd(1.6))
  end
  NW = #L WV = array(NW * 4, "f32") WM = L
  for q = 0, NW - 1 do local e = L[q + 1] WV[q * 4], WV[q * 4 + 1], WV[q * 4 + 2], WV[q * 4 + 3] = e[1] - e[3], e[2], e[1] + e[3], e[2] end
  NG = (h - HOR) // 2 GL = array(NG * 4, "f32")
  STARS = array(120, "f32") for q = 0, 59 do STARS[q * 2] = hrnd(w) STARS[q * 2 + 1] = hrnd(HOR - 3) end
end
local WQ, GX = 0, -1
local GN = {}
function sea_setup() build_waves() for q = 0, 63 do GN[q] = hrnd() end end
function sky_sea(p)
  local w, h = SCRW, SCRH
  local D, L = NEG and 0 or 7, NEG and 7 or 0
  rectfill(0, 0, w, h, L)
  local sx, sy = sun_xy(p)
  local late, dawn = p > 0.7, p < 0.2
  local function band(y0, y1, pat) fillp(pat) rectfill(0, y0, w, y1, D) fillp() end
  if NEG then
    sx, sy = w / 2, 13
    rectfill(0, 0, w, h, 0)
    drawlist("pset", STARS, 60, 2, 7)
    line(0, HOR, w, HOR, 7)
    circfill(sx, sy, 10, 7) circfill(sx + 5, sy - 3, 8, 0)
  else
    clip(0, 0, w, HOR)
    if p > 0.8 then band(0, 5, T62) band(6, 11, T50) band(12, 17, T37) band(18, 22, T25) band(23, HOR, T12)
    elseif late then band(0, 9, T50) band(10, 18, T37) band(19, HOR, T25)
    elseif dawn then band(0, 9, T25) band(10, 17, T12)
    else band(0, 7, T37) band(8, 15, T25) band(16, HOR, T12) end
    local y = sy + SINK * 22
    circfill(sx, y, 24, 0) fillp(late and T25 or T12) circfill(sx, y, 24, 7) fillp() circfill(sx, y, 16, 0)
    for q = 0, 11 do
      local a = q / 12 + f * 0.0004
      local c, s = cos(a), sin(a)
      line(sx + c * 11, y + s * 11, sx + c * (q % 2 == 0 and 15 or 13), y + s * (q % 2 == 0 and 15 or 13), 7)
    end
    circ(sx, y, 9, 7) circ(sx, y, 8, 7) circfill(sx, y, 7, 0)
    clip()
    line(0, HOR, w, HOR, 7)
    if p > 0.8 then band(HOR + 1, HOR + 28, T87) band(HOR + 29, h, T75)
    elseif late then band(HOR + 1, HOR + 28, T62) band(HOR + 29, h, T50)
    elseif dawn then band(HOR + 1, HOR + 30, T12)
    else band(HOR + 1, HOR + 7, T25) band(HOR + 8, HOR + 30, T12) end
  end
  for _ = 1, 12 do
    local e = WM[WQ + 1]
    local l = e[3] * (0.75 + 0.25 * sin(f * 0.0022 + e[4]))
    if NEG then l *= 0.45 end
    WV[WQ * 4], WV[WQ * 4 + 2] = e[1] - l, e[1] + l
    WQ = (WQ + 1) % NW
  end
  if NEG then drawlist("line", WV, NW // 3, 12, 7) elseif late then drawlist("line", WV, NW, 4, 0) else drawlist("line", WV, NW, 4, 7) end
  if f % 12 == 6 or abs(sx - GX) >= 1 then
    GX = sx
    local ph = f // 12
    for q = 0, NG - 1 do
      local r1, r2 = GN[(q * 7 + ph) % 64], GN[(q * 5 + 3 - ph // 2) % 64]
      local hw = 4 + q * 0.17 + (r1 - 0.5) * (3 + q * 0.16)
      local x = sx + (r2 - 0.5) * (2 + q * 0.1)
      if NEG then hw *= q % 2 == 0 and 0.8 or 0.35 end
      local y = HOR + 1 + q * 2
      GL[q * 4], GL[q * 4 + 1], GL[q * 4 + 2], GL[q * 4 + 3] = x - hw, y, x + hw, y + (NEG and 0 or 1)
    end
  end
  if p < 1.01 and (state ~= "end" or NEG) then drawlist("rectfill", GL, NG, 4, L) end
end
