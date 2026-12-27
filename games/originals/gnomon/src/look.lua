-- Drawing. The still parts are painted once into sheet 1. Each frame copies them and draws over the copy.

WIN_END = 112
local seed = 1
local function R(n) seed = (seed * 1103515 + 12345) % 2147483 return seed % n end
local CAT = {sprite{
  "..............#....#....",
  "..............##..##....",
  "..............######....",
  ".............########...",
  "....########.#o##o###...",
  "..###################...",
  ".####################...",
  ".###################....",
  "####################....",
  "##.###############......",
  "##..##..##..##.###......",
}, sprite{
  "..............#....#....",
  "..............##..##....",
  "..............######....",
  ".............########...",
  "....########.########...",
  "..###################...",
  ".####################...",
  ".###################....",
  ".###################....",
  "...###############......",
  "....##..##..##.###......",
}}
local BIRD = {sprite{
  "........###..",
  ".......##o##.",
  ".......#####o",
  "....#######..",
  "..#########..",
  "####.#####...",
  "##....###....",
  "......#.#....",
  "......#.#....",
}, sprite{
  "##.......##..",
  ".###....###..",
  "..####.####..",
  "...########..",
  "#..#########o",
  "##########o..",
  "...#####.....",
  ".............",
  ".............",
}, sprite{
  ".............",
  ".............",
  ".........###.",
  "#...########o",
  "###########..",
  "..########...",
  ".#######.....",
  "####.........",
  "##...........",
}}
local LEAF = {sprite{"..##", ".###", "###.", "#..."}, sprite{"....", "####", ".##.", "...."}, sprite{"##..", "###.", ".###", "...#"}}

function make_stone()
  cls(0)
  seed = 5
  for k = 0, 5 do
    local x = k * (CW + 2)
    local old = k < 3
    fillp(old and 0x5A5A or 0x7D7D) rectfill(x, 0, x + CW, CZ, 7) fillp()
    line(x + 1, 1, x + CW - 1, 1, 0) line(x + 1, 1, x + 1, CZ - 1, 0)
    for i = 1, old and 5 or 3 do
      local a, b = x + 4 + R(CW - 9), 3 + R(max(1, CZ - 7))
      line(a, b, a + 3, b + 2, old and 0 or 7)
    end
    if old then
      local a = x + 6 + R(CW - 12)
      line(a, 0, a - 2, CZ // 2, 7) line(a - 2, CZ // 2, a + 1, CZ - 2, 7)
      line(a + 1, 0, a - 1, CZ // 2, 0)
    end
    rect(x, 0, x + CW, CZ, 7)
  end
  for k = 0, 2 do
    local x, y = k * (CW + 2), CZ + 2
    for i = 1, 7 do local a, b = x + 4 + R(CW - 8), y + 3 + R(CH - 6) line(a, b, a + R(3), b, 7) end
    line(x + 3, y + CH - 3, x + CW - 3, y + CH - 3, 7)
    line(x + CW - 3, y + 4, x + CW - 3, y + CH - 3, 7)
  end
  sheet(2, 6 * (CW + 2), CZ + CH + 4) grab(2, 0, 0, 0, 0, 6 * (CW + 2), CZ + CH + 4) sheet(0)
  cls(0)
end

local function tuft(x, y)
  line(x, y, x - 2, y - 3, 7) line(x, y, x, y - 4, 7) line(x, y, x + 2, y - 3, 7)
end
local function seam(x0, y0, x1, y1)
  local n = 4
  local px, py = x0, y0
  for i = 1, n do
    local x, y = x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n
    if i < n then if x0 == x1 then x += R(3) - 1 else y += R(3) - 1 end end
    if R(9) > 0 then line(px, py, x, y, 7) end
    px, py = x, y
  end
end
local function paint_back(y)
  for i = 0, 2 do
    local x = W * (0.12 + 0.36 * i) + R(20)
    local r = W * 0.17 + R(20)
    ovalfill(x - r, WY - 9 - R(4), x + r, WY + 20, 0)
    oval(x - r, WY - 9, x + r, WY + 20, 7)
  end
  for i = 0, 3 do
    local x = ({0.055, 0.1, 0.9, 0.95})[i + 1] * W
    local h = 14 + R(6)
    ovalfill(x - 4, WY - h, x + 4, WY + 6, 7)
  end
  rectfill(0, WY, W, y, 0)
  fillp(0x7FDF) rectfill(0, WY + 7, W, y, 7) fillp()
  line(0, WY, W, WY, 7) line(0, WY + 5, W, WY + 5, 7) line(0, WY + 6, W, WY + 6, 7)
  local x = -R(20)
  while x < W do x += 30 + R(16) line(x, WY, x, WY + 5, 7) end
  local row, ch = 0, 8
  for yy = WY + 6, y - 5, ch do
    x = -R(30)
    line(0, yy + ch, W, yy + ch, 7)
    while x < W do
      x += 18 + R(14)
      line(x, yy, x, yy + ch, 7)
      if R(4) == 0 then fillp(0x7D7D) rectfill(x + 1, yy + 1, x + 14, yy + ch - 1, 7) fillp() end
    end
  end
  for i = 0, 5 do
    local a = i % 2 == 0 and R(W // 6) or W - R(W // 6)
    for k = 1, 16 do local r = R(3) circfill(a + R(22) - 11, WY + 4 + R(1 + (k * 5) % max(4, y - WY - 6)), r // 2 + 1, 7) end
  end
end
local function paint_ground(y)
  rectfill(0, y, W, H, 0)
  fillp(0x7D7D) rectfill(0, y, W, y + 3, 7) fillp()
  for i = 1, W * (H - y) // 420 do
    local a, b = R(W), y + 8 + R(max(1, H - y - 8))
    if R(3) == 0 then tuft(a, b) elseif R(2) == 0 then line(a, b, a + 1, b, 7) else oval(a, b, a + 3, b + 2, 7) end
  end
end

function paint_court()
  cls(0)
  seed = LV * 977 + 13
  local x1, y1 = OX + GW * CW, OY + GH * CH
  paint_back(OY - 8) paint_ground(OY - 8)
  rectfill(OX - 8, OY - 8, x1 + 8, y1 + 15, 0)
  fillp(0x5A5A) rectfill(OX - 7, y1 + 7, x1 + 7, y1 + 14, 7) fillp()
  rect(OX - 7, OY - 7, x1 + 7, y1 + 14, 7) rect(OX - 7, OY - 7, x1 + 7, y1 + 7, 7)
  for x = OX - 7 + CW, x1, CW + CW // 2 do
    line(x, OY - 7, x, OY - 1, 7) line(x + 9, y1 + 1, x + 9, y1 + 14, 7)
  end
  for y = OY + CH, y1 - 4, CH + CH // 2 do line(OX - 7, y, OX - 1, y, 7) line(x1 + 1, y + 7, x1 + 7, y + 7, 7) end
  rect(OX - 1, OY - 1, x1 + 1, y1 + 1, 7)
  for y = 0, GH - 1 do for x = 0, GW - 1 do
    local px, py = OX + x * CW, OY + y * CH
    if x > 0 then seam(px, py, px, py + CH) end
    if y > 0 then seam(px, py, px + CW, py) end
    local plate = NO[key(x, y)] and LEVELS[LV][y + 1]:sub(x + 1, x + 1) ~= "#"
    if not plate then
      local k = R(9)
      if k == 0 then
        local a = px + 5 + R(CW - 10)
        line(a, py, a + 3, py + CH // 3, 7) line(a + 3, py + CH // 3, a - 2, py + CH * 2 // 3, 7)
        line(a + 3, py + CH // 3, a + 9, py + CH // 2, 7)
      elseif k == 1 then
        line(px + CW - 8, py, px + CW, py + 6, 7)
      elseif k < 5 then
        for i = 1, 4 do pset(px + 4 + R(CW - 8), py + 4 + R(CH - 7), 7) end
      end
    end
    if x > 0 and y > 0 and R(4) == 0 then tuft(px + R(5) - 2, py + 1) end
  end end
  for y = 0, GH - 1 do for x = 0, GW - 1 do
    if NO[key(x, y)] and LEVELS[LV][y + 1]:sub(x + 1, x + 1) == "#" then
      local x0, y0 = OX + x * CW, OY + y * CH
      rectfill(x0 + 1, y0 + 1, x0 + CW - 1, y0 + CH - 1, 0) rect(x0 + 2, y0 + 2, x0 + CW - 2, y0 + CH - 2, 7)
      for i = 1, CW * CH // 26 do
        local a, b = x0 + 4 + R(CW - 10), y0 + 4 + R(CH - 9)
        oval(a, b, a + 2 + R(2), b + 2, 7)
      end
    end
  end end
  for _, p in ipairs(P) do
    local px, py = center(p)
    disc(px, py, 0.47, 0)
  end
  sheet(1, W, H) grab(1, 0, 0, 0, 0, W, H) sheet(0)
  cls(0)
  for i = 0, 1 do
    local px, py = CW // 2 + i * (CW + 2), CH // 2
    if i == 1 then
      ring(px, py, 0.17)
      for k = 0, 11 do
        local a = k * TAU / 12
        line(px + cos(a) * 0.24 * CW, py + sin(a) * 0.24 * CH, px + cos(a) * 0.4 * CW, py + sin(a) * 0.4 * CH, 7)
      end
    else
      ring(px, py, 0.43) ring(px, py, 0.4) ring(px, py, 0.22)
      for k = 0, 11 do
        local a = k * TAU / 12
        line(px + cos(a) * 0.3 * CW, py + sin(a) * 0.3 * CH, px + cos(a) * 0.4 * CW, py + sin(a) * 0.4 * CH, 7)
      end
      line(px, py, px, py - 0.18 * CH, 7)
    end
  end
  sheet(3, 2 * (CW + 2), CH + 2) grab(3, 0, 0, 0, 0, 2 * (CW + 2), CH + 2) sheet(0)
  cls(0)
  CATX = nil
  for k = 0, GW - 2 do
    local x = (LV * 4 + k) % (GW - 1)
    local free = true
    for y = 0, 2 do if BT[key(x, y)] > 0 or BT[key(x + 1, y)] > 0 then free = false end end
    if free then CATX = OX + x * CW + 6 break end
  end
  BIRDX, BIRDT = (LV % 2 == 0) and OX - 26 or W - OX + 12, 0
end

local function draw_sun(high)
  local e = abs(U) / UMAX
  local sx, sy = W / 2 - U / UMAX * (W / 2 - 24), high or 15 + e * e * (WY - 14)
  clip(0, 0, W, WY)
  if e > 0.55 then
    for i = 0, floor((e - 0.55) * 14) do
      local y = WY - 3 - i * 3
      fillp(i % 2 == 0 and 0x3C3C or 0xC3C3) line(0, y, W, y, 7) fillp()
    end
  end
  circfill(sx, sy, 9, 0) circ(sx, sy, 7, 7) circ(sx, sy, 6, 7)
  for i = 0, 11 do
    local a = i * TAU / 12 + T * 0.004
    line(sx + cos(a) * 10, sy + sin(a) * 10, sx + cos(a) * 13, sy + sin(a) * 13, 7)
  end
  clip()
  return sx, sy
end

local function solid(s)
  local x, y = OX + s[1] * CW, OY + s[2] * CH
  if s[3] == 2 and s[5] == 1 then
    for i = 0, 1 do
      local a = x + i * (CW - 5)
      rectfill(a, y + CH - 2 * CZ, a + 5, y + CH, 0)
      fillp(0x5A5A) rectfill(a, y + CH - 2 * CZ, a + 5, y + CH, 7) fillp()
      rect(a, y + CH - 2 * CZ, a + 5, y + CH, 7)
    end
  end
  local top, bot = y - s[4] * CZ, y + CH - s[3] * CZ
  rectfill(x, top + CH, x + CW, bot, 0)
  sheet(2)
  for z = 0, s[4] - s[3] - 1 do
    sspr(((s[1] * 2 + s[2] + z) % 3 + (s[5] == 2 and 3 or 0)) * (CW + 2), 0, CW + 1, CZ + 1, x, bot - (z + 1) * CZ)
  end
  rectfill(x, top, x + CW, top + CH, 0)
  sspr((s[1] + s[2]) % 3 * (CW + 2), CZ + 2, CW + 1, CH + 1, x, top)
  sheet(0)
  clip(x, top, CW + 1, CH + 1)
  for i = 1, #s[6] do
    local o = s[6][i]
    local d = o[4] - s[4]
    if abs(s[1] - o[1]) < abs(U) * d + 1 then shadow(o, s[4]) polyfill(Q, 7) end
  end
  if s[5] == 2 then
    drawmode("xor") rect(x + 6, top + 5, x + CW - 6, top + CH - 6, 7) drawmode("ink")
  end
  clip()
  rect(x, top, x + CW, top + CH, 7)
end

local function label(t, x, y)
  rectfill(x - 2, y - 2, x + text_width(t) + 1, y + 9, 0) print(t, x, y, 7)
end

local function hour(i) return TAU / 2 * (0.94 - 0.88 * (i - 1) / (#LEVELS - 1)) end
function dial_u(i) return mid(-UMAX, cos(hour(i)) / max(0.2, sin(hour(i))) * 0.9, UMAX) end
local function dial_marks(cx, cy, rx, ry, pick)
  for i = 0, 40 do
    local a, b = i * TAU / 82, (i + 1) * TAU / 82
    for r = 0, 1 do line(cx + cos(a) * (rx - r * 3), cy + sin(a) * (ry - r * 2), cx + cos(b) * (rx - r * 3), cy + sin(b) * (ry - r * 2), 7) end
  end
  line(cx - rx, cy, cx + rx, cy, 7)
  for i = 1, #LEVELS do
    local a = hour(i)
    line(cx + cos(a) * rx * 0.3, cy + sin(a) * ry * 0.3, cx + cos(a) * rx, cy + sin(a) * ry, 7)
  end
  for i = 0, 20 do
    local a, b = i * TAU / 42, (i + 1) * TAU / 42
    line(cx + cos(a) * rx * 0.3, cy + sin(a) * ry * 0.3, cx + cos(b) * rx * 0.3, cy + sin(b) * ry * 0.3, 7)
  end
end
-- a: shadow direction. k: shadow length, 0 to 1. z: how far the gnomon stands out of the ground, 0 to 1.
local function gnomon(cx, cy, rx, ry, a, k, z)
  local h = ry * 0.62 * z
  if k > 0 then
    local x, y = cx + cos(a) * rx * k, cy + sin(a) * ry * k
    local nx, ny = -sin(a) * 7, cos(a) * 4
    polyfill({cx - nx, cy - ny, cx + nx, cy + ny, x + nx * 0.15, y + ny * 0.25, x - nx * 0.15, y - ny * 0.25}, 7)
  end
  rectfill(cx - 9, cy - 3, cx + 9, cy + 3, 0) rect(cx - 9, cy - 3, cx + 9, cy + 3, 7)
  if h > 2 then
    polyfill({cx - 7, cy, cx + 7, cy, cx, cy - h}, 0)
    fillp(0x5A5A) polyfill({cx, cy, cx + 7, cy, cx, cy - h}, 7) fillp()
    poly({cx - 7, cy, cx + 7, cy, cx, cy - h}, 7)
  end
end

local function win_dial(cx, cy, rx, ry, q)
  local a, b = (rx + 16) * q, (ry + 10) * q
  ovalfill(cx - a, cy - b * 0.2, cx + a, cy + b, 0) oval(cx - a, cy - b * 0.2, cx + a, cy + b, 7)
end

local DX, DY, DR, DV
function paint_title()
  cls(0)
  seed = 41
  local y = floor(H * 0.42)
  local wy = WY
  WY = floor(H * 0.27)
  paint_back(y) paint_ground(y)
  WY = wy
  DX, DY, DR, DV = W // 2, y + floor(H * 0.09), floor(min(W * 0.43, H * 0.72)), floor(H * 0.38)
  local a, b = DR + 18, DV + 8
  ovalfill(DX - a, DY - b * 0.22 + 9, DX + a, DY + b + 9, 0)
  fillp(0x5A5A) ovalfill(DX - a, DY - b * 0.22 + 9, DX + a, DY + b + 9, 7) fillp()
  oval(DX - a, DY - b * 0.22 + 9, DX + a, DY + b + 9, 7)
  ovalfill(DX - a, DY - b * 0.22, DX + a, DY + b, 0) oval(DX - a, DY - b * 0.22, DX + a, DY + b, 7)
  oval(DX - a + 4, DY - b * 0.22 + 2, DX + a - 4, DY + b - 3, 7)
  dial_marks(DX, DY, DR - 26, DV - 20)
  sheet(1, W, H) grab(1, 0, 0, 0, 0, W, H) sheet(0)
end
local function draw_title()
  sheet(1) sspr(0, 0, W, H, 0, 0) sheet(0)
  local wy = WY
  WY = floor(H * 0.27) draw_sun(WY - 13 + (U / UMAX) ^ 2 * 9) WY = wy
  font(2)
  local tw = text_width("GNOMON") * 3
  text_outline("GNOMON", (W - tw) // 2, max(2, floor(H * 0.03)), 7, 3, H < 200 and 2 or 3)
  font(0)
  local a = hour(PICK)
  local t = (dial_u(PICK) - U) * 0.22
  gnomon(DX, DY, DR - 32, DV - 24, a + t, 0.98, 1)
  local open = last_open()
  for i = 1, #LEVELS do
    local x, y = DX + cos(hour(i)) * (DR - 8), DY + sin(hour(i)) * (DV - 8)
    if i > open then rectfill(x - 1, y - 1, x + 1, y + 1, 7)
    else
      local n = tostring(i)
      local w = text_width(n)
      if i == PICK then rectfill(x - w / 2 - 4, y - 7, x + w / 2 + 3, y + 6, 7) print(n, x, y - 4, 0, "center")
      else print(n, x, y - 4, 7, "center") end
      if solved(i) > 0 then
        local q, r = DX + cos(hour(i)) * (DR - 26), DY + sin(hour(i)) * (DV - 20)
        circfill(q, r, 3, 7)
        if solved(i) == 2 then circfill(q, r, 2, 0) end
      end
    end
  end
  local all = true
  for i = 1, #LEVELS do all = all and solved(i) > 0 end
  if (T // 20) % 3 > 0 then
    local n = all and "The day is full  Ⓐ" or "◄► level   Ⓐ start"
    label(n, (W - text_width(n)) // 2, H - 12)
  end
end

local function draw_win()
  local k = max(0, 1 - max(0, WON - 16) / 20)
  if k > 0 then
    clip(OX, OY, GW * CW + 1, GH * CH + 1)
    for i = 1, #S do if S[i][3] == 0 or k == 1 then shadow(S[i], 0, k) polyfill(Q, 7) end end
    clip()
  end
end
local function draw_life(sx)
  if CATX then
    local b = (T // 6) % 40
    spr(CAT[(T // 26) % 3 == 0 and 2 or 1], CATX, WY - 10)
    if b < 1 then rectfill(CATX + 13, WY - 6, CATX + 20, WY - 6, 7) end
  end
  if BIRDT == 0 then
    spr(BIRD[1], BIRDX, OY + CH * 3 + ((T // 9) % 11 == 0 and 1 or 0))
    if abs(UV) > 0.05 then BIRDT = 1 end
  else
    BIRDT += 1
    local d = BIRDX < W / 2 and -1 or 1
    if BIRDT < 40 then spr(BIRD[2 + (T // 3) % 2], BIRDX + d * BIRDT * 1.5, OY + CH * 3 - BIRDT * 4) end
    if BIRDT > 420 then BIRDT = 0 end
  end
  local t = T % 700
  if t < 150 then
    local x = (T // 700 + LV) % 2 == 0 and OX // 2 or W - OX // 2
    spr(LEAF[1 + (t // 10) % 3], x + sin(t * 0.09) * 9, OY - 6 + t * (H - OY) / 150)
  end
end

local function plate(p)
  local px, py = center(p)
  if p[3] then
    if p[4] then disc(px, py, 0.17, 7)
    else
      disc(px, py, 0.47, 7) disc(px, py, 0.43, 0)
      drawmode("xor") sheet(3) sspr(CW + 2, 0, CW + 1, CH + 1, OX + p[1] * CW, OY + p[2] * CH) sheet(0) drawmode("ink")
      local a, b = 0.3 * CW, 0.3 * CH
      for d = -1, 1 do line(px - a + d, py - b, px + a + d, py + b, 7) line(px - a + d, py + b, px + a + d, py - b, 7) end
    end
  elseif p[4] then
    local r = 0.38 + p[5] * 0.006
    disc(px, py, r + 0.05, 7) disc(px, py, r, 0)
    for d = -1, 1 do line(px - 6, py + d, px - 2, py + 4 + d, 7) line(px - 2, py + 4 + d, px + 6, py - 4 + d, 7) end
  elseif p[6] > 0 and p[8] < 2 then
    disc(px, py, 0.22, 0) clip(px, 0, CW, H) disc(px, py, 0.22, 7) clip() ring(px, py, 0.22)
  end
end

function _draw()
  if FADE == 16 then rectfill(0, 0, W - 1, H - 1, 7) return end
  if TITLE then draw_title()
  else
    sheet(1) sspr(0, 0, W, H, 0, 0) sheet(0)
    if WON == 56 then
      local cx, cy, rx, ry = OX + GW * CW // 2, OY + CH, floor(CW * 3.7), floor(CH * 4.2)
      clip(OX, 0, GW * CW + 1, H)
      win_dial(cx, cy, rx, ry, 1) dial_marks(cx, cy, rx, ry)
      clip()
      grab(1, 0, 0, 0, 0, W, H)
    end
    local down = WON > 34 and min(1, (WON - 34) / 14) or 0
    if WON > 0 then draw_win()
    else
      clip(OX, OY, GW * CW + 1, GH * CH + 1)
      for i = 1, #S do
        local s = S[i]
        shadow(s, 0) polyfill(Q, 7)
        if s[3] == 2 and s[5] == 1 then
          local x, y = OX + s[1] * CW + 2, OY + s[2] * CH + CH
          for k = 0, 1 do for d = 0, 1 do line(x + d + k * (CW - 5), y, x + d + k * (CW - 5) + 2 * U * CW, y + 2 * CH, 7) end end
        end
      end
      clip()
    end
    local plates = WON < 56 and P or {}
    drawmode("xor") sheet(3)
    for _, p in ipairs(plates) do
      if p[3] == p[4] then sspr(p[3] and CW + 2 or 0, 0, CW + 1, CH + 1, OX + p[1] * CW, OY + p[2] * CH) end
    end
    sheet(0) drawmode("ink")
    if WON == 0 then draw_next() end
    for _, p in ipairs(plates) do plate(p) end
    local sx, sy = draw_sun()
    draw_life()
    if down == 0 then for i = 1, #S do solid(S[i]) end
    elseif down < 1 then
      for i = 1, #S do
        local s = S[i]
        local x, y = OX + s[1] * CW, OY + s[2] * CH + CH
        clip(x, 0, CW + 1, y + 1)
        local z = s[4] s[4] = z * (1 - down)
        if s[3] == 0 then
          local top = y - CH - s[4] * CZ
          rectfill(x, top, x + CW, y, 0) fillp(s[5] == 1 and 0x5A5A or 0x7D7D) rectfill(x, top + CH, x + CW, y, 7) fillp()
          rect(x, top, x + CW, top + CH, 7) rect(x, top + CH, x + CW, y, 7)
        end
        s[4] = z
        clip()
      end
    end
    if WON < 34 then
      drawmode("xor")
      for _, h in ipairs(BEHIND) do
        local p, s = h[1], h[2]
        local px, py = center(p)
        clip(OX + s[1] * CW + 1, OY + s[2] * CH - s[4] * CZ + 1, CW - 1, (s[4] - s[3]) * CZ + CH - 1)
        ring(px, py, 0.36) if p[4] then disc(px, py, 0.13, 7) end
        clip()
      end
      drawmode("ink")
    end
    if WON > 44 then
      local z = min(1, (WON - 44) / 12)
      local cx, cy, rx, ry = OX + GW * CW // 2, OY + CH, floor(CW * 3.7), floor(CH * 4.2)
      clip(OX, 0, GW * CW + 1, H)
      local q = z * z * (3 - 2 * z)
      if z < 1 then win_dial(cx, cy, rx, ry, q)
      else
        local t = min(1, (WON - 56) / 24)
        t = t * t * (3 - 2 * t)
        local from = U < 0 and TAU / 2 * 0.95 or TAU / 2 * 0.05
        local a = from + (hour(LV) - from) * t
        gnomon(cx, cy, rx - 5, ry - 4, a, min(1, (WON - 56) / 8) * 0.95, 1)
        for i = 1, #LEVELS do
          local x, y = cx + cos(hour(i)) * (rx + 7), cy + sin(hour(i)) * (ry + 4)
          if i == LV and t > 0.97 then
            circfill(x, y, 5 + max(0, 90 - WON) // 4, 7) circfill(x, y, 2, 0)
          elseif i == LV or solved(i) == 0 then rectfill(x, y, x + 1, y + 1, 7)
          else circfill(x, y, 3, 7) if solved(i) == 2 then circfill(x, y, 2, 0) end end
        end
      end
      clip()
    end
    if WON > 60 then slip("Level " .. LV .. " solved", W / 2, H - 4) end
    if WON == 0 then
      if LEVELS[LV].n > 0 then
      local z = BT[key(CX, CY)] + HT[key(CX, CY)]
      local x, y = OX + CX * CW, OY + CY * CH - z * CZ
      drawmode("xor")
      local k = (T // 8) % 2
      for d = 0, 1 do rect(x - 1 - k - d, y - 1 - k - d, x + CW + 1 + k + d, y + CH + 1 + k + d, 7) end
      drawmode("ink")
      if NO[key(CX, CY)] then
        local a, b = x + CW // 2, y + CH // 2
        circfill(a, b, 7, 0) circ(a, b, 7, 7)
        for d = 0, 1 do line(a - 3 + d, b - 3, a + 3 + d, b + 3, 7) line(a + 3 + d, b - 3, a - 3 + d, b + 3, 7) end
      end
      end
      sheet(2)
      for i = 1, STOCK do
        local yy = H - 18 - (i - 1) * 18
        rectfill(5, yy - 2, 22, yy + 14, 0) rect(6, yy - 1, 21, yy + 4, 7)
        fillp(0x7D7D) rectfill(6, yy + 4, 21, yy + 13, 7) fillp() rect(6, yy + 4, 21, yy + 13, 7)
      end
      sheet(0)
      if LV < 6 and HINT == 0 and LEVELS[LV].id ~= 16 and TURNED < 40 and solved(LV) == 0 then label("Ⓨ◄", sx - 38, sy - 4) label("►Ⓧ", sx + 20, sy - 4) end
      draw_guide(sx, sy)
    end
  end
  local f = WON > WIN_END - 16 and (WON - WIN_END + 16) / 16 or FADE / 16
  if f > 0 then dither(min(1, f)) rectfill(0, 0, W - 1, H - 1, 7) dither() end
end
