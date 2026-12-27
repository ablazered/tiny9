-- Box world checks, run by tests/test_algo_box.c. dset(0) is the number of checks, and dset(1) is 1 when all checks pass.
local n = 0
local function ok(c, name) n += 1 if not c then error("FAIL " .. name, 2) end end
local function near(a, b, name, tol) ok(abs(a - b) <= (tol or 1e-4) * (1 + abs(b)), name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function eq(a, b, name) ok(a == b, name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function fails(f, ...) return not pcall(f, ...) end
local function farr(list) local a = array(#list, "f32") for i = 1, #list do a[i - 1] = list[i] end return a end

for _, name in ipairs{"boxes_move", "box_query", "segs_boxes", "gridmove", "gridbox", "vec_collide"} do ok(type(_ENV[name]) == "function", name .. " exists") end
eq(HIT_W, 8, "HIT_W") eq(HIT_A, 0, "HIT_A") eq(HIT_B, 1, "HIT_B") eq(HIT_T, 2, "HIT_T") eq(HIT_NX, 3, "HIT_NX") eq(HIT_NY, 4, "HIT_NY") eq(HIT_X, 5, "HIT_X") eq(HIT_Y, 6, "HIT_Y") eq(HIT_AUX, 7, "HIT_AUX")

local b = farr{0, 0, 8, 8,  50, -2, 10, 20}
local out = array(2 * HIT_W, "f32")
local x, y, nh = boxes_move(b, 2, 0, 100, 30, out)
near(x, 42, "slide x") near(y, 30, "slide keeps the tangential move") eq(nh, 1, "one hit")
eq(out[HIT_A], 0, "a is the mover") eq(out[HIT_B], 1, "b is the box") near(out[HIT_T], 0.42, "t") eq(out[HIT_NX], -1, "nx") eq(out[HIT_NY], 0, "ny") near(out[HIT_X], 42, "contact x") near(out[HIT_Y], 12.6, "contact y") eq(out[HIT_AUX], 0, "aux is 0")
eq(b[0], 0, "the mover is not written back") eq(b[1], 0, "y not written")
x, y, nh = boxes_move(b, 2, 0, 100, 30) near(x, 42, "no out: the same x") eq(nh, 1, "no out: the same count")
x, y, nh = boxes_move(b, 2, 0, 0, 0, out) eq(nh, 0, "goal = start: nothing") eq(x, 0, "start x") eq(y, 0, "start y")
eq(select("#", boxes_move(b, 2, 0, 3, 3)), 3, "three results")
local small = array(HIT_W, "f32")
local cr = farr{0, 0, 8, 8, 1, 0,  20, 0, 4, 8, 2, 0,  30, 0, 4, 8, 2, 0}
x, y, nh = boxes_move(cr, 3, 0, 100, 0, small, nil, 6) eq(nh, 1, "out too small: capped to the room") near(x, 100, "cross boxes do not stop the mover")
local big = array(4 * HIT_W, "f32") x, y, nh = boxes_move(cr, 3, 0, 100, 0, big, nil, 6) eq(nh, 2, "both cross boxes") eq(big[HIT_B], 1, "first") eq(big[HIT_W + HIT_B], 2, "second")
-- Stride 6: the type is at offset 4 and the layer is at offset 5.
local m = farr{0, 0, 8, 8, 0, 1,  20, 0, 4, 8, 1, 2,  40, 0, 4, 8, 1, 4}
x = boxes_move(m, 3, 0, 100, 0, nil, nil, 6) near(x, 12, "nil mask: every layer")
x = boxes_move(m, 3, 0, 100, 0, nil, -1, 6) near(x, 12, "-1: every layer")
x = boxes_move(m, 3, 0, 100, 0, nil, 4, 6) near(x, 32, "mask 4: only layer 4")
x = boxes_move(m, 3, 0, 100, 0, nil, 0, 6) near(x, 100, "mask 0 tests no box")
m[11] = 0 x = boxes_move(m, 3, 0, 100, 0, nil, 4, 6) near(x, 32, "layer 0 never collides under a mask") x = boxes_move(m, 3, 0, 100, 0, nil, nil, 6) near(x, 12, "but nil sees it")
ok(fails(boxes_move, b, 2, 0, 1, 1, nil, nil, 5), "stride 5 is an error") ok(fails(boxes_move, b, 2, 0, 1, 1, nil, nil, 3), "stride 3 is an error")
ok(fails(boxes_move, b, 2, 5, 1, 1), "a mover beyond the array is an error") ok(fails(boxes_move, b, 2, -1, 1, 1), "a negative mover")
ok(fails(boxes_move, {}, 2, 0, 1, 1), "a table is not an array") ok(fails(boxes_move, b, 2, 0, 1, 1, array(8, "u8")), "out must be f32")
eq(select(3, boxes_move(b, 99, 0, 100, 30)), 1, "n beyond the array is cut")
local rec10 = farr{0, 0, 8, 8, 0, 1, 7, 7, 7, 7,  50, -2, 10, 20, 1, 1, 7, 7, 7, 7}
x, y = boxes_move(rec10, 2, 0, 100, 30, nil, nil, 10) near(x, 42, "a wider record") near(y, 12.6, "touch: stop at the contact")
local function resp(t) local a = farr{0, 0, 8, 8, 0, 1,  50, -2, 10, 20, t, 1} return boxes_move(a, 2, 0, 100, 30, nil, nil, 6) end
x, y = resp(1) near(x, 42, "touch x") near(y, 12.6, "touch y")
x, y = resp(2) near(x, 100, "cross x") near(y, 30, "cross y")
x, y = resp(3) near(x, 42 - 58, "bounce x") near(y, 30, "bounce y")
x, y, nh = resp(4) near(x, 100, "one-way passes a sideways move") eq(nh, 0, "and reports nothing")
local ow = farr{10, 40, 8, 8, 0, 1,  0, 50, 100, 5, 4, 1}
x, y, nh = boxes_move(ow, 2, 0, 10, 80, out, nil, 6) near(y, 42, "lands on a one-way box") eq(nh, 1, "one hit") eq(out[HIT_NY], -1, "the normal points up")
ow[1] = 52 x, y, nh = boxes_move(ow, 2, 0, 10, 80, nil, nil, 6) near(y, 80, "below its top it passes") eq(nh, 0, "unreported")
local ins = farr{3, 3, 8, 8,  0, 0, 10, 10}
x, y, nh = boxes_move(ins, 2, 0, 5, 3, out) eq(nh, 0, "leaving the box it is in is not blocked") near(x, 5, "x")
x, y, nh = boxes_move(ins, 2, 0, 1, 3, out) eq(nh, 1, "going deeper is a hit at t = 0") eq(out[HIT_T], 0, "t = 0") eq(out[HIT_NX], 1, "toward the smaller penetration") eq(x, 3, "not pushed")
local pt = farr{0, 0, 0, 0,  50, -5, 10, 10}
x, y, nh = boxes_move(pt, 2, 0, 100, 0) near(x, 50, "a point mover stops at the box") eq(nh, 1, "one hit")
local gap = farr{10, -50, 8, 8,  0, 0, 10, 100,  18, 0, 10, 100}
x, y, nh = boxes_move(gap, 3, 0, 10, 150) eq(nh, 0, "the gap is passed") near(y, 150, "y")
local fast = farr{0, 0, 8, 8,  5000, -10, 1, 20}
x, y, nh = boxes_move(fast, 2, 0, 10000, 0) near(x, 4992, "no tunneling at 10000 px") eq(nh, 1, "one hit")
x, y, nh = boxes_move(b, 2, 0, 0 / 0, 0) eq(nh, 0, "a NaN goal reads as 0 in Lua")

do
  local w = farr{10.37, 92.13, 8, 8,  0, 100.25, 200, 10}
  local o, vy, y_rest = array(HIT_W, "f32"), 0, 100.25 - 8
  for f = 1, 1000 do
    vy += 0.31
    local px, py, hits = boxes_move(w, 2, 0, w[0], w[1] + vy, o)
    w[0], w[1] = px, py
    if hits > 0 then vy = 0 end
    if f > 30 then
      ok(hits == 1 and o[HIT_T] == 0 and py == y_rest, "frame " .. f .. " rests: hits " .. hits .. " y " .. tostr(py))
    end
  end
  n += 1
end

local q = farr{0, 0, 10, 10,  20, 0, 10, 10,  5, 5, 0, 8,  8, 8, 4, 4}
local qo = array(4 * HIT_W, "f32")
eq(box_query(q, 4, 8, 8, 4, 4, qo), 2, "two boxes overlap (the empty one is skipped)") eq(qo[HIT_A], -1, "a is -1") eq(qo[HIT_B], 0, "box 0") eq(qo[HIT_T], 0, "t") eq(qo[HIT_X], 8, "the query's top left") eq(qo[HIT_NX], 1, "the smaller push is +x") eq(qo[HIT_W + HIT_B], 3, "box 3")
eq(box_query(q, 4, 10, 0, 10, 8), 0, "touching edges are not overlap") eq(box_query(q, 4, 5, 5, 0, 0), 1, "a point inside") eq(box_query(q, 4, 0, 5, 0, 0), 0, "a point on an edge is outside")
eq(box_query(q, 4, 0, 0, 100, 100, farr{0, 0, 0, 0, 0, 0, 0, 0}), 1, "out holds one hit: capped") eq(box_query(q, 4, 0, 0, 100, 100), 3, "no out: counted")
eq(box_query(q, 99, 0, 0, 100, 100), 3, "n beyond the array is cut") ok(fails(box_query, q, 4, 0, 0, 1, 1, nil, nil, 5), "stride 5")
local ql = farr{0, 0, 10, 10, 0, 1,  0, 0, 10, 10, 0, 2}
eq(box_query(ql, 2, 1, 1, 2, 2, nil, 2, 6), 1, "mask 2 selects layer 2") eq(box_query(ql, 2, 1, 1, 2, 2, nil, nil, 6), 2, "nil: both") eq(box_query(ql, 2, 1, 1, 2, 2, nil, 0, 6), 0, "mask 0: none")

local sg = farr{0, 5, 30, 5,  0, 5, 30, 25,  12, 5, 40, 5}
local bx = farr{10, 0, 10, 10,  25, 0, 10, 10,  0, 20, 0, 5,  10, 12, 5, 5}
local so = array(8 * HIT_W, "f32")
eq(segs_boxes(sg, 3, bx, 4, so, 1), 5, "five hits in mode 1") near(so[HIT_T], 1 / 3, "entry t") eq(so[HIT_NX], -1, "the face entered") eq(so[HIT_X], 10, "entry point x") near(so[HIT_AUX], 2 / 3, "exit t")
eq(so[HIT_W + HIT_B], 1, "the second box of segment 0") eq(so[3 * HIT_W + HIT_A], 2, "segment 2 starts inside box 0") eq(so[3 * HIT_W + HIT_T], 0, "t = 0 when it starts inside")
eq(segs_boxes(sg, 3, bx, 4, so), 3, "mode 0: the nearest box of each segment") eq(segs_boxes(sg, 3, bx, 4), 3, "no out: the same count")
eq(segs_boxes(farr{0, 5, 30, 0}, 1, bx, 4, so, 3), 2, "mode 2: x, y, dx, dy")
eq(segs_boxes(farr{0, 10, 30, 10}, 1, bx, 4, so, 1), 0, "grazing a face is touching")
ok(fails(segs_boxes, sg, 4, bx, 4), "more segments than the array holds") ok(fails(segs_boxes, sg, 3, bx, 5), "more boxes than the array holds")
eq(segs_boxes(sg, 3, bx, 4, array(HIT_W, "f32"), 1), 1, "out holds one hit")
ok(fails(segs_boxes, sg, 3, bx, 4, so, 0, 4, 5), "bstride 5") ok(fails(segs_boxes, sg, 3, bx, 4, so, 0, 4, 3), "bstride 3")
local bt = farr{10, 0, 10, 10, 0, 1,  25, 0, 10, 10, 1, 2,  0, 20, 0, 5, 0, 1,  10, 12, 5, 5, 0, 0}
eq(segs_boxes(sg, 3, bt, 4, so, 1, 4, 6), 5, "bstride 6: all layers") eq(segs_boxes(sg, 3, bt, 4, so, 1, 4, 6, -1), 5, "mask -1: all layers")
eq(segs_boxes(sg, 3, bt, 4, so, 1, 4, 6, 2), 2, "mask 2: the layer 2 box only") eq(so[HIT_B], 1, "box 1") eq(so[HIT_W + HIT_A], 2, "segment 2")
eq(segs_boxes(sg, 3, bt, 4, so, 1, 4, 6, 0), 0, "mask 0: no box") eq(segs_boxes(sg, 3, bt, 4, so, 1, 4, 6, 1), 2, "mask 1: box 0")
eq(segs_boxes(sg, 3, bx, 4, so, 1, 4, 4, 2), 5, "bstride 4 has no layer: the mask is ignored")
ok(fails(segs_boxes, sg, 3, bt, 4, so, 1, 4, 6, 1) == false, "bstride 6 fits") ok(fails(segs_boxes, sg, 3, bt, 5, so, 1, 4, 6), "five boxes of stride 6 do not fit")

local function cross_check(cell, rounds)
  sheet(1, 16 * cell, 8 * cell, cell, cell) sheet(1) mapsel(0) map_size(16, 8)
  fsetr(0, 255, 0) fsetr(1, 1, 1)
  local g = array(16 * 8, "u8")
  local seed = 5 + cell
  local function r(m) seed = (seed * 1103515245 + 12345) & 0x7fffffff return (seed >> 8) % m end
  local moved = 0
  for round = 1, rounds do
    for i = 0, 127 do g[i] = (r(5) == 0) and 1 or 0 mset(i % 16, i \ 16, g[i]) end
    local bw, bh = 1 + r(12), 1 + r(12)
    local px, py = r(16 * cell + 20) - 10, r(8 * cell + 20) - 10
    local dx, dy = r(61) - 30, r(61) - 30
    local ax, ay, ahx, ahy = mapmove(px, py, bw, bh, dx, dy, 0)
    local bx2, by2, bhx, bhy = gridmove(g, 16, px, py, bw, bh, dx, dy, cell)
    ok(ax == bx2 and ay == by2 and ahx == bhx and ahy == bhy, "cell " .. cell .. " round " .. round .. ": gridmove " .. bx2 .. "," .. by2 .. "," .. bhx .. "," .. bhy .. " mapmove " .. ax .. "," .. ay .. "," .. ahx .. "," .. ahy)
    if ahx ~= 0 or ahy ~= 0 then moved += 1 end
  end
  ok(moved > rounds / 10, "the random cases hit walls")
  sheet(0)
end
cross_check(8, 150)
cross_check(5, 100)

local gm = array(4 * 3, "u8")
for i = 0, 3 do gm[8 + i] = 1 end
local gx, gy, ghx, ghy = gridmove(gm, 4, 4, 4, 8, 8, 3, 40) eq(gx, 7, "x free") eq(gy, 8, "y stops on the floor") eq(ghx, 0, "hx") eq(ghy, 1, "hy: standing on it")
gx, gy, ghx, ghy = gridmove(gm, 4, 4, 4, 8, 8, 100, 0) eq(gx, 4 + 100, "outside the grid is empty") eq(ghx, 0, "no wall")
gx, gy, ghx, ghy = gridmove(gm, 4, 4, 4, 8, 8, 100, 0, 8, nil, nil, true) eq(gx, 32 - 8, "outside true makes the outside solid") eq(ghx, 1, "hx 1")
gx, gy, ghx, ghy = gridmove(gm, 4, 4, 4, 8, 8, 100, 0, 8, -1) eq(gx, 4 + 100, "mask -1 does not wall the edge") eq(ghx, 0, "no wall with mask -1")
gm[1] = 128 gx, gy, ghx, ghy = gridmove(gm, 4, 0, 0, 8, 8, 20, 0) eq(gx, 0, "the default mask -1 sees a cell of value 128") eq(ghx, 1, "hx 1 on the 128 cell") gm[1] = 0
gx, gy = gridmove(gm, 4, 4, 0, 8, 8, 0.5, 0) eq(gx, 4.5, "half a pixel right") gx, gy = gridmove(gm, 4, 4.75, 0, 8, 8, -1.5, 0.25) eq(gx, 3.25, "x keeps its fraction") eq(gy, 0.25, "y too")
gx = gridmove(gm, 4, -0.5, 0, 8, 8, 0, 0) eq(gx, -0.5, "no move: x as it was")
gm[0] = 2 gx, gy, ghx, ghy = gridmove(gm, 4, 20, 0, 8, 8, -30, 0, 8, 1) eq(ghx, 0, "mask 1 does not see the value 2") gx, gy, ghx, ghy = gridmove(gm, 4, 20, 0, 8, 8, -30, 0, 8, 2) eq(ghx, -1, "mask 2 does") eq(gx, 8, "stops on the wall")
gm[0] = 0
local ow2 = array(4 * 3, "u8") for i = 0, 3 do ow2[8 + i] = 4 end
gx, gy, ghx, ghy = gridmove(ow2, 4, 4, 4, 8, 8, 0, 40, 8, nil, 4) eq(gy, 8, "a one-way floor stops a body that falls") eq(ghy, 1, "hy")
gx, gy, ghx, ghy = gridmove(ow2, 4, 4, 20, 8, 8, 0, -30, 8, nil, 4) eq(gy, -10, "and lets it up") eq(ghy, 0, "no hit going up")
gx, gy, ghx, ghy = gridmove(ow2, 4, 4, 4, 8, 8, 20, 0, 8, nil, 4) eq(ghx, 0, "and does not stop a sideways move")
ok(fails(gridmove, gm, 0, 0, 0, 8, 8, 1, 1), "width 0") ok(fails(gridmove, gm, 4, 0, 0, 8, 8, 1, 1, 0), "cell 0") ok(fails(gridmove, 5, 4, 0, 0, 8, 8, 1, 1), "not an array")
local zx, zy = gridmove(gm, 4, 0, 0, 0, 8, 5, 5) eq(zx, 0, "an empty box does not move") eq(zy, 0, "y")

local cnt, cx, cy = gridbox(gm, 4, 0, 0, 32, 24) eq(cnt, 4, "four solid cells") eq(cx, 0, "the first, row-major: x") eq(cy, 2, "y")
cnt, cx, cy = gridbox(gm, 4, 0, 0, 32, 16) eq(cnt, 0, "none") eq(cx, -1, "cx -1") eq(cy, -1, "cy -1")
cnt, cx, cy = gridbox(gm, 4, 9, 17, 8, 4) eq(cnt, 2, "a box of two cells") eq(cx, 1, "first x") eq(cy, 2, "first y")
cnt = gridbox(gm, 4, -20, -20, 100, 100, 8, 0x80, true) eq(cnt, 13 * 13 - 12, "mask 0x80 and outside count the cells outside, not the floor") eq(gridbox(gm, 4, -20, -20, 100, 100, 8, -1), 4, "mask -1 without outside: the floor only") eq(gridbox(gm, 4, 0, 0, 0, 5), 0, "an empty box touches nothing")
cnt, cx, cy = gridbox(gm, 4, 0, 8, 16, 4, 4) eq(cnt, 4, "cell 4: row 2 is y 8 to 11") eq(cy, 2, "row 2")

for _, kind in ipairs{"f32", "i32"} do
  local N, GW, GH, CELL = 200, 10, 8, 10
  local gr = array(GW * GH, "u8") srand(3) for i = 0, GW * GH - 1 do gr[i] = rnd(5) < 1 and 1 or 0 end
  local px, py, vx, vy = array(N, kind), array(N, kind), array(N, kind), array(N, kind)
  for i = 0, N - 1 do px[i], py[i], vx[i], vy[i] = rnd(100) - 10, rnd(80) - 10, rnd(9) - 4, rnd(9) - 4 end
  vec_step(px, py, vx, vy)
  local rx, ry, rvx, rvy = {}, {}, {}, {}
  for i = 0, N - 1 do rx[i], ry[i], rvx[i], rvy[i] = px[i], py[i], vx[i], vy[i] end
  local function solid(cx, cy) return cx >= 0 and cx < GW and cy >= 0 and cy < GH and gr[cy * GW + cx] ~= 0 end
  local want = 0
  for i = 0, N - 1 do
    local nx, ny, ox, oy = flr(rx[i] / CELL), flr(ry[i] / CELL), flr((rx[i] - rvx[i]) / CELL), flr((ry[i] - rvy[i]) / CELL)
    local bx3 = solid(nx, oy) local cx2 = bx3 and ox or nx local by3 = solid(cx2, ny)
    if bx3 or by3 then want += 1 end
    if bx3 or by3 then
      if bx3 then rx[i] -= rvx[i] rvx[i] *= -0.5 else rvx[i] *= 0.75 end
      if by3 then ry[i] -= rvy[i] rvy[i] *= -0.5 else rvy[i] *= 0.75 end
      if kind == "i32" then rvx[i], rvy[i] = flr(rvx[i]), flr(rvy[i]) end
    end
  end
  local got = vec_collide(px, py, vx, vy, N, gr, GW, CELL, 0.5, 0.75)
  eq(got, want, "vec_collide blocked count, " .. kind) ok(want > 10, "bodies were blocked")
  for i = 0, N - 1 do near(px[i], rx[i], "px " .. i .. kind) near(py[i], ry[i], "py " .. i .. kind) near(vx[i], rvx[i], "vx " .. i .. kind) near(vy[i], rvy[i], "vy " .. i .. kind) end
end
do
  local px, py, vx, vy = farr{15}, farr{5}, farr{5}, farr{0}
  local g1 = array(4, "u8") g1[1] = 1
  eq(vec_collide(px, py, vx, vy, 1, g1, 2, 10), 1, "a body that enters a solid cell goes back") eq(px[0], 10, "x undone") eq(vx[0], 0, "bounce 0: the velocity on x is 0")
  eq(vec_collide(px, py, vx, vy, 0, g1, 2, 10), 0, "n = 0") ok(fails(vec_collide, px, py, vx, 1, g1, 2, 10), "needs four arrays") ok(fails(vec_collide, px, py, vx, vy, 1, g1, 2, 0), "cell 0") ok(fails(vec_collide, px, py, vx, vy, 1, g1, 0, 10), "width 0")
end

do
  local MW = 12
  local tiles = array(MW * 4, "u8")
  for i = 0, MW - 1 do tiles[3 * MW + i] = 1 end
  for i = 8, 10 do tiles[1 * MW + i] = 2 end
  local boxes = farr{20, 0, 8, 8, 0, 1,   40, 24 - 8, 8, 8, 0, 1,   -100, 40, 20, 4, 0, 1}
  local count, hits = 3, array(8 * HIT_W, "f32")
  local p = {x = 20, y = 0, vx = 0, vy = 0}
  function step_player(p)
    p.vy += 1
    local x, y, hx, hy = gridmove(tiles, MW, p.x, p.y, 8, 8, p.vx, p.vy, 8, 1, 2)
    local n
    x, y, n = boxes_move(boxes, count, 0, x, y, hits, nil, 6)
    for k = 0, n - 1 do
      if hits[k * HIT_W + HIT_NX] ~= 0 then hx = hits[k * HIT_W + HIT_NX] > 0 and -1 or 1 end
      if hits[k * HIT_W + HIT_NY] ~= 0 then hy = hits[k * HIT_W + HIT_NY] < 0 and 1 or -1 end
    end
    p.x, p.y = x, y  boxes[0], boxes[1] = x, y
    if hx ~= 0 then p.vx = 0 end
    if hy ~= 0 then p.vy = 0 end
    return hy == 1, n
  end
  local function place(x, y, vx, vy) p.x, p.y, p.vx, p.vy = x, y, vx, vy boxes[0], boxes[1] = x, y end
  local grounded
  for f = 1, 60 do grounded = step_player(p) end
  eq(p.y, 16, "the player falls to the floor") ok(grounded, "and stands on it") eq(p.x, 20, "x is unchanged")
  p.vx = 2 for f = 1, 12 do step_player(p) end
  eq(p.x, 32, "stopped by the crate") eq(p.vx, 0, "the velocity on x is 0") eq(p.y, 16, "y is steady while pressing on the crate")
  for f = 1, 1000 do grounded = step_player(p) ok(grounded and p.y == 16 and p.x == 32, "1000-frame rest, frame " .. f .. ": " .. p.x .. "," .. p.y) end
  place(36, 0, 0, 0) for f = 1, 30 do grounded = step_player(p) end
  eq(p.y, 8, "lands on the crate") ok(grounded, "and stands on it") eq(p.x, 36, "x")
  place(70, 16, 0, -5) step_player(p) ok(p.y < 16, "rises through the one-way ledge from below: " .. p.y) for f = 1, 30 do grounded = step_player(p) end eq(p.y, 16, "and falls back to the floor") ok(grounded, "standing")
  place(70, -20, 0, 0) for f = 1, 30 do grounded = step_player(p) end eq(p.y, 0, "lands on the ledge from above (its top is y 8)") ok(grounded, "standing on it")
  local PLATFORM_INDEX = 2
  local plat = {x = 6, y = 12, px = 6, py = 12}
  boxes[12], boxes[13], boxes[14], boxes[15] = plat.x, plat.y, 20, 4
  place(plat.x + 4, 4, 0, 0) p.ride = nil
  for f = 1, 40 do
    plat.px, plat.py, plat.x = plat.x, plat.y, plat.x + 1
    if p.ride == PLATFORM_INDEX then p.x += plat.x - plat.px  p.y += plat.y - plat.py  boxes[0], boxes[1] = p.x, p.y end
    boxes[PLATFORM_INDEX * 6], boxes[PLATFORM_INDEX * 6 + 1] = plat.x, plat.y
    local on, nhits = step_player(p)
    p.ride = nil
    for k = 0, nhits - 1 do
      if hits[k * HIT_W + HIT_B] == PLATFORM_INDEX and hits[k * HIT_W + HIT_NY] < 0 then p.ride = PLATFORM_INDEX end
    end
    ok(p.ride == PLATFORM_INDEX and p.y == 4 and on, "frame " .. f .. " rides: " .. tostr(p.x) .. "," .. tostr(p.y))
    if f >= 2 then eq(p.x - plat.x, 3, "frame " .. f .. ": carried with the platform") end
  end
end

dset(0, n) dset(1, 1)
function _draw() end
