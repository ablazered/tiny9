-- name: Kerbal Space Program
-- id: ksp
-- how: ▲▼ throttle, ◄► pitch
--   Ⓐ next stage
--   Ⓑ SAS: hold, prograde, retrograde
--   Ⓧ map view, maneuver nodes
--   Ⓨ science, EVA, flag, recover
--   START / SELECT: time warp
--   VAB: Ⓧ panel, Ⓐ place, Ⓑ back
--   Orbit: Pe above 70 km
-- controls: A=stage/select B=SAS/back X=map/panel Y=actions dpad=pitch/throttle/move start=warp up select=warp down
-- screen: min 384x156
-- difficulty: easy normal hard
-- hints: yes
-- made-with: Tiny9 Lua
-- hook: a rocket you stacked yourself either reaches orbit or blows apart for a reason you can see; Jeb grins either way
-- design: staging: new 1 (Jumping Flea hop), more 2 (decoupler), twist 3 (boosters), mixed 4+ (orbit)
-- design: orbit: new 3 (reach space), more 4 (orbit Kerbin), twist 5 (maneuver node to Mun), mixed 6 (Mun landing)
-- design: science: new 1 (crew report on pad), more 2 (goo in flight), twist 4 (EVA report in space), mixed 6 (biomes)
-- design: chutes: new 1 (flea hop lands on chute), more 3 (reentry), twist 5 (heat shield), mixed 6

-- ===== small helpers =====
local PI, TAU = math.pi, math.pi * 2
local msin, mcos, msqrt, matan, mexp, mlog, mabs = math.sin, math.cos, math.sqrt, math.atan, math.exp, math.log, math.abs
local G0 = 9.81
-- Optional work (ground grid, pre-scaled pictures) is postponed while stat(1) is above this share, to leave headroom on the ESP32-S3.
FRAME_BUSY = 0.65
function wrapa(a) a = a % TAU if a > PI then a = a - TAU end return a end
function fmt1(v) return string.format("%.1f", v) end
function fdist(m)
  local a = mabs(m)
  if a < 10000 then return string.format("%.0fm", m) end
  if a < 1e7 then return string.format("%.1fkm", m / 1000) end
  if a < 1e10 then return string.format("%.0fMm", m / 1e6) end
  return string.format("%.1fGm", m / 1e9)
end
function fmoney(v)
  local s, neg = tostring(flr(mabs(v))), v < 0
  local o = ""
  while #s > 3 do o = "," .. sub(s, #s - 2) .. o s = sub(s, 1, #s - 3) end
  return (neg and "-" or "") .. s .. o
end
-- Kerbin time: 6 h days, 426 d years
function fclock(t)
  t = flr(t)
  local y = flr(t / 9201600) t = t - y * 9201600
  local d = flr(t / 21600) t = t - d * 21600
  local h = flr(t / 3600) t = t - h * 3600
  local m = flr(t / 60)
  return string.format("%dy, %dd, %02d:%02d:%02d", y, d, h, m, t - m * 60)
end
function fdur(t)
  t = flr(mabs(t))
  if t >= 21600 then return string.format("%dd %dh", flr(t / 21600), flr(t % 21600 / 3600)) end
  if t >= 3600 then return string.format("%dh %dm", flr(t / 3600), flr(t % 3600 / 60)) end
  if t >= 60 then return string.format("%dm %ds", flr(t / 60), t % 60) end
  return t .. "s"
end
PLAN_W, MID_X, MID_Y, STAR_H = 400, 200, 120, 200
GH, DY, GW, DX, COMPACT = 228, 0, PLAN_W, 0, false
CAMOX, CAMOY = 0, 0
function move_down(d) move_to(0, d) end
function move_to(dx, dy) CAMOX, CAMOY = -dx, -dy camera(CAMOX, CAMOY) end
function screen_size() GH = height() DY = GH - 228 GW = width() DX = GW - PLAN_W COMPACT = GH < 200 end
function lwin(sel, n, rows) return mid(1, sel - rows + 1, max(1, n - rows + 1)) end
function lmarks(first, rows, n, x, y0, y1)
  if first > 1 then rectfill(x - 1, y0 - 1, x + 6, y0 + 8, 0) print("▲", x, y0, 7) end
  if first + rows - 1 < n then rectfill(x - 1, y1 - 10, x + 6, y1 - 1, 0) print("▼", x, y1 - 9, 7) end
end
function box(x0, y0, x1, y1) rectfill(x0, y0, x1, y1, 0) rect(x0, y0, x1, y1, 7) end
function box2(x0, y0, x1, y1) rectfill(x0, y0, x1, y1, 0) rect(x0, y0, x1, y1, 7) rect(x0 + 2, y0 + 2, x1 - 2, y1 - 2, 7) end
function hatch(x0, y0, x1, y1, step) for y = y0, y1, step do line(x0, y, x1, y, 7) end end
function sinh(x) local e = mexp(x) return (e - 1 / e) / 2 end
function cosh(x) local e = mexp(x) return (e + 1 / e) / 2 end
function tanh(x) local e = mexp(2 * x) return (e - 1) / (e + 1) end

function outlined(rows)
  local w, h, out, N = #rows[1], #rows, {}, {}
  local function row(y) return rows[y] and "." .. rows[y] .. "." or string.rep(".", w + 2) end
  for y = -1, h + 2 do N[y] = {string.byte(row(y):gsub("[^#]#", "\1#"):gsub("#[^#]", "#\1"), 1, -1)} end
  for y = 0, h + 1 do
    local a, n, c, b = N[y - 1], N[y], N[y + 1], {string.byte(row(y), 1, -1)}
    for x = 1, w + 2 do if b[x] == 46 and (n[x] == 1 or a[x] == 35 or a[x] == 1 or c[x] == 35 or c[x] == 1) then b[x] = 111 end end
    out[y + 1] = string.char(table.unpack(b))
  end
  return out
end
-- Half size: a 2x2 block is ink with two ink pixels, or with one ink pixel and a clear one, so that 1 px outlines remain.
function halved(rows)
  local o, w = {}, #rows[1]
  for y = 1, #rows, 2 do
    local a, b, t = {string.byte(rows[y], 1, -1)}, rows[y + 1] and {string.byte(rows[y + 1], 1, -1)} or {}, {}
    for x = 1, w, 2 do
      -- 35 is "#" (ink), 46 is "." (clear, also used past the edge), any other code is paper
      local p1, p2, p3, p4 = a[x], a[x + 1] or 46, b[x] or 46, b[x + 1] or 46
      local ink = (p1 == 35 and 1 or 0) + (p2 == 35 and 1 or 0) + (p3 == 35 and 1 or 0) + (p4 == 35 and 1 or 0)
      local clear = p1 == 46 or p2 == 46 or p3 == 46 or p4 == 46
      t[#t + 1] = (ink >= 2 or ink == 1 and clear) and 35 or (p1 == 46 and p2 == 46 and p3 == 46 and p4 == 46) and 46 or 111
    end
    o[#o + 1] = string.char(table.unpack(t))
  end
  return o
end
function hmirror(rows) local o = {} for r in all(rows) do add(o, r .. string.reverse(r)) end return o end
function hflip(rows) local o = {} for r in all(rows) do add(o, string.reverse(r)) end return o end
function shape(w, h, f)
  local rows = {}
  for y = 0, h - 1 do
    local t = {}
    for x = 0, w - 1 do t[x + 1] = f(x, y, w, h) end
    rows[y + 1] = table.concat(t)
  end
  return rows
end
