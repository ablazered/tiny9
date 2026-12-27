COVER, CONFIRM = false, false
local C_PREV = {}
local prev_key = ""
local prev_total, prev_n, prev_r = 0, 0, 1
local fi, fj = 7, 5

function abtn(x, y)
  circfill(x + 4, y + 4, 5, 7) print("A", x + 2, y + 1, 0)
end
local function sfx_tick() sfx{wave = "tri", freq = 700 * (0.95 + rnd(0.1)), ms = 22, vol = 0.12} end
local no_t = 0   -- frames left of the flashing "no" sign after a refused press
local function sfx_buzz() sfx{wave = "saw", freq = 110, slide = -50, ms = 150, vol = 0.3} shake(2, 3) no_t = 16 end

local function plate(x, y, s, neg, big)
  local w = text_width(s)
  if big then
    rectfill(x - w / 2 - 5, y - 9, x + w / 2 + 4, y + 8, 0) rect(x - w / 2 - 3, y - 7, x + w / 2 + 2, y + 6, 7)
    rect(x - w / 2 - 1, y - 5, x + w / 2, y + 4, 7)
    print(s, x + 1, y - 4, 7, "center")
  elseif neg then
    rectfill(x - w / 2 - 4, y - 8, x + w / 2 + 3, y + 7, 0)
    rectfill(x - w / 2 - 2, y - 6, x + w / 2 + 1, y + 5, 7) print(s, x + 1, y - 3, 0, "center")
  else
    rectfill(x - w / 2 - 4, y - 8, x + w / 2 + 3, y + 7, 0) rect(x - w / 2 - 2, y - 6, x + w / 2 + 1, y + 5, 7) print(s, x + 1, y - 3, 7, "center")
  end
end
function plate_z(k)
  local t = BLD[k]
  if t and t > 0 then return LZ + top_of(t) * 0.62 + 7 end
  return LZ + 5
end
local function sgn_s(v) return (v > 0 and "+" or "") .. v end

SINK = 0
function sun_xy(p)
  local lx, ly = sun_vec(p)
  local sx = lx * CW + ly * SK
  local l = hypot(sx, ly * CH) + 0.0001
  return SCRW / 2 + (SCRW / 2 - 84) * sx / max(l, CW * 0.95), 17 - math.sin(3.14159 * p) * 9
end
local function sky_sun(ghost)
  if state ~= "play" and state ~= "night" and state ~= "end" then return end
  if NEG then return end
  local nd = min(mark1 - mark0, 60)
  local sx = sun_xy(sun_show)
  for q = 0, nd do
    local x, y = sun_xy(q / nd)
    if abs(x - sx) > 13 then rectfill(x - 1, y - 1, x + 1, y + 1, 0) pset(x, y, 7) end
  end
  if ghost then
    local x, y = sun_xy(ghost)
    circfill(x, y, 7, 0) circ(x, y, 7, 7) circ(x, y, 6, 7) circ(x, y, 2, 7)
  end
end
local function sky()
  if state == "play" or state == "night" or state == "end" then
    local need = mark1 - mark0
    local mx = sun_xy(1)
    local left = mx < SCRW / 2
    local s = max(0, score - mark0) .. "/" .. need
    local bw = 30 + text_width(s)
    local bx = left and 2 or SCRW - 2 - bw
    rectfill(bx - 2, 0, bx + bw + 2, 22, 0) rect(bx, 2, bx + bw, 20, 7)
    local sx2 = bx + 12
    circ(sx2, 15, 5, 7) rectfill(sx2 - 6, 16, sx2 + 6, 19, 0) line(sx2 - 8, 15, sx2 + 8, 15, 7)
    for q = 0, 4 do local a = 0.06 + q * 0.095 line(sx2 + cos(a) * 7, 15 + sin(a) * 7, sx2 + cos(a) * 9, 15 + sin(a) * 9, 7) end
    print(s, bx + 24, 6, 7)
    if state ~= "end" then
      local dx = left and SCRW - 42 or 2
      rectfill(dx - 2, 0, dx + 40, 22, 0) rect(dx, 2, dx + 36, 20, 7)
      sunicon(dx + 10, 11) print(day, dx + 20, 8, 7)
    end
  end
end

rings = {}
PUFFS = {}
local function shore_y()
  local m = 0
  for k = 0, NC * NR - 1 do
    if TER[k] ~= 0 then for q = 0, 1 do local _, y = P(k % NC, k // NC + q, 0) m = max(m, y) end end
  end
  return m
end
local BM = {}
function beams()
  for k, l in pairs(LAMPS) do
    if SHOWN[k] then
      local a = f * 0.002 + VAR[k]
      for q = 0, 1 do
        local an = a + q * 0.5
        for w = 0, 1 do
          local r, h = 330, w == 0 and 0.02 or 0.01
          BM[1], BM[2] = l[1], l[2]
          BM[3], BM[4] = l[1] + cos(an - h) * r, l[2] + sin(an - h) * r * 0.45
          BM[5], BM[6] = l[1] + cos(an + h) * r, l[2] + sin(an + h) * r * 0.45
          fillp(w == 0 and T75 or T50) polyfill(BM, 7) fillp()
        end
      end
    end
  end
end
local function live_layer()
  for q = #rings, 1, -1 do
    local r = rings[q]
    r.t += 2
    local rr = 4 + r.t * 1.4
    if r.t > 16 then deli(rings, q) else
      drawmode("xor") oval(r.x - rr, r.y - rr * 0.5, r.x + rr, r.y + rr * 0.5, 7) drawmode()
    end
  end
  for k, m in pairs(MILLS) do if SHOWN[k] then sails(m[1], m[2], f * 0.005 + VAR[k], 18) end end
  if not NEG and f % 26 == 0 then
    local list = {}
    for k, c in pairs(CHIMS) do if SHOWN[k] then add(list, c) end end
    if #list > 0 then
      local c = list[flr(rnd(#list)) + 1]
      add(PUFFS, {x = c[1], y = c[2] - 2, t = 0, r = 1.5})
    end
  end
  if VOLC >= 0 and VCRATER and f % 24 == 0 and BLD[VOLC] == 0 then
    add(PUFFS, {x = VCRATER[1], y = VCRATER[2], t = 0, r = 2.5})
  end
  for q = #PUFFS, 1, -1 do
    local p = PUFFS[q]
    p.t += 2
    if p.t > (p.l or 110) then deli(PUFFS, q) else
      local r = p.r * 0.8 + p.t * 0.022
      local x, y = p.x + p.t * (p.vx or 0.12) + sin(p.t / 40) * 1.5, p.y - p.t * (p.vy or 0.28)
      circfill(x, y, r, 0) circ(x, y, r, 7)
      if p.t < 60 then pset(x - r * 0.3, y - r * 0.3, 7) end
    end
  end
  if not SAILER or SAILER.x > 430 then SAILER = {x = -30 - rnd(300), y = rnd(8)} end
  SAILER.x += 0.44
  if not SHORE then SHORE = shore_y() end
  if SHORE + 19 < PH - 10 then
    local bx, by = SAILER.x, min(SHORE + 19 + SAILER.y, PH - 6) + sin(f / 80) * 1
    if bx > -20 then
      local hp = {bx - 9, by - 2, bx + 9, by - 2, bx + 6, by + 2, bx - 6, by + 2}
      polyfill(hp, 0) poly(hp, 7)
      line(bx, by - 2, bx, by - 17, 7)
      local sp = {bx + 1, by - 17, bx + 1, by - 4, bx + 9, by - 4}
      polyfill(sp, 0) poly(sp, 7) line(bx + 3, by - 12, bx + 3, by - 5, 7)
      local sp2 = {bx - 1, by - 15, bx - 1, by - 4, bx - 7, by - 4}
      polyfill(sp2, 0) poly(sp2, 7)
      for q = 1, 3 do line(bx - 12 - q * 4, by + 1 + q % 2, bx - 10 - q * 4, by + 1 + q % 2, 7) end
    end
  end
  for _, g in ipairs(gulls) do
    g.x += g.vx * 2
    if g.x > 410 then g.x = -10 g.y = 40 + rnd(120) end
    local fl = sin(f / 16 + g.ph) * 3
    local y = g.y + sin(f / 150 + g.ph) * 6
    line(g.x - 5, y - fl, g.x - 1, y, 7) line(g.x - 1, y, g.x, y + 1, 7) line(g.x, y + 1, g.x + 1, y, 7) line(g.x + 1, y, g.x + 5, y - fl, 7)
  end
  for _, d in ipairs(drops) do
    local z = d.f < 12 and (1 - ease("inQuad", d.f / 12)) * 40 or 0
    if not SHOWN[d.k] then
      if BLD[d.k] ~= 0 then draw_obj(d.k, z, light_class(sun_show)) end
      local m = MILLS[d.k]
      if m and z == 0 and BLD[d.k] == M_ then sails(m[1], m[2], f * 0.005 + VAR[d.k], 18) end
    end
  end
end

function cell_z(i, j)
  local k = at(flr(i + 0.5), flr(j + 0.5))
  return (k and TER[k] ~= 0) and LZ or 0
end
local function cursor_cell(i, j)
  local z = cell_z(i, j)
  local a, b = P(i, j, z) local c, d = P(i + 1, j, z) local e, g = P(i + 1, j + 1, z) local h, m = P(i, j + 1, z)
  return a, b, c, d, e, g, h, m
end

-- A wide line() or SHAPE_HALO does not work here: the round end of a halo cuts the line drawn before.
local HO = {-1, 0, 1, 0, 0, -1, 0, 1, -2, 0, 2, 0}
function halo_line(x0, y0, x1, y1, w)
  for q = 1, 11, 2 do line(x0 + HO[q], y0 + HO[q + 1], x1 + HO[q], y1 + HO[q + 1], 0) end
  line(x0, y0, x1, y1, 7)
  if w then line(x0, y0 - 1, x1, y1 - 1, 7) end
end
function halo_quad(a, b, c, d, e, g, h, m, w)
  for q = 1, 11, 2 do
    local ox, oy = HO[q], HO[q + 1]
    line(a + ox, b + oy, c + ox, d + oy, 0) line(c + ox, d + oy, e + ox, g + oy, 0)
    line(e + ox, g + oy, h + ox, m + oy, 0) line(h + ox, m + oy, a + ox, b + oy, 0)
  end
  line(a, b, c, d, 7) line(c, d, e, g, 7) line(e, g, h, m, 7) line(h, m, a, b, 7)
  if w then line(a, b - 1, c, d - 1, 7) line(h, m + 1, e, g + 1, 7) line(c + 1, d, e + 1, g, 7) line(a - 1, b, h - 1, m, 7) end
end
function draw_ghost(k)
  local x, y = P(ci, cj, TER[k] ~= 0 and LZ or 0)
  x, y = flr(x), flr(y)
  local t, v, lt = sel, VAR[k], light_class(sun_show)
  if t == R_ then
    local function land(q) return q and (TER[q] ~= 0 or BLD[q] == R_) end
    if not (land(at(ci - 1, cj)) or land(at(ci + 1, cj))) then t = 20 end
  elseif t == D_ then x, y = P(ci, cj, LZ) x, y = flr(x), flr(y) v = 0.2 end
  bake(t, v, lt)
  if not TESTVIEW then sprite_outline(true) end
  pict(t, v, lt, x, y)
  sprite_outline(false)
  if t == M_ and not TESTVIEW then sails(x + 14, y - 30, f * 0.005 + v, 18) end
end
local function draw_preview()
  local k = at(ci, cj)
  local ok = hand[sel] > 0 and valid(sel, ci, cj)
  local key = sel .. ":" .. ci .. ":" .. cj .. ":" .. hand_size()
  if key ~= prev_key then
    prev_key = key
    if ok then
      prev_total, prev_n = score_at(sel, ci, cj, C_PREV)
      prev_r = rule_range(sel)
    end
  end
  fi += (ci - fi) * 0.64 fj += (cj - fj) * 0.64
  if TESTVIEW then
    if ok and not HIDEGHOST then draw_ghost(k) end
    return
  end
  local blink = (f % 40) < 30
  do
    local a, b, c, d, e, g, h, m = cursor_cell(fi, fj)
    if blink and ok then halo_quad(a, b, c, d, e, g, h, m, true) end
  end
  if ok then
    local r = prev_r
    local x0, y0, x1, y1 = max(0, ci - r), max(0, cj - r), min(NC, ci + r + 1), min(NR, cj + r + 1)
    local a, b = P(x0, y0, LZ) local c, d = P(x1, y0, LZ) local e, g = P(x1, y1, LZ) local h, m = P(x0, y1, LZ)
    local function dash(x0, y0, x1, y1)
      local n = max(1, flr(max(abs(x1 - x0), abs(y1 - y0)) / 6))
      for q = 0, n - 1, 1 do
        if q % 2 == 0 then local u0, u1 = q / n, (q + 1) / n halo_line(x0 + (x1 - x0) * u0, y0 + (y1 - y0) * u0, x0 + (x1 - x0) * u1, y0 + (y1 - y0) * u1) end
      end
    end
    halo_quad(a, b, c, d, e, g, h, m)
    if not HIDEGHOST then
      draw_ghost(k)
    end
    for q = 1, #C_PREV, 2 do
      local qk, v = C_PREV[q], C_PREV[q + 1]
      local x, y = P(qk % NC + 0.5, qk // NC + 0.5, plate_z(qk))
      plate(x, y, sgn_s(v), v < 0)
    end
    local tx, ty = P(ci + 0.5, cj + 0.5, 46)
    plate(tx, max(34 - min(VY, 0), ty), sgn_s(prev_total), false, true)
    GHOSTSUN = mid(0, (score + prev_total - mark0) / max(1, mark1 - mark0), 1)
  end
  drawmode("xor")
  local a, b, c, d, e, g, h, m = cursor_cell(fi, fj)
  drawmode()
  local function br(x, y, dx, sx, sy)
    halo_line(x, y, x + dx * 7, y, true) halo_line(x, y, x + sx * 2, y + sy * 4) halo_line(x + 1, y, x + 1 + sx * 2, y + sy * 4)
  end
  if blink or not ok then
    br(a, b, 1, 1, -1) br(c, d, -1, 1, -1) br(e, g, -1, -1, 1) br(h, m, 1, -1, 1)
  end
  if not ok then
    local x, y = P(fi + 0.5, fj + 0.5, max(46, plate_z(k)))
    y = max(34 - min(VY, 0), y)
    if no_t > 0 then no_t -= 1 end
    local bg = no_t % 8 > 3 and 0 or 7
    circfill(x, y, 11, 0) circfill(x, y, 9, 7) circfill(x, y, 7, bg)
    for q = 0, 1 do line(x - 4 + q, y - 4, x + 3 + q, y + 3, 7 - bg) line(x - 4 + q, y + 3, x + 3 + q, y - 4, 7 - bg) end
  end
end

-- Screen position = world position (the 400x240 picture) + VX, VY.
VX, VY = 0, 0
function END_TOP() return SCRH < 200 and SCRH - 62 or SCRH - 94 end
function view_update()
  local tx, ty = flr((SCRW - PW) / 2), flr((SCRH - PH) / 2)
  if state == "play" and (SCRW < PW or SCRH < PH) then
    local x, y = P(ci + 0.5, cj + 0.5, LZ)
    if SCRW < PW then tx = mid(SCRW - PW, flr(SCRW / 2 - x), 0) end
    if SCRH < PH then ty = mid(SCRH - PH, flr(SCRH * 0.55 - y), 0) end
  end
  if state == "end" and SCRH < PH then
    local x, y = P(NC / 2, NR / 2, LZ)
    ty = mid(SCRH - PH, flr(END_TOP() * 0.62 - y), 0)
  end
  if VX0 == nil or abs(tx - VX0) + abs(ty - VY0) > 300 then VX0, VY0 = tx, ty end
  VX0 += (tx - VX0) * 0.3 VY0 += (ty - VY0) * 0.3
  VX, VY = flr(VX0 + 0.5), flr(VY0 + 0.5)
end

PALOPEN = false
local function button_help(s, y)
  if day > 1 or sunsets_total > 0 then return end
  local x = SCRW - 8 - text_width(s)
  rectfill(x - 7, y - 2, SCRW - 1, y + 18, 0) rect(x - 5, y, SCRW - 3, y + 16, 7) print(s, x, y + 4, 7)
end
local function hud()
  if hand[sel] > 0 and not PALOPEN then
    local y = SCRH - 48
    rectfill(0, y, 48, y + 47, 0)
    clip(3, y + 3, 42, 41) pict_icon(sel, 4, y) clip()
    font(2)
    local c = tostr(hand[sel]) rectfill(42 - text_width(c), y + 29, 45, y + 45, 0) print(c, 45, y + 30, 7, "right")
    rect(2, y + 2, 46, y + 45, 7) rect(3, y + 3, 45, y + 44, 7)
    local tt = "★" .. score
    rectfill(49, y + 27, 57 + text_width(tt), y + 47, 0) rect(50, y + 28, 56 + text_width(tt), y + 45, 7) print(tt, 54, y + 30, 7)
    font(0)
  end
  if not PALOPEN then button_help("◄►▲▼ move  Ⓐ build  Ⓑ choose", SCRH - 19) end
  if PALOPEN then
    local list = {}
    for t = 1, NT do if hand[t] > 0 then add(list, t) end end
    local w = #list * 44 + 8
    local x0, y0 = SCRW / 2 - w / 2, SCRH - 60
    rectfill(x0 - 3, y0 - 14, x0 + w + 3, y0 + 55, 0) rect(x0, y0, x0 + w, y0 + 52, 7) rect(x0 + 2, y0 + 2, x0 + w - 2, y0 + 50, 7)
    button_help("◄► choose  Ⓐ take", y0 - 34)
    local n, cx = TN[sel], SCRW / 2
    local hw = text_width(n) // 2
    rectfill(cx - hw - 3, y0 - 12, cx + hw + 2, y0 - 2, 0) print(n, cx, y0 - 10, 7, "center")
    for q, t in ipairs(list) do
      local x = x0 + 6 + (q - 1) * 44
      clip(x, y0 + 4, 40, 44) pict_icon(t, x, y0 + 2) clip()
      rectfill(x + 31, y0 + 38, x + 40, y0 + 47, 0) print(hand[t], x + 33, y0 + 39, 7)
      if t == sel then rect(x - 2, y0 + 4, x + 41, y0 + 48, 7) rect(x - 3, y0 + 3, x + 42, y0 + 49, 7) end
    end
  end
end

function sunicon(x, y)
  circ(x, y, 3, 7) for q = 0, 7 do local a = q / 8 line(x + cos(a) * 4, y + sin(a) * 4, x + cos(a) * 6, y + sin(a) * 6, 7) end
end
function lockicon(x, y)
  circ(x, y - 5, 3, 7) rectfill(x - 4, y - 3, x + 4, y + 4, 7) pset(x, y, 0)
end
local function build_name()
  target(3) clip(0, PH * 2, PW, 48)
  sheet(3) sheetop("fill", 0, PH * 2, PW, 48, 0) sheet(0)
  local s = "SUNDIAL ISLES"
  font(2)
  local x, y = (PW - text_width(s) * 2) // 2 + 1, PH * 2 + 7
  rectfill(x - 4, y, x + text_width(s) * 2 + 1, y + 31, 7)
  for dy = -4, 6, 2 do for dx = -4, 4, 2 do if abs(dx) + abs(dy) < 9 then text_scaled(s, x + dx, y + dy, 2, 7) end end end
  text_scaled(s, x, y, 2, 0) font(0)
  clip() target()
end
local function title_screen()
  sheet(3) sspr(60, PH * 2, 280, 46, flr((SCRW - PW) / 2) + 60, 24) sheet(0)
  local dy, cx, rx = SCRH - PH, SCRW / 2, SCRW - PW
  camera(0, -dy)
  rectfill(0, 184, SCRW - 1, PH - 1, 0) line(0, 184, SCRW - 1, 184, 7) line(0, 186, SCRW - 1, 186, 7)
  local K = KINDS[kind]
  local open = kind_open(kind)
  local nm = K.name
  print("◄", cx - 70, 197, 7) print("►", cx + 64, 197, 7)
  font(2) print(nm, cx, 193, 7, "center") font(0)
  if open then
    print("BEST " .. dget(kind), cx, 212, 7, "center")

    if SAVED and SAVED.k == kind then
      camera(-rx, -dy)
      rectfill(286, 189, 398, 205, 0) rect(286, 189, 398, 205, 7)
      if (f % 60) < 44 then abtn(290, 193) end
      trifill(304, 192, 304, 202, 311, 197, 7)
      sunicon(321, 197) print(SAVED.d, 328, 194, 7) print("★" .. SAVED.s, 346, 194, 7)
      rectfill(286, 208, 398, 224, 0) rect(286, 208, 398, 224, 7)
      circfill(294, 216, 5, 7) print("B", 292, 213, 0)
      ovalfill(304, 213, 326, 221, 0) oval(304, 213, 326, 221, 7) line(315, 211, 315, 219, 7) line(311, 215, 319, 215, 7)
      camera(0, -dy)
    else
      if (f % 60) < 40 then abtn(SCRW - 22, 194) end
    end
  else
    lockicon(cx - 30, 215) sunicon(cx - 12, 214)
    print(sunsets_total .. "/" .. K.need, cx - 4, 211, 7)
  end
  sunicon(cx + 50, 215) print(sunsets_total, cx + 58, 212, 7)
  local nxt
  for t = 1, NT do if TUNLOCK[t] > sunsets_total and (not nxt or TUNLOCK[t] < TUNLOCK[nxt]) then nxt = t end end
  if nxt then
    clip(4, 196 + dy, 40, 42) pict_icon(nxt, 4, 194) clip()
    lockicon(52, 224) sunicon(66, 223) print(TUNLOCK[nxt], 74, 220, 7)
  end
  camera()
end

local function pack_card(x, y, P_, on)
  local cw = min(191, flr(SCRW / 2) - 9)
  local sp = min(46, flr((cw - 46) / 3))
  local n = 0
  for t = 1, NT do if P_[t] and P_[t] > 0 then n += 1 end end
  local rows = (n + 3) // 4
  local h = 6 + rows * 42
  rectfill(x - 2, y - 2, x + cw + 2, y + h + 2, 0)
  rect(x, y, x + cw, y + h, 7)
  if on then for q = -3, -1 do rect(x + q, y + q, x + cw - q, y + h - q, 7) end end
  n = 0
  for t = 1, NT do
    local c = P_[t]
    if c and c > 0 then
      local cx = x + 5 + (n % 4) * sp
      local cy = y + 3 + (n // 4) * 42
      clip(cx, cy, 40, 41) pict_icon(t, cx, cy - 3) clip()
      rectfill(cx + 33, cy + 31, cx + 39, cy + 40, 7) print(c, cx + 34, cy + 32, 0)
      if (hand_seen[t] or 0) == 0 and t ~= H_ then
        rectfill(cx, cy, cx + 6, cy + 28, 0)
        for q = 1, 3 do print(sub("NEW", q, q), cx, cy - 8 + q * 9, 7) end
      end
      n += 1
    end
  end
  return h
end

local function night_screen()
  if phase_t < 30 then return end
  local h = 0
  for q = 1, 2 do local n = 0 for t = 1, NT do if offers[q][t] then n += 1 end end h = max(h, 6 + ((n + 3) // 4) * 42) end
  local y0 = SCRH - 4 - h
  rectfill(0, y0 - 6, SCRW - 1, SCRH - 1, 0) line(0, y0 - 6, SCRW - 1, y0 - 6, 7) line(0, y0 - 4, SCRW - 1, y0 - 4, 7)
  button_help("◄► choose  Ⓐ take", y0 - 26)
  pack_card(4, y0, offers[1], pick == 1)
  pack_card(flr(SCRW / 2) + 4, y0, offers[2], pick == 2)
end

function isle_icon(kd, x, y)
  ovalfill(x + 2, y + 10, x + 38, y + 24, 0) oval(x + 2, y + 10, x + 38, y + 24, 7)
  for q = 4, 36, 4 do line(x + q, y + 27, x + q + 2, y + 27, 7) end
  circfill(x + 13, y + 11, 4, 0) circ(x + 13, y + 11, 4, 7) line(x + 13, y + 15, x + 13, y + 18, 7)
  rectfill(x + 22, y + 9, x + 30, y + 17, 0) rect(x + 22, y + 9, x + 30, y + 17, 7) line(x + 21, y + 9, x + 26, y + 4, 7) line(x + 26, y + 4, x + 31, y + 9, 7)
  local n = KINDS[kd].name
  print(n, x + 20, y + 29, 7, "center")
end

local function end_screen()
  if phase_t < 50 then return end
  dither() fillp() drawmode()
  local short, rx = SCRH < 200, SCRW - PW
  local T = END_TOP()
  rectfill(0, T, SCRW - 1, SCRH - 1, 0) line(0, T, SCRW - 1, T, 7) line(0, T + 2, SCRW - 1, T + 2, 7)
  local K = KINDS[kind_run]
  print(K.name, 8, T + 8, 7)
  local s = tostr(score)
  text_scaled(s, 8, T + 20, short and 2 or 3)
  local b = "BEST " .. dget(kind_run)
  local by = short and T + 40 or T + 56
  print(b, 8, by, 7)
  if best_new and (f % 30) < 20 then
    local nx, ny = short and 14 + text_width(b) or 6, short and by - 1 or T + 68
    rectfill(nx, ny, nx + 52, ny + 10, 7) print("NEW BEST", nx + 2, ny + 1, 0)
  end
  if short then
    local n = tostr(run_sunsets) print(n, 136, T + 11, 7)
    for q = 1, min(run_sunsets, 7) do sunicon(144 + text_width(n) + (q - 1) * 12, T + 14) end
  else
    for q = 1, min(run_sunsets, 9) do sunicon(136 + (q - 1) * 12, T + 14) end
    print(run_sunsets, 246, T + 11, 7)
  end
  for q = 1, 3 do
    local x, y = 146, T + 38 + (q - 1) * 20
    if short then x, y = q == 2 and 190 or 146, q == 3 and T + 51 or T + 32 end
    ch_icon(K.ch[q], x, y, ch_done[q])
  end
  local sp = short and 36 or min(44, (SCRW - 304) \ 2)
  local x0 = short and SCRW - 20 - (2 * sp + 40) or 262 + rx
  local nx1 = x0 + 2 * sp + 40
  local nmax = short and 3 or 6
  local nw = #unlocked_now > nmax and "NEW +" .. (#unlocked_now - nmax) or "NEW"
  if #unlocked_now > 0 then rectfill(x0, T + 4, nx1, T + 13, 7) print(nw, (x0 + nx1) / 2, T + 5, 0, "center") end
  for q, u in ipairs(unlocked_now) do
    if q <= nmax then
      local x, y = x0 + ((q - 1) % 3) * sp, T + 23 + ((q - 1) // 3) * 36
      if u[1] == "t" then clip(x, y - 4, 40, 36) pict_icon(u[2], x, y - 10) clip()
      else isle_icon(u[2], x, y - 6) end
    end
  end
  if phase_t > 80 and (f % 50) < 42 then
    local ax = short and SCRW - 11 or 380 + rx
    circfill(ax, SCRH - 18, 9, 7) print("A", ax - 2, SCRH - 21, 0)
  end
end

function ch_icon(c, x, y, done)
  local w = 0
  if c[1] == "day" then
    circ(x + 4, y, 3, 7) for m = 0, 7 do local a = m / 8 line(x + 4 + cos(a) * 4, y + sin(a) * 4, x + 4 + cos(a) * 5, y + sin(a) * 5, 7) end
    w = print(c[2], x + 11, y - 4, 7) - x
  elseif c[1] == "count" and sunsets_total < TUNLOCK[c[2]] then
    lockicon(x + 4, y) sunicon(x + 16, y) w = print(TUNLOCK[c[2]], x + 23, y - 4, 7) - x
  elseif c[1] == "count" then
    clip(x - 2, y - 11, 30, 21) pict_icon(c[2], x - 7, y - ((c[2] == M_ or c[2] == L_) and 14 or 31)) clip()
    print("x" .. c[3], x + 29, y - 4, 7) w = 29 + 12
  else
    w = print("★" .. c[2], x, y - 4, 7) - x
  end
  rect(x - 11, y - 4, x - 4, y + 3, 7)
  if done then line(x - 10, y - 3, x - 5, y + 2, 7) line(x - 5, y - 3, x - 10, y + 2, 7) end
  return w
end
function ch_row(kd, x, y, flags)
  local K = KINDS[kd]
  for q = 1, 3 do
    local w = ch_icon(K.ch[q], x + 11, y, flags[q])
    x += w + 22
  end
end
ch_banner = 0
function check_challenges()
  local K = KINDS[kind_run]
  for q = 1, 3 do
    if not ch_done[q] and challenge_done(K.ch[q]) then
      ch_done[q] = true ch_banner = 120 ch_last = q
      jingle("pickup")
    end
  end
end

function check_after()
  if score >= mark1 then
    phase = "dusk" sun_goal = 1 jingle("level")
    AHEAD = 4 NIGHTLIT = 0.1
  elseif not can_play() then
    phase = "lastdusk" SINK = 0 AHEAD = 4 NIGHTLIT = 0.1
  else
    phase = "idle"
  end
end

function go_night()
  NEG = true invert(true) NIGHTLIT = 0.1 AHEAD = nil
  run_sunsets += 1
  offers = make_offers(day + 1) pick = 1
  state = "night" phase_t = 0
  music(data("night.xm"), true)
end

function go_day()
  local P_ = offers[pick]
  for t = 1, NT do if P_[t] then hand[t] += P_[t] hand_seen[t] = (hand_seen[t] or 0) + 1 end end
  if kind_run == 2 then grow_trees(3) end
  NEG = false invert(false) AHEAD = nil DIRTY = kind_run == 2 SDIRTY = true
  day += 1
  mark0 = mark1 mark1 = mark0 + day_inc(day)
  sun_show = 0 sun_goal = progress()
  state = "play" phase = "idle"
  if hand[sel] == 0 then sel = next_type(sel, 1) end
  if not BOT then save_run() end
  if not can_play() then phase = "lastdusk" SINK = 0 end
  music(data(day % 2 == 0 and "day2.xm" or "day1.xm"), true)
end

function go_end()
  SINK = 0
  clear_run()
  NEG = true invert(true) NIGHTLIT = 0.1 AHEAD = nil
  state = "end" phase_t = 0
  local before = sunsets_total
  sunsets_total += run_sunsets
  local bits = dget(10 + kind_run)
  for q = 1, 3 do
    if ch_done[q] and (bits >> (q - 1)) & 1 == 0 then bits |= 1 << (q - 1) sunsets_total += 2 end
  end
  dset(10 + kind_run, bits)
  dset(0, sunsets_total)
  best_new = score > dget(kind_run)
  if best_new then dset(kind_run, score) end
  unlocked_now = {}
  for t = 1, NT do if TUNLOCK[t] > before and TUNLOCK[t] <= sunsets_total then add(unlocked_now, {"t", t}) end end
  for kd = 1, #KINDS do if KINDS[kd].need > before and KINDS[kd].need <= sunsets_total then add(unlocked_now, {"k", kd}) end end
  music(data("final.xm"), true)
end

function begin_title()
  state = "title"
  SAVED = read_run()
  if SAVED then kind = SAVED.k end
  NEG = false invert(false) SDIRTY = true
  local kd = kind
  GENJOB = coroutine.create(function() new_island(kd, 100 + kd * 7 + flr(rnd(50))) end)
  sun_show = 0.1
  music(data("title.xm"), true)
end

function _init()
  SCRW, SCRH = width(), height()
  noise_seed(4)
  sunsets_total = dget(0)
  hand_seen = {}
  srand(11)
  local y = 1 while y < 218 do rnd(20) y += 2 + flr(y / 218 * 3.5) end
  NAMEQ = true
  begin_title()
end

local tally_t = 0
function upd_play()
  update_sun()
  for _, d in ipairs(drops) do
    d.f += 2
    if d.f == 12 then
      local x, y = P(d.k % NC + 0.5, d.k // NC + 0.5, LZ)
      for q = 0, 5 do add(PUFFS, {x = x + cos(q / 6) * 10, y = y + sin(q / 6) * 4, t = 0, r = 2, l = 26, vx = cos(q / 6) * 0.5, vy = 0.1}) end
      add(rings, {x = x, y = y, t = 0})
      sfx{wave = "noise", freq = 180, ms = 70, vol = 0.35}
      shake(1, 2)
    end
  end
  for q = #drops, 1, -1 do if drops[q].f > 12 and SHOWN[drops[q].k] then deli(drops, q) end end
  if tally then
    tally.t += 2
    local step = flr(tally.t / 5)
    -- One plate every 5/60 s. t grows by 2 per update, so the test is true when t passes a multiple of 5.
    if tally.t % 5 < 2 and tally.t - tally.t % 5 > 10 and step - 2 < #tally.C / 2 then
      local q = (step - 2) * 2 + 1
      local v = tally.C[q + 1]
      if v then
        if v > 0 then sfx{wave = "sq25", freq = 440 * 1.06 ^ min(step, 16), ms = 70, vol = 0.22}
        else sfx{wave = "tri", freq = 200, slide = -60, ms = 90, vol = 0.3} end
      end
    end
    if tally.t > 14 + #tally.C / 2 * 5 then
      score += tally.pts
      local x, y = P(tally.i + 0.5, tally.j + 0.5, 40)
      sfx("coin")
      if tally.pts >= 8 then shake(2, 3) end
      tally = nil
      check_challenges()
      if not BOT then save_run() end
      sun_goal = progress()
      check_after()
    end
    return
  end
  if phase == "lastdusk" then
    SINK = min(1, SINK + 0.024)
    if SINK >= 1 and not transitioning() then transition("fade", 30, go_end) phase = "wait" end
    return
  end
  if phase == "dusk" or phase == "lastdusk" then
    if sun_show > 0.995 and not transitioning() then
      if phase == "dusk" then transition("fade", 25, go_night) else transition("fade", 30, go_end) end
      phase = "wait"
    end
    return
  end
  if phase ~= "idle" or transitioning() then return end
  if BOT then
    local types = {}
    for t = 1, NT do if hand[t] > 0 then add(types, t) end end
    local bt, bi, bj = best_move(types)
    if bt then sel, ci, cj = bt, bi, bj end
  end
  if PALOPEN then
    if btnp(0) then sel = next_type(sel, -1) sfx_tick() end
    if btnp(1) then sel = next_type(sel, 1) sfx_tick() end
    if btnp(4) or btnp(5) then PALOPEN = false sfx{wave = "sq25", freq = 620, ms = 40, vol = 0.18} prev_key = "" end
    return
  end
  if btnp(5) then PALOPEN = true sfx{wave = "sq25", freq = 520, ms = 40, vol = 0.18} return end
  if btnp(0, 7, 2) and ci > 0 then ci -= 1 sfx_tick() end
  if btnp(1, 7, 2) and ci < NC - 1 then ci += 1 sfx_tick() end
  if btnp(2, 7, 2) and cj < NR - 1 then cj += 1 sfx_tick() end
  if btnp(3, 7, 2) and cj > 0 then cj -= 1 sfx_tick() end
  if btnp(4, -1) or BOT then           -- No key repeat: a held Ⓐ would repeat the buzz and the screen shake of a refused press.
    if hand[sel] > 0 and valid(sel, ci, cj) then
      local pts, C = place(sel, ci, cj)
      hand[sel] -= 1
      tally = {t = 0, pts = pts, C = C, i = ci, j = cj}
      if hand[sel] == 0 then sel = next_type(sel, 1) end
      prev_key = ""
      if not BOT then hop_free() end
    else
      sfx_buzz()
    end
  end
end

function hop_free()
  SKIPW = true
  if hand[sel] <= 0 then return end
  local bi, bj, bs = nil, nil, -999
  local C = {}
  for j = max(0, cj - 3), min(NR - 1, cj + 3) do
    for i = max(0, ci - 3), min(NC - 1, ci + 3) do
      if valid(sel, i, j) then
        local v = score_at(sel, i, j, C) - 0.1 * (abs(i - ci) + abs(j - cj))
        if v > bs then bi, bj, bs = i, j, v end
      end
    end
  end
  if bi then ci, cj = bi, bj end
end
STATMAX, STATSUM, STATN = 0, 0, 0
GENJOB = nil
function _update()
  f += 2
  if GENJOB then
    for _ = 1, 2 do
      if GENJOB then
        local ok, err = coroutine.resume(GENJOB)
        if not ok then printh("gen: " .. tostr(err)) GENJOB = nil end
        if GENJOB and coroutine.status(GENJOB) == "dead" then GENJOB = nil end
      end
    end
    return
  end
  local st = stat(1)
  if STATLOG2 then add(STATLOG2, flr(st * 333) / 10 .. (REB and ("r" .. REB.pos) or "") .. (SREB and ("s" .. SREB.pos) or "") .. (#drops > 0 and "d" or "") .. (DIRTY and "D" or "")) end
  STATMAX = max(STATMAX, st) STATSUM += st STATN += 1
  if STATLOG and st > 0.9 then add(STATLOG, flr(st * 333) / 10 .. ":" .. (tally and "T" or "") .. (REB and "R" or "") .. (#drops) .. (GJOB and "G" or "") .. phase) end
  phase_t += 2
  if state == "title" then
    sun_show = (f % 1200) / 1200
    for _, d in ipairs(drops) do d.f += 2 end
    for q = #drops, 1, -1 do if drops[q].f > 12 and SHOWN[drops[q].k] then deli(drops, q) end end
    if f % 40 == 0 and not transitioning() and not REB and not GJOB and not COVER then
      SKIPW = true local bt, bi, bj = best_move(unlocked_types(), 8)
      if bt then place(bt, bi, bj) title_miss = 0 else
        title_miss = (title_miss or 0) + 1
        if title_miss > 12 then title_miss = 0 GENJOB = coroutine.create(function() new_island(kind, flr(rnd(9999))) end) end
      end
    end
    if CONFIRM then
      if btnp(4) then CONFIRM = false jingle("start") transition("iris", 15, start_run)
      elseif btnp(5) then CONFIRM = false sfx_tick() end
    elseif not transitioning() and not COVER then
      local d = (btnp(1) and 1 or 0) - (btnp(0) and 1 or 0)
      if d ~= 0 then
        kind = (kind - 1 + d) % #KINDS + 1
        sfx_tick()
        local kd = kind
        GENJOB = coroutine.create(function() new_island(kd, 100 + kd * 7 + flr(rnd(50))) end)
      end
      local saved = SAVED and SAVED.k == kind
      if btnp(5) and kind_open(kind) then
        if saved then CONFIRM = true sfx{wave = "sq25", freq = 440, ms = 60, vol = 0.2}
        else jingle("start") transition("iris", 15, start_run) end
      end
      if btnp(4) then
        if saved then local sv = SAVED jingle("start") transition("iris", 15, function() resume_run(sv) end)
        elseif kind_open(kind) then jingle("start") transition("iris", 15, start_run) else sfx_buzz() end
      end
    end
  elseif state == "play" then
    upd_play()
  elseif state == "night" then
    if NIGHTLIT < 0.8 then NIGHTLIT += 0.008 if f % 20 == 0 then DIRTY = true sfx{wave = "tri", freq = 1300 + rnd(500), ms = 18, vol = 0.06} end end
    if phase_t > 40 and not transitioning() then
      if btnp(0) or btnp(1) then pick = 3 - pick sfx_tick() end
      if btnp(4) or (BOT and phase_t > 60) then sfx("powerup") AHEAD = 1 transition("fade", 25, go_day) end
    end
  elseif state == "end" then
    if NIGHTLIT < 0.8 then NIGHTLIT += 0.008 if f % 20 == 0 then DIRTY = true end end
    if phase_t > 80 and not transitioning() and btnp(4) then transition("iris", 15, begin_title) end
  end
end

function _draw()
  cls(0)
  if NAMEQ then NAMEQ = false build_name() elseif NAMEQ == false then NAMEQ = nil sea_setup() elseif COVER and NICON ~= sunsets_total then NICON = sunsets_total for t = 1, NT do if TUNLOCK[t] > NICON then bake(t, 0.1, 2) break end end end
  if DBGF then DBGF() DBGF = nil end
  if not GENJOB and not (state == "title" and transitioning() and not COVER) then work() end
  if COVER then
    if not GENJOB and not GJOB and BUILT > (COVER_B or 0) and SBUILT > (COVER_S or 0) and #STAMPQ == 0 and not CLEARBUF then
      COVER = false transition_uncover("fade", 7)
    else
      for t = 1, NT do if hand[t] > 0 and not is_baked(t, 0.1, 2) then bake(t, 0.1, 2) break end end
      cls(0)
      local a0 = f * 0.004
      local cx, cy = SCRW / 2, SCRH / 2
      local nm = "SUNDIAL ISLES"
      font(2) print(nm, cx, cy + 34, 7, "center") font(0)
      circ(cx, cy, 9, 7) circfill(cx, cy, 5, 7)
      for q = 0, 11 do local a = a0 + q / 12 line(cx + cos(a) * 12, cy + sin(a) * 12, cx + cos(a) * (q % 2 == 0 and 20 or 16), cy + sin(a) * (q % 2 == 0 and 20 or 16), 7) end
      return
    end
  end
  if TESTVIEW then
    show_ground(SFRONT * PW, PH) show_town()
    if state == "play" and phase == "idle" and not tally then draw_preview() end
    return
  end
  view_update()
  camera(-VX, -VY)
  camera() sky_sea(sun_show) sky_sun(GHOSTSUN) camera(-VX, -VY)
  GHOSTSUN = nil
  if NEG then show_ground(PW, 0) else show_ground(SFRONT * PW, PH) end
  if NEG then beams() end
  show_town()
  live_layer()
  if state == "play" and phase == "idle" and not tally and not PALOPEN then draw_preview() end
  if tally then
    for q = 1, min(#tally.C, (flr(tally.t / 5) - 1) * 2), 2 do
      local qk, v = tally.C[q], tally.C[q + 1]
      local x, y = P(qk % NC + 0.5, qk // NC + 0.5, plate_z(qk))
      plate(x, y - 3, sgn_s(v), v < 0)
    end
    local x, y = P(tally.i + 0.5, tally.j + 0.5, 50)
    plate(x, max(34 - min(VY, 0), y - min(10, tally.t)), sgn_s(tally.pts), false, true)
  end
  camera()
  if state ~= "title" then
    sky()
  end
  if ch_banner > 0 and state == "play" then
    ch_banner -= 2
    local c = KINDS[kind_run].ch[ch_last]
    rectfill(2, 38, 102, 66, 0) rect(4, 40, 100, 64, 7) rect(6, 42, 98, 62, 7)
    ch_icon(c, 26, 52, (f % 20) < 14)
  end
  if state == "title" then title_screen()
    if CONFIRM then
      camera(PW // 2 - SCRW / 2, PH // 2 - SCRH / 2)
      rectfill(PW // 2 - 80, 84, PW // 2 + 80, 150, 0) rect(122, 86, 278, 148, 7) rect(124, 88, 276, 146, 7)
      rectfill(140, 98, 180, 122, 0) rect(140, 98, 180, 122, 7) trifill(154, 103, 154, 117, 166, 110, 7)
      line(136, 96, 184, 124, 7) line(136, 97, 184, 125, 7) line(184, 96, 136, 124, 7) line(184, 97, 136, 125, 7)
      print("►", 192, 106, 7)
      ovalfill(214, 102, 262, PH // 2, 0) oval(214, 102, 262, PH // 2, 7) line(238, 104, 238, 118, 7) line(231, 111, 245, 111, 7)
      abtn(150, 130) line(162, 134, 165, 137, 7) line(165, 137, 171, 130, 7)
      circfill(234, 134, 5, 7) print("B", 232, 131, 0) line(244, 130, 250, 137, 7) line(250, 130, 244, 137, 7)
      camera()
    end
  else
    if state == "play" then hud() end
    if state == "night" then night_screen() elseif state == "end" then end_screen() end
  end
end
