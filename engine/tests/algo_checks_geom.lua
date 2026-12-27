-- Run by tests/test_geom.c. dset(0) is the number of checks. dset(1) is 1 when all checks pass.
local n = 0
local function ok(c, name) n += 1 if not c then error("FAIL " .. name, 2) end end
local function near(a, b, name, tol) ok(abs(a - b) <= (tol or 1e-5) * (1 + abs(b)), name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function eq(a, b, name) ok(a == b, name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function fails(f, ...) return not pcall(f, ...) end

for _, name in ipairs{"rot", "polar", "dist", "dist2", "hypot", "unit", "approach", "round", "intercept", "rect_hit", "circ_hit", "circ_rect", "seg_hit", "in_poly"} do ok(type(_ENV[name]) == "function", name) end

local x, y = rot(1, 0, 0.25) near(x, 0, "quarter x", 1e-6) near(y, -1, "quarter y", 1e-6)
x, y = rot(1, 0, 0) eq(x, 1, "zero turns x") eq(y, 0, "zero turns y")
x, y = rot(3, 4, 0.5) near(x, -3, "half x") near(y, -4, "half y")
for k = 0, 63 do
  local t, px, py = k / 64, 3.5, -2.25
  local rx, ry = rot(px, py, t)
  near(rx, px * cos(t) - py * sin(t), "rot x " .. k) near(ry, px * sin(t) + py * cos(t), "rot y " .. k)
  local ux, uy = rot(1, 0, t) local a = atan2(ux, uy)
  ok(abs(a - t) < 1e-4 or abs(a - t) > 1 - 1e-4, "atan2 of rot(1, 0, " .. t .. ") is " .. tostr(a))
  local qx, qy = polar(2, t) near(qx, 2 * cos(t), "polar x " .. k) near(qy, 2 * sin(t), "polar y " .. k)
end
x, y = polar(1, 0.25) near(x, 0, "polar quarter x", 1e-6) near(y, -1, "polar quarter y", 1e-6)
x, y = rot() eq(x, 0, "rot of nothing")

eq(dist(0, 0, 3, 4), 5, "dist") eq(dist2(0, 0, 3, 4), 25, "dist2") eq(dist(1, 1, 1, 1), 0, "dist of a point") eq(dist(5, 5, 2, 1), 5, "dist is symmetric")
eq(hypot(-3, 4), 5, "hypot") eq(hypot(0, 0), 0, "hypot of zero") near(hypot(1e18, 1e18), 1.4142135e18, "hypot below 1e18 does not overflow", 1e-6)
x, y = unit(3, 4) near(x, 0.6, "unit x") near(y, 0.8, "unit y")
x, y = unit(0, 0) eq(x, 0, "unit of zero x") eq(y, 0, "unit of zero y")
x, y = unit(0, -2) eq(x, 0, "unit axis x") eq(y, -1, "unit axis y")
x, y = unit(1e-30, 0) near(x, 1, "unit of a vector whose square underflows") eq(y, 0, "unit underflow y")
x, y = unit(1e30, 1e30) near(x, 0.70710678, "unit of a vector whose square overflows")

eq(approach(5, 10, 3), 8, "approach up") eq(approach(9, 10, 3), 10, "approach stops at the target") eq(approach(5, 0, 3), 2, "approach down")
eq(approach(5, 10, -3), 8, "a negative step counts as its size") eq(approach(5, 10, 0), 5, "step 0") eq(approach(7, 7, 2), 7, "at the target")
eq(approach(0.5, 0, 0.25), 0.25, "approach with fractions")

eq(round(2.5), 3, "round 2.5") eq(round(-2.5), -3, "round -2.5") eq(round(2.4), 2, "round 2.4") eq(round(-0.4), 0, "round -0.4") eq(round(7), 7, "round of an integer")
eq(round(7, 5), 5, "round to 5") eq(round(7.5, 5), 10, "a half step goes away from zero") eq(round(-7.5, 5), -10, "negative half step") near(round(1.234, 0.01), 1.23, "round to 0.01")
ok(fails(round, 1, 0), "step 0 is an error") ok(fails(round, 1, -1), "a negative step is an error")

near(intercept(10, 0, 0, 0, 5), 2, "a still target") near(intercept(10, 0, -5, 0, 5), 1, "a target coming toward the shot (linear case)")
eq(intercept(10, 0, 5, 0, 5), nil, "a target leaving at the shot's speed") eq(intercept(10, 0, 10, 0, 5), nil, "a faster target leaving") eq(intercept(10, 0, 0, 0, 0), nil, "a shot of speed 0")
eq(intercept(0, 0, 3, 4, 1), 0, "a target at the muzzle") eq(intercept(10, 0, 0, 5, 5), nil, "a target crossing at the shot speed is never reached")

local t = intercept(30, -20, 4, 7, 10) local tx, ty = 30 + 4 * t, -20 + 7 * t near(hypot(tx, ty), 10 * t, "the shot meets the target at t")
t = intercept(-20, 5, 2, 1, 6) tx, ty = -20 + 2 * t, 5 + t near(hypot(tx, ty), 6 * t, "a target moving toward the muzzle")

local h, px, py = rect_hit(0, 0, 10, 10, 8, 2, 10, 10) ok(h == true, "overlap") eq(px, -2, "push x") eq(py, 0, "push y")
h, px, py = rect_hit(0, 0, 10, 10, 20, 0, 5, 5) eq(h, false, "separate") eq(px, 0, "no push x") eq(py, 0, "no push y")
h, px, py = rect_hit(0, 0, 10, 10, 10, 0, 5, 5) eq(h, false, "touching edges are not overlap") h = rect_hit(0, 0, 10, 10, 10, 10, 5, 5) eq(h, false, "touching corners")
h, px, py = rect_hit(4, 4, 2, 2, 0, 0, 10, 10) ok(h, "contained") eq(px, 6, "a tie goes along +x") eq(py, 0, "contained y")
h, px, py = rect_hit(0, 0, 10, 10, 2, 8, 6, 6) ok(h, "overlap from above") eq(px, 0, "push along y only") eq(py, -2, "push up")
h, px, py = rect_hit(2, 8, 6, 6, 0, 0, 10, 10) ok(h, "overlap from below") eq(py, 2, "push down")
ok(rect_hit(0, 0, 0, 5, 0, 0, 5, 5) == false, "a box of width 0 overlaps nothing") ok(rect_hit(0, 0, 5, 5, 1, 1, -3, 3) == false, "a negative size overlaps nothing")
ok(rect_hit(0, 0, 10, 10, 5, 5, 10, 10) == true, "if rect_hit(...) works as a test")
srand(11)
for i = 1, 300 do
  local ax, ay, aw, ah = rnd(40) - 20, rnd(40) - 20, rnd(15) + 0.25, rnd(15) + 0.25
  local bx, by, bw, bh = rnd(40) - 20, rnd(40) - 20, rnd(15) + 0.25, rnd(15) + 0.25
  local hit, qx, qy = rect_hit(ax, ay, aw, ah, bx, by, bw, bh)
  local over = ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah
  eq(hit, over, "rect_hit matches the overlap test " .. i)
  if hit then ok(not rect_hit(ax + qx, ay + qy, aw, ah, bx, by, bw, bh), "the pushed box is clear " .. i) ok(qx == 0 or qy == 0, "one axis " .. i) end
end

h, px, py = circ_hit(0, 0, 5, 8, 0, 5) ok(h, "circles overlap") near(px, -2, "circle push x") eq(py, 0, "circle push y")
h, px, py = circ_hit(0, 0, 3, 4, 3, 3) ok(h, "diagonal overlap") near(hypot(px, py), 3 + 3 - 5, "the push is the penetration depth") near(px / py, -4 / -3 * 1, "along the center line")
h, px, py = circ_hit(0, 0, 3, 6, 0, 3) eq(h, false, "touching circles") eq(px, 0, "touching push")
h, px, py = circ_hit(3, 3, 2, 3, 3, 4) ok(h, "concentric") eq(px, 6, "concentric pushes along +x") eq(py, 0, "concentric y")
h = circ_hit(0, 0, 1, 0.5, 0, 0.1) ok(h, "a small circle inside a big one")
eq(circ_hit(10, 10, 1, 30, 30, 1), false, "far apart") eq(circ_hit(0, 0, 0, 0, 0, 0), false, "two points are not circles that overlap")
for i = 1, 200 do
  local ax, ay, ar, bx, by, br = rnd(30), rnd(30), rnd(6) + 0.5, rnd(30), rnd(30), rnd(6) + 0.5
  local hit, qx, qy = circ_hit(ax, ay, ar, bx, by, br)
  eq(hit, dist(ax, ay, bx, by) < ar + br, "circ_hit matches the distance test " .. i)
  if hit then ok(dist(ax + qx, ay + qy, bx, by) >= ar + br - 1e-3, "the pushed circle is clear " .. i) end
end

h, px, py = circ_rect(-3, -4, 6, 0, 0, 10, 10) ok(h, "circle at a corner") near(hypot(px, py), 6 - 5, "corner depth") near(px / py, 3 / 4, "corner direction")
h, px, py = circ_rect(5, 11, 2, 0, 0, 10, 10) ok(h, "circle below the box") eq(px, 0, "circle below x") near(py, 1, "circle below push")
h, px, py = circ_rect(5, 12, 2, 0, 0, 10, 10) eq(h, false, "circle touching the box") 
h, px, py = circ_rect(2, 5, 1, 0, 0, 10, 10) ok(h, "center inside") near(px, -3, "out through the nearest side") eq(py, 0, "inside y")
h, px, py = circ_rect(5, 9, 1, 0, 0, 10, 10) ok(h, "center inside near the bottom") near(py, 2, "out through the bottom")
h, px, py = circ_rect(0, 5, 1, 0, 0, 10, 10) ok(h, "center on an edge") near(px, -1, "out of the edge")
eq(circ_rect(30, 30, 2, 0, 0, 10, 10), false, "far") eq(circ_rect(5, 5, 2, 0, 0, 0, 10), false, "an empty box")

local hh, sx, sy, st = seg_hit(0, 0, 10, 10, 0, 10, 10, 0) ok(hh, "crossing") near(sx, 5, "x") near(sy, 5, "y") near(st, 0.5, "t")
hh, sx, sy, st = seg_hit(0, 0, 10, 0, 0, 5, 10, 5) eq(hh, false, "parallel") eq(st, 0, "t without a hit")
eq(seg_hit(0, 0, 10, 0, 2, 0, 8, 0), false, "collinear") eq(seg_hit(0, 0, 1, 1, 5, 0, 5, 9), false, "the lines cross beyond the segments")
hh, sx, sy, st = seg_hit(0, 0, 10, 0, 5, 0, 5, 5) ok(hh, "an end point on the other segment") near(st, 0.5, "T junction t") near(sx, 5, "T junction x")
hh, sx, sy, st = seg_hit(0, 0, 10, 0, 10, 0, 10, 5) ok(hh, "a shared end point") eq(st, 1, "shared end t")
eq(seg_hit(3, 3, 3, 3, 0, 0, 10, 10), false, "a segment of length 0")
hh, sx, sy, st = seg_hit(10, 10, 0, 0, 0, 10, 10, 0) ok(hh, "reversed first segment") near(st, 0.5, "t is along the first")

local poly = {0, 0, 10, 0, 10, 10, 5, 4, 0, 10}
eq(in_poly(poly, 5, 2), true, "inside") eq(in_poly(poly, 5, 8), false, "in the notch") eq(in_poly(poly, 20, 5), false, "outside") eq(in_poly(poly, -1, 5), false, "left of the polygon")
eq(in_poly(poly, 9.5, 9), true, "inside the right lobe") eq(in_poly(poly, 0.5, 9), true, "inside the left lobe")
eq(in_poly(poly, 5, 2, 3), true, "the first 3 points") eq(in_poly(poly, 5, 8, 3), false, "n = 3 triangle") eq(in_poly(poly, 9, 5, 3), true, "inside the triangle of 3 points")
eq(in_poly(poly, 5, 2, 2), false, "fewer than 3 points") eq(in_poly(poly, 5, 2, 0), false, "n = 0") eq(in_poly({}, 1, 1), false, "an empty polygon") eq(in_poly(poly, 5, 2, 99), true, "n beyond the table is cut")
eq(in_poly({0, 0, 10, 0, 10, 10, 5}, 8, 2), true, "an odd number of values: the last is dropped")
local a = array(10, "f32") for i, v in ipairs(poly) do a[i - 1] = v end
eq(in_poly(a, 5, 2), true, "array inside") eq(in_poly(a, 5, 8), false, "array notch") eq(in_poly(a, 9, 5, 3), true, "array n")
local ai = array(8, "i16") for i, v in ipairs{0, 0, 10, 0, 10, 10, 0, 10} do ai[i - 1] = v end
eq(in_poly(ai, 5, 5), true, "an i16 array") eq(in_poly(ai, 11, 5), false, "an i16 array outside")
eq(in_poly({1, 1, 5, 1, 5, 5, 1, 5}, 1, 3), true, "a vertex row: the left edge counts for points on it only on one side") eq(in_poly({1, 1, 5, 1, 5, 5, 1, 5}, 5, 3), false, "the right edge is outside")
ok(fails(in_poly, 5, 1, 1), "a number is not a polygon") ok(fails(in_poly, "x", 1, 1), "a string is not a polygon")
eq(in_poly({0, 0, 10, 5, 0, 10}, 1, 5), true, "a ray through a vertex") eq(in_poly({0, 0, 10, 5, 0, 10}, 12, 5), false, "a ray through a vertex, outside")

dset(0, n) dset(1, 1)
function _draw() end
