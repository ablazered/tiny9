-- x is right, y is down, (0,0) is the front left ground corner of a cell. Depth v px is (v*0.21, -v). LT: 1 morning, 2 noon, 3 evening, 4 night
LT = 2
local SILH = false
local WINS
local INK, PAP = 7, 0             -- dark and light on the screen (swapped at night: the display is inverted)
T12, T25, T37, T50, T62, T75, T87 = 0x7FDF, 0x5FAF, 0x5B5E, 0x5A5A, 0x4A1A, 0xA050, 0x8020
local PT = {}
local function col(c) if SILH then return 7 end return c == 1 and INK or PAP end
-- c: 0 light, 1 dark, or a pattern of dark dots on light
local function fillc(c, fn, a, b, d, e, g, h)
  if SILH then fn(a, b, d, e, g, h) return end
  if c == 0 or c == 1 then color(col(c)) fn(a, b, d, e, g, h) return end
  color(PAP) fn(a, b, d, e, g, h) fillp(c) color(INK) fn(a, b, d, e, g, h) fillp()
end
local function pg0() polyfill(PT) end
local function pg(c, ...)
  local n = select("#", ...)
  for q = 1, n do PT[q] = (select(q, ...)) end
  for q = n + 1, #PT do PT[q] = nil end
  color(7) fillc(c, pg0)
end
local function pl(c, ...)
  color(col(c)) poly(PT)
end
local function bx(c, x0, y0, x1, y1) fillc(c, rectfill, x0, y0, x1, y1) end
local function ln(c, x0, y0, x1, y1) line(x0, y0, x1, y1, col(c)) end
local function cf(c, x, y, r) fillc(c, circfill, x, y, r) end
local function co(c, x, y, r) circ(x, y, r, col(c)) end
local function of(c, x0, y0, x1, y1) fillc(c, ovalfill, x0, y0, x1, y1) end
local function oo(c, x0, y0, x1, y1) oval(x0, y0, x1, y1, col(c)) end
local function px(c, x, y) pset(x, y, col(c)) end
local N = false
local function wall(x0, y0, x1, y1, c)
  bx(N and 1 or (c or 0), x0, y0, x1, y1)
  if N then ln(0, x0, y0, x0, y1) end
end
local function wd(x) if N then return 0 end return 1 end
local function win(x, y, w, h)
  w, h = w or 2, h or 3
  if SILH then return end
  if WINS then local n = #WINS WINS[n + 1] = x WINS[n + 2] = y WINS[n + 3] = x + w - 1 WINS[n + 4] = y + h - 1 end
  if not N then bx(1, x, y, x + w - 1, y + h - 1) end
end
local function door(x, y, w, h)
  bx(1, x, y - h + 1, x + w - 1, y)
  if WINS and N and not SILH then local n = #WINS WINS[n + 1] = x + 1 WINS[n + 2] = y - h + 3 WINS[n + 3] = x + w - 2 WINS[n + 4] = y end
end
local function tl() return N and T62 or (LT == 1 and 0 or (LT == 2 and T50 or 1)) end
local function tr() return N and 1 or (LT == 3 and 0 or (LT == 2 and 1 or 1)) end
local function gfront(x0, x1, v, dep, h, rh, c)
  local s0, s1 = flr(v * 0.21), flr((v + dep) * 0.21 + 0.5)
  local d = s1 - s0
  local y, xm = -v, (x0 + x1) / 2 + s0
  x0 += s0 x1 += s0
  local ye, yp = y - h, y - h - rh
  pg(tl(), x0 - 1, ye + 1, xm, yp, xm + d, yp - dep, x0 - 1 + d, ye + 1 - dep) pl(wd())
  if tl() == 0 then for q = 4, dep - 2, 4 do for m = 0.25, 0.8, 0.25 do local x, y = x0 + (xm - x0) * m + d * q / dep, ye + (yp - ye) * m - q ln(1, x, y, x + 1, y - 1) end end end
  pg(tr(), xm, yp, x1 + 1, ye + 1, x1 + 1 + d, ye + 1 - dep, xm + d, yp - dep) pl(wd())
  if tr() == 0 then for q = 4, dep - 2, 4 do for m = 0.25, 0.8, 0.25 do local x, y = x1 + (xm - x1) * m + d * q / dep, ye + (yp - ye) * m - q ln(1, x, y, x - 1, y - 1) end end end
  if not N and tr() == 1 and tl() ~= 0 then ln(0, xm + 1, yp - 1, xm + d, yp - dep + 1) end
  pg(N and 1 or (c or 0), x0, y, x0, ye, xm, yp, x1, ye, x1, y) pl(1)
  ln(wd(), x0 - 2, ye + 2, xm, yp) ln(wd(), xm, yp, x1 + 2, ye + 2)
  if not N then ln(1, x0 - 1, ye + 2, xm, yp + 1) ln(1, xm, yp + 1, x1 + 1, ye + 2) end
  return xm, yp, d
end
local function gside(x0, x1, v, dep, h, rh, c, hip, pale)
  local s0 = flr(v * 0.21) local dm = dep / 2 local d = flr(dm * 0.21 + 0.5)
  local y = -v x0 += s0 x1 += s0
  local ye = y - h local yr = ye - rh - dm
  hip = hip or 0
  pg(1, x1, y, x1 + d * 2, y - dep, x1 + d * 2, ye - dep, x1 + d, yr, x1, ye)
  bx(N and 1 or (c or 0), x0, ye, x1, y) rect(x0, ye, x1, y, col(1))
  pg(N and T75 or (pale and T37 or 1), x0 - 1, ye + 1, x0 - 1 + d + hip, yr, x1 + 1 + d - hip, yr, x1 + 1, ye + 1) if pale then pl(1) end
  ln(0, x0 + d + hip, yr, x1 + d - hip, yr)
  if not N and not pale then
    for q = 0, x1 - x0, 5 do local a = x0 + 2 + q if a < x1 then px(0, a + (LT == 3 and 1 or 0), ye - 2) px(0, a + 2, ye - 5) end end
  end
  return x0 + d, yr, x1 + d
end
local function chim(x, y, h)
  bx(N and 1 or 0, x, y - h, x + 3, y) rect(x, y - h, x + 3, y, col(wd())) ln(wd(), x - 1, y - h, x + 4, y - h)
end
local function rtower(x, y, r, h, r1, c)
  r1 = r1 or r
  pg(N and 1 or (c or 0), x - r, y, x - r1, y - h, x + r1, y - h, x + r, y, x + r * 0.5, y + 1.5, x - r * 0.5, y + 1.5)
  if not N and not SILH then
    local s = LT == 3 and -1 or 1
    pg(T50, x + s * r * 0.25, y, x + s * r1 * 0.25, y - h, x + s * r1, y - h, x + s * r, y)
    pg(1, x + s * r * 0.72, y, x + s * r1 * 0.72, y - h, x + s * r1, y - h, x + s * r, y)
  end
  ln(wd(), x - r, y, x - r1, y - h) ln(wd(), x + r, y, x + r1, y - h)
  ln(wd(), x - r * 0.5, y + 1, x + r * 0.5, y + 1)
end
local function cone(x, y, r, h)
  pg(N and T62 or 1, x - r, y, x, y - h, x + r, y)
  local s = LT == 3 and 1 or -1
  if N then ln(0, x - r, y, x, y - h) ln(0, x, y - h, x + r, y) ln(0, x - r, y, x + r, y)
  else ln(0, x + s * (r - 2), y - 1, x + s, y - h + 3) end
end
local function spire(x0, x1, y, d, h)
  local xm = (x0 + x1) / 2 + d / 2
  pg(N and T62 or 1, x0 - 1, y, xm, y - h, x1 + 1, y, x1 + 1 + d, y - d * 2, xm, y - h)
  if N then ln(0, x0 - 1, y, xm, y - h) ln(0, xm, y - h, x1 + 1, y) ln(0, x0 - 1, y, x1 + 1, y)
  elseif LT == 3 then ln(0, x1 - 1, y - 1, xm, y - h + 4) else ln(0, x0 + 1, y - 1, xm, y - h + 4) end
  return xm
end

-- A[t](v) draws picture type t. v is the variety, 0..1.
A = {}
A[1] = function(v)
  local k = flr(v * 4)
  if k == 0 then
    local xm, yp, d = gfront(4, 21, 3, 12, 10, 9)
    door(12, -3, 4, 7) win(6, -10, 3, 3) win(17, -10, 3, 3) win(12, -17, 2, 3)
    chim(17, -20, 7)
    return 19, -29
  elseif k == 1 then
    gside(2, 23, 4, 11, 11, 5, 0, 0, true)
    door(5, -4, 4, 7) win(12, -12, 3, 4) win(18, -12, 3, 4)
    chim(17, -25, 5)
    return 19, -32
  elseif k == 2 then
    gfront(5, 20, 3, 12, 15, 8)
    door(7, -3, 4, 7) win(14, -9, 3, 4) win(8, -16, 3, 3) win(15, -16, 3, 3) win(12, -21, 2, 2)
    chim(6, -26, 6)
    return 8, -34
  end
  gside(11, 23, 5, 10, 8, 4)
  win(19, -10, 3, 3)
  gfront(3, 15, 3, 12, 12, 7)
  door(7, -3, 4, 7) win(5, -13, 2, 3) win(11, -13, 2, 3)
  chim(19, -22, 6)
  return 21, -30
end
A[2] = function(v)
  rtower(6, -12, 4, 17, 4)
  of(1, 2, -34, 10, -26) if not N then px(0, 4, -31) px(0, 5, -32) else oo(0, 2, -34, 10, -26) end
  local y = -11
  pg(1, 10, y - 9, 13, y - 15, 18, y - 18, 20, y - 26, 26, y - 23, 27, y - 17, 26, y - 9)
  pg(N and 1 or 0, 9, y, 9, y - 9, 12, y - 15, 17, y - 18, 22, y - 15, 25, y - 9, 25, y) pl(wd())
  ln(wd(), 8, y - 8, 11, y - 15) ln(wd(), 11, y - 15, 17, y - 19) ln(wd(), 17, y - 19, 23, y - 15) ln(wd(), 23, y - 15, 26, y - 8)
  if N then rect(13, y - 8, 21, y, 7) else bx(1, 13, y - 8, 21, y) ln(0, 14, y - 7, 20, y - 1) ln(0, 20, y - 7, 14, y - 1) end
  win(16, y - 14, 3, 3)
end
A[3] = function(v)
  rtower(14, -5, 8, 23, 5)
  door(12, -4, 4, 7) win(13, -20, 2, 3)
  bx(wd(), 7, -29, 21, -28)
  pg(1, 8, -29, 10, -34, 14, -36, 18, -34, 20, -29)
  if N then oo(0, 8, -36, 20, -24) bx(1, 9, -29, 19, -24) ln(0, 8, -29, 20, -29) end
  return 14, -30
end
A[4] = function(v)
  gside(9, 24, 5, 12, 11, 5)
  win(16, -14, 2, 5) win(20, -14, 2, 5)
  wall(3, -34, 13, -3) rect(3, -34, 13, -3, col(1)) if N then ln(0, 3, -34, 3, -3) end
  if not N then local s = LT == 3 and 3 or 11 bx(1, s, -34, s + 2, -3) end
  ln(wd(), 3, -24, 13, -24) ln(wd(), 3, -14, 13, -14)
  cf(N and 0 or 0, 8, -29, 3) co(wd(), 8, -29, 3) ln(1, 8, -29, 8, -31) ln(1, 8, -29, 9, -29)
  win(7, -22, 3, 5) door(6, -3, 5, 7)
  local xm = spire(3, 13, -35, 2, 17)
  ln(wd(), xm, -52, xm, -58) ln(wd(), xm - 2, -56, xm + 2, -56)
end
A[5] = function(v)
  for r = 3, 0, -1 do
    local y, s = -2 - r * 5, r
    ln(1, 1 + s, y, 20 + s, y)
    for q = 0, 4 do
      local x = 3 + q * 4 + s
      cf(N and T37 or 1, x, y - 3, 2) if N then px(0, x - 1, y - 5) px(0, x, y - 5) else px(0, x + (LT == 3 and 1 or -1), y - 4) end
    end
  end
  gfront(18, 25, 1, 5, 6, 4) door(21, -1, 2, 4)
end
A[6] = function(v)
  gside(2, 19, 7, 11, 11, 4)
  bx(1, 4, -15, 11, -8)
  bx(wd(), 3, -36, 5, -24) if N then bx(1, 4, -35, 4, -25) end
  for q = 0, 4 do
    local x, y = 4 + (q % 3) * 5 + (q > 2 and 2 or 0), -4 - (q > 2 and 4 or 0)
    cf(N and 1 or 0, x, y, 2) co(wd(), x, y, 2) px(wd(), x, y)
  end
  local x, y = 19, -10
  for q = 0, 11 do local a = q / 12 pg(1, x + cos(a) * 6, y + sin(a) * 6, x + cos(a + 0.03) * 10.5, y + sin(a + 0.03) * 10.5, x + cos(a + 0.08) * 6, y + sin(a + 0.08) * 6) end
  cf(0, x, y, 7) co(1, x, y, 7) co(1, x, y, 4) cf(1, x, y, 1)
end
A[7] = function(v)
  gside(2, 24, 6, 11, 11, 5)
  door(5, -6, 5, 8) door(12, -6, 5, 8) win(20, -13, 3, 4)
  gfront(8, 15, 6, 5, 16, 5) win(11, -20, 3, 4)
end
A[8] = function(v)
  gside(3, 23, 10, 8, 8, 4)
  for q = 1, 0, -1 do
    local x, y = 7 + q * 12, -3 - q * 2
    bx(N and 1 or 0, x - 5, y - 8, x + 5, y) rect(x - 5, y - 8, x + 5, y, col(wd()))
    bx(1, x - 5, y - 4, x + 5, y) if N then ln(0, x - 5, y - 4, x + 5, y - 4) end
    for s = -3, 2 do
      local a, b = x + s * 7 / 3, x + (s + 1) * 7 / 3
      pg((s % 2 == 0) and 1 or 0, x, y - 19, a, y - 9, b, y - 9)
      bx((s % 2 == 0) and 1 or 0, a, y - 9, b - 0.1, y - 6)
    end
    ln(wd(), x - 7, y - 9, x, y - 19) ln(wd(), x, y - 19, x + 7, y - 9)
    ln(wd(), x - 7, y - 9, x - 7, y - 6) ln(wd(), x + 7, y - 9, x + 7, y - 6)
    ln(wd(), x, y - 19, x, y - 25) bx(wd(), x + 1, y - 25, x + 5, y - 22)
  end
end
A[9] = function(v)
  pg(0, 1, -4, 3, -14, 8, -23, 14, -25, 18, -19, 21, -10, 22, -4) pl(wd())
  pg(1, 8, -4, 8, -10, 17, -10, 17, -4) pg(1, 6, -12, 6, -17, 14, -17, 14, -12)
  bx(0, 7, -11, 19, -10) bx(0, 5, -18, 16, -17)
  pg(LT == 3 and 0 or 1, 17, -4, 17, -10, 14, -12, 14, -17, 14, -25, 18, -19, 21, -10, 22, -4)
  pg(LT == 3 and 1 or 0, 1, -4, 3, -14, 8, -23, 7, -12, 7, -4)
  for q = 0, 2 do local x, y = 9 + q * 6 - (q == 2 and 9 or 0), -1 - (q == 2 and 4 or 0) bx(0, x, y - 4, x + 5, y) rect(x, y - 4, x + 5, y, col(1)) end
  ln(wd(), 24, -3, 19, -36) ln(wd(), 25, -3, 20, -36) ln(wd(), 19, -36, 9, -31) ln(wd(), 9, -31, 9, -25) bx(wd(), 7, -25, 11, -22)
end
A[10] = function(v)
  pg(N and 1 or 0, 3, -3, 6, -9, 21, -9, 24, -3, 18, -1, 8, -1) pl(wd())
  local x, y = 14, -6
  rtower(x, y, 7, 36, 4)
  if not N then
    pg(1, x - 6, y - 7, x - 5.4, y - 14, x + 5.4, y - 14, x + 6, y - 7)
    pg(1, x - 5, y - 21, x - 4.6, y - 28, x + 4.6, y - 28, x + 5, y - 21)
  else
    pg(0, x - 6, y - 7, x - 5.4, y - 14, x + 5.4, y - 14, x + 6, y - 7)
    pg(0, x - 5, y - 21, x - 4.6, y - 28, x + 4.6, y - 28, x + 5, y - 21)
  end
  door(x - 1, y, 3, 5)
  bx(wd(), x - 7, y - 38, x + 7, y - 36) for q = -7, 7, 2 do ln(wd(), x + q, y - 40, x + q, y - 38) end
  bx(0, x - 3, y - 45, x + 3, y - 39) rect(x - 3, y - 45, x + 3, y - 39, col(wd())) ln(1, x, y - 45, x, y - 39)
  pg(1, x - 5, y - 45, x, y - 51, x + 5, y - 45) if N then pl(0) end
  ln(wd(), x, y - 51, x, y - 54)
  return x, y - 42
end
A[11] = function(v)
  gside(3, 25, 4, 12, 20, 6)
  ln(wd(), 4, -13, 25, -13)
  for q = 0, 3 do win(5 + q * 5, -21, 3, 5) end
  win(5, -11, 3, 4) win(20, -11, 3, 4) door(12, -4, 5, 8)
  for q = 0, 1 do gfront(6 + q * 10, 11 + q * 10, 4, 4, 23, 4) win(8 + q * 10, -27, 2, 3) end
  chim(22, -34, 5)
  ln(wd(), 3, -19, -5, -19) ln(wd(), -5, -19, -5, -17)
  bx(0, -7, -17, 1, -8) rect(-7, -17, 1, -8, col(1)) bx(1, -5, -14, -2, -10) px(1, -1, -13) px(1, -1, -11) px(1, 0, -12)
end
A[13] = function(v)
  gside(5, 24, 9, 10, 17, 7)
  gfront(8, 19, 4, 8, 19, 7)
  cf(0, 14, -21, 3) co(wd(), 14, -21, 3) ln(wd(), 11, -21, 17, -21) ln(wd(), 14, -24, 14, -18)
  door(12, -4, 5, 9)
  for q = 0, 1 do
    local x = 2 + q * 16
    wall(x, -36, x + 8, -3) rect(x, -36, x + 8, -3, col(1)) if N then ln(0, x, -36, x, -3) end
    if not N then local s = LT == 3 and x or x + 6 bx(1, s, -36, s + 2, -3) end
    win(x + 3, -33, 3, 6) win(x + 3, -20, 2, 5) ln(wd(), x, -25, x + 8, -25)
    local xm = spire(x, x + 8, -37, 2, 10) ln(wd(), xm, -46, xm, -50) ln(wd(), xm - 1, -49, xm + 1, -49)
  end
end
A[15] = function(v)
  local y = -5
  bx(N and 1 or T25, 5, y - 36, 22, y) rect(5, y - 36, 22, y, col(1))
  for q = 0, 4 do bx(N and 1 or 0, 4 + q * 4, y - 40, 6 + q * 4, y - 36) rect(4 + q * 4, y - 40, 6 + q * 4, y - 36, col(wd())) end
  ln(wd(), 5, y - 34, 22, y - 34)
  win(9, y - 29, 3, 5) win(16, y - 29, 3, 5) win(12, y - 20, 4, 5)
  bx(1, 10, y - 8, 17, y) cf(1, 13.5, y - 8, 3) if N then co(0, 13.5, y - 9, 4) bx(1, 10, y - 8, 17, y) end
  ln(wd(), 14, y - 40, 14, y - 54) pg(1, 15, y - 54, 22, y - 51, 15, y - 48) if N then pl(0) end
  for q = 0, 1 do
    local x = 4 + q * 19
    rtower(x, y + 2, 4, 30) win(x - 1, y - 22, 2, 4) win(x - 1, y - 11, 2, 4)
    cone(x, y - 28, 6, 13)
  end
end
-- moored ship
A[16] = function(v)
  pg(1, -12, -5, 12, -5, 8, 1, -8, 1) if N then pl(0) else ln(0, -10, -4, 10, -4) end
  bx(wd(), -1, -34, 0, -5)
  for q = 0, 1 do
    local y = -31 + q * 12 local w = 7 + q * 2
    pg(N and T50 or 0, -w, y, w, y, w - 2, y + 9, -w + 2, y + 9) pl(wd()) ln(wd(), -w, y, w, y)
    if not N then ln(1, LT == 3 and -w + 2 or w - 2, y + 2, LT == 3 and -w + 3 or w - 3, y + 8) end
  end
  ln(wd(), -11, -5, -1, -34) ln(wd(), 0, -34, 6, -32) ln(wd(), 0, -33, 6, -32)
end
local function crown(x, y, r)
  ln(1, x, y, x, y - 6) ln(1, x + 1, y - 1, x + 1, y - 6)
  local cy = y - 4 - r
  cf(1, x, cy, r) cf(1, x - r * 0.55, cy + 1, r * 0.75) cf(1, x + r * 0.55, cy + 1, r * 0.75)
  if N then for q = 0, 5 do local a = 0.08 + q * 0.07 px(0, x + cos(a) * (r - 1), cy + sin(a) * (r - 1)) end return end
  local s = LT == 3 and 1 or -1
  for q = 0, 5 do
    local a, rr = 0.09 + q * 0.055, r - 1 - (q % 3) * 1.6
    local qx, qy = x + (s * cos(a)) * rr, cy + sin(a) * rr
    ln(0, qx, qy, qx + 1, qy)
  end
  px(0, x + s * r * 0.8, cy + 2) px(0, x + s * 2, cy + 1)
end
local function fir(x, y, h)
  ln(1, x, y, x, y - 3)
  for q = 0, 2 do local yy, w = y - 2 - q * h * 0.27, (h * 0.36) * (1 - q * 0.24) pg(1, x - w, yy, x, yy - h * 0.46, x + w, yy) end
  local s = LT == 3 and 1 or -1
  for q = 0, 2 do local yy, w = y - 3 - q * h * 0.27, (h * 0.36) * (1 - q * 0.24) - 2 ln(0, x + s * w, yy, x + s * w * 0.5, yy - h * 0.13) end
end
A[17] = function(v)
  if v < 0.25 then crown(8, -11, 5) crown(18, -6, 6) elseif v < 0.5 then fir(7, -8, 21) fir(15, -12, 17) fir(20, -4, 22)
  elseif v < 0.75 then crown(16, -12, 6) crown(7, -7, 5) crown(20, -3, 4) else fir(17, -10, 24) crown(8, -5, 6) end
end
A[18] = function(v)
  local function rock(x, y, w, h)
    local l = LT == 3
    pg(N and 1 or 0, x - w, y, x - w * 0.8, y - h * 0.6, x - w * 0.2, y - h, x + w * 0.45, y - h * 0.85, x + w * 0.9, y - h * 0.4, x + w, y) pl(wd())
    if N then ln(0, x - w * 0.2, y - h, x + w * 0.1, y - h * 0.5) return end
    if l then pg(1, x - w, y, x - w * 0.8, y - h * 0.6, x - w * 0.2, y - h, x + w * 0.05, y - h * 0.45, x - w * 0.2, y)
    else pg(1, x + w, y, x + w * 0.9, y - h * 0.4, x + w * 0.45, y - h * 0.85, x + w * 0.1, y - h * 0.5, x + w * 0.3, y) end
    ln(1, x - w * 0.2, y - h, x + w * 0.08, y - h * 0.48)
  end
  if v > 0.3 then rock(18, -9, 6, 11 + v * 5) end
  rock(9, -5, 8, 9 + v * 6) if v < 0.7 then rock(19, -3, 4, 5) end
end
A[19] = function()                 -- volcano, 3 cells wide
  local s = LT == 3 and -1 or 1
  pg(N and 1 or 0, -26, 0, -14, -12, -5, -32, 0, -36, 9, -36, 14, -31, 24, -11, 36, 0, 20, 4, -8, 4) pl(wd())
  if not N then
    local function f(...) pg(1, ...) end
    if s == 1 then f(36, 0, 24, -11, 14, -31, 9, -34, 10, -22, 15, -12, 14, -4, 20, 3) f(4, -30, 6, -20, 3, -10, 7, -2, 9, -10, 9, -24)
    else f(-26, 0, -14, -12, -5, -32, 0, -34, -1, -22, -6, -12, -4, -4, -10, 3) f(6, -30, 4, -20, 7, -10, 3, -2, 1, -10, 1, -24) end
    pg(T25, -26 + (s + 1) * 26, 0, 4, -30, 5, 0)
  else for q = 0, 3 do ln(0, 2 + q * 2, -30, -14 + q * 12, -3) end end
  of(1, -2, -39, 11, -33) oo(wd(), -2, -39, 11, -33)
  return 5, -38
end

-- 12, 20: bridge along x and along y. A bridge is on a water cell, so the origin is at the water.
A[12] = function(v)
  pg(N and 1 or 0, -2, -4, -2, -15, 6, -19, 21, -19, 29, -15, 29, -4) pl(wd())
  pg(1, 5, -4, 6, -10, 10, -14, 17, -14, 21, -10, 22, -4) if N then pl(0) end
  pg(N and T75 or 0, -2, -15, 6, -19, 21, -19, 29, -15, 31, -22, 23, -27, 8, -27, 0, -22) pl(wd())
  ln(wd(), 0, -25, 8, -30) ln(wd(), 8, -30, 23, -30) ln(wd(), 23, -30, 31, -25)
  for q = 0, 5 do ln(wd(), 6 + q * 3.4, -30, 6 + q * 3.4, -26) end
  if not N then ln(1, 0, -9, 4, -9) ln(1, 23, -9, 27, -9) ln(1, 9, -16, 12, -16) ln(1, 15, -16, 18, -16) end
end
A[20] = function(v)
  pg(1, 20, 0, 24, -20, 24, -30, 20, -10)
  pg(N and T75 or 0, 7, -10, 20, -10, 25, -31, 12, -31) pl(wd())
  bx(N and 1 or 0, 7, -10, 20, 1) rect(7, -10, 20, 1, col(wd()))
  bx(1, 10, -5, 17, 1) cf(1, 13.5, -5, 3)
  ln(wd(), 5, -13, 11, -35) ln(wd(), 21, -13, 27, -35)
  for q = 0, 4 do local x, y = 5 + q * 1.4, -13 - q * 5 ln(wd(), x, y, x, y + 4) ln(wd(), x + 16, y, x + 16, y + 4) if q > 0 then ln(wd(), 8 + q * 1.2, -10 - q * 4.6, 19 + q * 1.2, -10 - q * 4.6) end end
end
-- 14: dike, a paved cell of new land
A[14] = function(v)
  if v < 0.5 then
    bx(1, 0, 0, 27, 10)
    for q = 0, 2 do for m = 0, 3 do local x = m * 7 + (q % 2) * 3 if x < 26 then bx(N and 1 or 0, x + 1, q * 3 + 1, min(26, x + 5), q * 3 + 2) if N then ln(0, x + 1, q * 3 + 1, x + 3, q * 3 + 1) end end end end
  end
  pg(N and T87 or 0, 0, 0, 27, 0, 31, -19, 4, -19) pl(wd())
  for q = 0, 4 do ln(wd(), 3 + q * 5, -2, 6 + q * 5, -2) end
end
-- 21: field of furrows. 22..25: pier to the front, right, left and back.
A[21] = function(v)
  pg(N and 1 or 0, 0, -1, 26, -1, 30, -18, 4, -18) pl(wd())
  for q = 0, 4 do
    local y, x = -3 - q * 3, q * 0.7
    if N then for m = 0, 5 do px(0, 3 + x + m * 4, y) end
    else ln(1, 2 + x, y, 24 + x, y) for m = 0, 7 do px(1, 3 + x + m * 3, y - 1) end end
  end
end
local function pier(dx, dy, x, y)
  if dy ~= 0 then
    pg(N and T50 or 0, x, y, x + 8, y, x + 8 - dy * 6, y + dy * 24, x - dy * 6, y + dy * 24) pl(wd())
    for q = 1, 6 do local t = q / 7 ln(wd(), x - dy * 6 * t, y + dy * 24 * t, x + 8 - dy * 6 * t, y + dy * 24 * t) end
  else
    pg(N and T50 or 0, x, y, x + dx * 30, y, x + dx * 30 + 2, y - 7, x + 2, y - 7) pl(wd())
    for q = 1, 7 do ln(wd(), x + dx * q * 3.8, y, x + dx * q * 3.8 + 2, y - 7) end
  end
end
A[22] = function(v) pier(0, 1, 9, -2) ln(wd(), 3, 22, 3, 27) ln(wd(), 11, 22, 11, 27) end
A[23] = function(v) pier(1, 0, 22, -7) ln(wd(), 51, -7, 51, -1) end
A[24] = function(v) pier(-1, 0, 5, -7) ln(wd(), -24, -7, -24, -1) end
A[25] = function(v) pier(0, -1, 12, -17) end

BW, BH, BX, BY = 48, 72, 10, 62
ASH = 1
ACOLS = 20
local WIDE = {[19] = true, [23] = true, [24] = true}
NPICT = 25
NVAR = {4, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 4, 3, 1, 1, 1, 1, 1, 1, 1}
local SLOT0, NS = {}, 0
for t = 1, NPICT do SLOT0[t] = NS NS += NVAR[t] * (WIDE[t] and 2 or 1) end
BAKED, PWIN, PRET, PTOP, PBOT = {}, {}, {}, {}, {}
local TOPS = {42, 40, 42, 62, 24, 42, 34, 36, 42, 62, 44, 38, 54, 24, 62, 38, 38, 26, 44, 42, 24, 6, 18, 18, 46}
local BOTS = {3, 3, 3, 3, 3, 5, 3, 3, 3, 4, 3, 3, 3, 9, 4, 4, 3, 3, 7, 4, 3, 9, 3, 3, 3}
local R2 = {-2, 0, 2, 0, 0, -2, 0, 2, -1, -1, 1, -1, -1, 1, 1, 1}
local R1 = {-1, 0, 1, 0, 0, -1, 0, 1}
local FLAT = {[14] = true, [21] = true, [22] = true, [23] = true, [24] = true, [25] = true}
local function slot(t, v, lt)
  local s = (lt - 1) * NS + SLOT0[t]
  local n = NVAR[t]
  if n > 1 then s += min(n - 1, flr(v * n)) end
  return s
end
local function slot_xy(s) return (s % ACOLS) * BW, (s // ACOLS) * BH end
function bake(t, v, lt)
  local s = slot(t, v, lt)
  if BAKED[s] then return end
  local X, Y = slot_xy(s)
  local w, ox = BW, BX
  if WIDE[t] then w, ox = 96, 40 end
  local vv = NVAR[t] > 1 and (flr(v * NVAR[t]) + 0.5) / NVAR[t] or 0.4
  local lt0 = LT
  LT, N = lt, lt == 4
  INK, PAP = N and 0 or 7, N and 7 or 0
  local QX, QY = 0, 10 * BH
  sheet(ASH) sheetop("fill", X, Y, w, BH, 0)
  target(ASH)
  if not FLAT[t] then
    -- sprite_outline is not used: the paper ring is 2 px wide and the ink ring lies inside the paper ring.
    sheetop("fill", QX, QY, w, BH, 0)
    clip(QX, QY, w, BH) camera(-QX - ox, -QY - BY) SILH = true A[t](vv) SILH = false
    camera() clip(X, Y, w, BH)
    if not N then drawmode("paper") local g = (t > 1 and t < 16) and 1.5 or 1 for q = 1, 15, 2 do sspr(QX, QY, w, BH, X + flr(R2[q] * g), Y + flr(R2[q + 1] * g)) end drawmode("ink") end
    if N then drawmode("paper") end
    for q = 1, 7, 2 do sspr(QX, QY, w, BH, X + R1[q], Y + R1[q + 1]) end
    drawmode("ink")
  end
  clip(X, Y, w, BH) camera(-X - ox, -Y - BY)
  WINS = {}
  local a, b = A[t](vv)
  PWIN[s] = WINS WINS = nil
  PRET[s] = a and {a, b} or nil
  camera() clip() target() fillp() sheet(0)
  LT = lt0
  BAKED[s] = true
end
function is_baked(t, v, lt) return BAKED[slot(t, v, lt)] end
function pict(t, v, lt, x, y)
  local s = slot(t, v, lt)
  if not BAKED[s] then return end
  local X, Y = (s % ACOLS) * BW, (s // ACOLS) * BH
  local h = TOPS[t]
  sheet(ASH)
  if WIDE[t] then sspr(X, Y + BY - h, 96, h + BOTS[t], x - 40, y - h)
  else sspr(X, Y + BY - h, BW, h + BOTS[t], x - BX, y - h) end
  sheet(0)
  return s
end
function pict_lights(s, x, y, seed, share)
  local w = PWIN[s]
  if not w then return end
  for q = 1, #w, 4 do if (q * 0.1545 + seed * 7.3) % 1 < share then rectfill(x + w[q], y + w[q + 1], x + w[q + 2], y + w[q + 3], 7) end end
end
local CUT = {[3] = {8, 5}, [4] = {45, 6, 11, 14}, [10] = {20, 21}, [11] = {14, 3}, [13] = {39, 3, 6, 9}, [15] = {50, 5, 14, 16}}
local SHIFT = {[11] = 4}
function pict_icon(t, x, y)
  bake(t, 0.1, 2)
  local X, Y = slot_xy(slot(t, 0.1, 2))
  local gy, dx = y + (t == D_ and 33 or 41), x - 2 + (SHIFT[t] or 0)
  local c = CUT[t] or {}
  local gone = 0
  for q = 2, #c, 2 do gone += c[q] end
  if NEG then rectfill(x, y + 3, x + 39, y + 43, 7) drawmode("xor") end
  sheet(ASH)
  local top = TOPS[t]
  for q = 1, #c, 2 do
    local h = c[q] + c[q + 1]
    sspr(X, Y + BY - top, BW, top - h, dx, gy - top + gone)
    gone -= c[q + 1] top = c[q]
  end
  sspr(X, Y + BY - top, BW, top + (t == D_ and 9 or 3), dx, gy - top)
  sheet(0) drawmode("ink")
  if t == M_ then
    if NEG then pal(0, 7) pal(7, 0) end
    sails(x + 22, gy - 25, 0.06, 12) pal()
  end
end

local SV = {}
function sails(hx, hy, a, r)
  for b = 0, 3 do
    local an = a + b * 0.25
    local dx, dy = cos(an), sin(an)
    local qx, qy = -dy * 5, dx * 5
    SV[1], SV[2], SV[3], SV[4] = hx + dx * 5, hy + dy * 5, hx + dx * r, hy + dy * r
    SV[5], SV[6], SV[7], SV[8] = SV[3] + qx, SV[4] + qy, SV[1] + qx, SV[2] + qy
    polyfill(SV, 0) poly(SV, 7)
    local mx, my = hx + dx * (r + 5) / 2, hy + dy * (r + 5) / 2 line(mx, my, mx + qx, my + qy, 7)
    line(hx, hy, SV[3], SV[4], 7) line(hx + 1, hy, SV[3] + 1, SV[4], 7)
  end
  circfill(hx, hy, 2, 7) pset(hx, hy, 0)
end
