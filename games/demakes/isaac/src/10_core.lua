function blobstr(name)
  local b = data(name)
  if not b then return nil end
  return array(#b, "u8", b):pack()
end
ATL = {}
do
  local idx = blobstr("art.idx")
  local w, h = string.match(idx, "^(%d+) (%d+)")
  sheet(0, data("art.sheet"), tonum(w), tonum(h))
  for k, x, y, sw, sh in string.gmatch(idx, "\n(%S+) (%d+) (%d+) (%d+) (%d+)") do ATL[k] = {tonum(x), tonum(y), tonum(sw), tonum(sh)} end
end
function has_art(k) return ATL[k] ~= nil end
function atl(k, flash) return ATL[flash and k .. "!" or k] or ATL["?"] end
function dspr(k, x, y, fx, flash)
  local a = atl(k, flash)
  sspr(a[1], a[2], a[3], a[4], flr(x - a[3] / 2), flr(y - a[4] / 2), a[3], a[4], fx)
end
function dspr_b(k, x, y, fx, flash)
  local a = atl(k, flash)
  sspr(a[1], a[2], a[3], a[4], flr(x - a[3] / 2), flr(y - a[4]), a[3], a[4], fx)
end
function dspr_s(k, x, y, s, fx, flash, bottom)
  local a = atl(k, flash)
  local w, h = flr(a[3] * s + 0.5), flr(a[4] * s + 0.5)
  sspr(a[1], a[2], a[3], a[4], flr(x - w / 2), flr(bottom and y - h or y - h / 2), w, h, fx)
end
function dturn(k, x, y, d, flash) dspr(k .. (flash and "!@" or "@") .. d, x, y) end
function aw(k) return atl(k)[3] end
function ah(k) return atl(k)[4] end

function sgnz(v) if v > 0 then return 1 elseif v < 0 then return -1 end return 0 end
-- Do not replace with rnd(t) or shuffle(t): they use the random generator differently, which changes seeded runs.
function pick(t) return t[flr(rnd(#t)) + 1] end
function shuffle_t(t) for i = #t, 2, -1 do local j = flr(rnd(i)) + 1 t[i], t[j] = t[j], t[i] end return t end
function copyt(t) local o = {} for k, v in pairs(t) do o[k] = v end return o end
function chance(p) return rnd(1) < p end
function hatchbox(x0, y0, x1, y1, step) for y = y0, y1, step do line(x0, y, x1, y, 7) end end

T = 24
FX0, FY0 = 44, 56
FX1, FY1 = FX0 + 13 * T, FY0 + 7 * T
CY = FY0 + 3.5 * T
-- view() gives the offset of the 400x240 layout on the display. Short screens scroll the room and put the HUD at HUDX. Full pages use LX/LY.
SW, SH = width(), height()
SLIDE_PX, REBIRTH_X = 200, 240
PLAN_W, PLAN_H = 400, 240
SMALL = SH < PLAN_H
ROOMW = 344
HUDX = SMALL and ROOMW or 0
function view()
  if SMALL then return -28, mid(SH - PLAN_H, flr(SH / 2 - (P and P.y or CY)), -40) end
  return flr((SW - PLAN_W) / 2), flr((SH - PLAN_H) / 2)
end
function surround()
  local x, y = flr((SW - PLAN_W) / 2), flr((SH - PLAN_H) / 2)
  color(7) pattern(2) fillp_opaque(1)
  rectfill_wh(0, 0, SW, y) rectfill_wh(0, y + PLAN_H, SW, SH - y - PLAN_H)
  rectfill_wh(0, y, x, PLAN_H) rectfill_wh(x + PLAN_W, y, SW - x - PLAN_W, PLAN_H)
  pattern(0) fillp_opaque(0)
end
function LX(x) if SW < PLAN_W then return flr(x * SW / PLAN_W) end return x + flr((SW - PLAN_W) / 2) end
function LY(y) if SH < PLAN_H then return flr(y * SH / PLAN_H) end return y + flr((SH - PLAN_H) / 2) end
DOORS = {
  {0, -1, 200, FY0 - 10}, {1, 0, FX1 + 10, CY}, {0, 1, 200, FY1 + 10}, {-1, 0, FX0 - 10, CY}}
function tile_at(px, py)
  return flr((px - FX0) / T), flr((py - FY0) / T)
end
function tile_c(tx, ty) return FX0 + tx * T + T / 2, FY0 + ty * T + T / 2 end
