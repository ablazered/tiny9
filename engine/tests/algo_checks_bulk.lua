-- tests/test_algo.c concatenates this file between algo_checks_basic.lua and algo_checks_grid.lua.
local function fa(list) local a = array(#list, "f32") for i = 1, #list do a[i - 1] = list[i] end return a end
local function near(x, y, name) ok(abs(x - y) <= 1e-4 * (1 + abs(y)), name .. ": " .. tostr(x) .. " ~= " .. tostr(y)) end

section(function()
  local a, b = fa({1, 2, 3, 4}), fa({10, 20, 30, 40})
  ok(a:add(b) == a, "add returns the array") eq(lst(a), "11,22,33,44", "add")
  a:add(b, -0.5) eq(lst(a), "6,12,18,24", "add with k")
  a:add(b, 1, 1, 2) eq(lst(a), "6,32,48,24", "add from i, n elements (b from the same i)")
  a:add(b, 1, 0, 1, 1, 3) eq(lst(a), "46,32,48,24", "add with bi: b's element 3 into a's 0")
  local r = fa({0, 0, 0, 0, 0, 0, 0, 0})
  for i = 0, 7 do r[i] = i + 1 end
  r:add(r, 1, 0, 2, 4, 2, 4) eq(lst(r), "4,2,3,4,12,6,7,8", "array of records: x += vx")
  r:add(r, 2, 1, 2, 4, 3, 4) eq(lst(r), "4,10,3,4,12,22,7,8", "array of records: y += 2 * vy")
  local o = fa({1, 1, 1, 1}) o:add(o, 1, 1, 3, 1, 0, 1) eq(lst(o), "1,2,3,4", "overlapping spans go in index order (a running sum)")
  local s = arr({1, 2, 3}, "i16") s:add(arr({10, 10, 10}, "u8"), 1.5) eq(lst(s), "16,17,18", "an integer array stores the floored result")
  local u = arr({250}, "u8") u:add(arr({10}, "u8")) eq(lst(u), "4", "a u8 sum wraps like a write")
  local c = fa({1, 2, 3}) c:add(fa({5}), 1, 0, 9) eq(lst(c), "6,2,3", "n is cut to the shorter array")
  c:add(fa({1, 1, 1}), 1, 5) eq(lst(c), "6,2,3", "a start outside changes nothing")
  ok(fails(function() c:add(fa({1}), 1, 0, 1, 0) end), "a step of 0 is refused") ok(fails(function() c:add(5) end), "b must be an array")
  local m = fa({1, 2, 3, 4}) m:mul(2) eq(lst(m), "2,4,6,8", "mul by a number") m:mul(fa({1, 0.5, 2, 0.25})) eq(lst(m), "2,2,12,2", "mul by an array")
  m:mul(0, 1, 2) eq(lst(m), "2,0,0,2", "mul over a range")
  local q = fa({-5, 0.5, 9, 3}) q:clamp(0, 4) eq(lst(q), "0,0.5,4,3", "clamp") q:clamp(1, 2, 1, 1) eq(lst(q), "0,1,4,3", "clamp over one element")
  local w = fa({-1, 0, 5.5, 6, 13, -7}) w:wrap(0, 6) eq(lst(w), "5,0,5.5,0,1,5", "wrap into [0, 6)")
  local d = arr({-180, 190, 540, 359}, "i32") d:wrap(-180, 180) eq(lst(d), "-180,-170,-180,-1", "wrap angles")
  local z = fa({3}) z:wrap(5, 5) eq(lst(z), "3", "an empty range wraps nothing")
  local l = fa({0, 10, 20}) l:lerp(fa({10, 10, 0}), 0.5) eq(lst(l), "5,10,10", "lerp") l:lerp(fa({100}), 1, 2, 1, 1, 0) eq(lst(l), "5,10,100", "lerp with t = 1 assigns, from b's element 0")
  local big = array(300, "f32") for i = 0, 299 do big[i] = i end local ref = {} for i = 0, 299 do ref[i] = i + 0.25 * (299 - i) end
  local rev = array(300, "f32") for i = 0, 299 do rev[i] = 299 - i end big:add(rev, 0.25) for i = 0, 299 do near(big[i], ref[i], "add on 300 elements " .. i) end
end)

section(function()
  local px, py, vx, vy = fa({0, 10, 5}), fa({0, 0, 5}), fa({1, -2, 3}), fa({0, 1, 4})
  vec_step(px, py, vx, vy) eq(lst(px), "1,8,8", "vec_step moves x") eq(lst(py), "0,1,9", "vec_step moves y") eq(lst(vx), "1,-2,3", "velocities stay")
  vec_step(px, py, vx, vy, 1) eq(lst(px), "2,8,8", "vec_step n") 
  vec_step(px, py, vx, vy, 3, 0.5) eq(lst(vx), "0.5,-1,1.5", "drag keeps 1 - drag of the velocity") eq(lst(px), "2.5,7,9.5", "and the body moves with the slowed velocity")
  local cx, cy, cvx, cvy = fa({0, 0}), fa({0, 0}), fa({3, 0.5}), fa({4, 0}) vec_step(cx, cy, cvx, cvy, 2, 0, 2.5)
  near(cvx[0], 1.5, "maxspeed cuts a velocity of 5 to 2.5 (x)") near(cvy[0], 2, "and y") near(cx[0], 1.5, "the capped body moves by it") near(cvx[1], 0.5, "a slower body is not touched") near(cx[1], 0.5, "and moves by its own velocity")
  local iy = arr({0, 0}, "i16") local ix = arr({0, 0}, "i16") vec_step(ix, iy, arr({3, -3}, "i16"), arr({1, 1}, "i16")) eq(lst(ix), "3,-3", "integer arrays") eq(lst(iy), "1,1", "integer arrays y")
  local n = 200 local ax, ay, bx, by = array(n, "f32"), array(n, "f32"), array(n, "f32"), array(n, "f32") srand(3)
  local rx, ry, rvx, rvy = {}, {}, {}, {} for i = 0, n - 1 do ax[i], ay[i], bx[i], by[i] = rnd(100) - 50, rnd(100) - 50, rnd(8) - 4, rnd(8) - 4 rx[i], ry[i], rvx[i], rvy[i] = ax[i], ay[i], bx[i], by[i] end
  vec_step(ax, ay, bx, by, n, 0.1, 3)
  for i = 0, n - 1 do
    local ux, uy = rvx[i] * 0.9, rvy[i] * 0.9 local s = sqrt(ux * ux + uy * uy) if s > 3 then ux, uy = ux * 3 / s, uy * 3 / s end
    near(ax[i], rx[i] + ux, "vec_step against Lua x " .. i) near(ay[i], ry[i] + uy, "vec_step against Lua y " .. i) near(bx[i], ux, "vec_step velocity " .. i)
  end
  ok(fails(function() vec_step(px, py, vx) end), "vec_step needs four arrays")
end)

section(function()
  local function ref_hit(x0, y0, dx, dy, cx, cy, r)
    local fx, fy = x0 - cx, y0 - cy local a = dx * dx + dy * dy local b = 2 * (fx * dx + fy * dy) local cc = fx * fx + fy * fy - r * r
    if cc <= 0 then return 0 end if a == 0 then return nil end
    local disc = b * b - 4 * a * cc if disc < 0 then return nil end
    local t = (-b - sqrt(disc)) / (2 * a) if t >= 0 and t <= 1 then return t end return nil
  end
  local segs, circ = fa({0, 0, 10, 0,   0, 5, 10, 5,   0, 0, 0, 0}), fa({5, 0, 1,   8, 0, 1,   50, 50, 2,   5, 5, 0.5})
  local out = array(30, "f32")
  eq(segs_circles(segs, 3, circ, 4, out), 2, "two segments hit") eq(lst(out, 0, 5), "0,0,0.4,1,3,0.45", "seg 0 meets circle 0 at t = 0.4 (the nearer of two), seg 1 meets circle 3")
  local list = segs_circles(segs, 3, circ, 4) eq(#list, 2, "a list without out") eq(list[1][1] .. "," .. list[1][2], "0,0", "{seg, circle, t}, from 0") near(list[1][3], 0.4, "t")
  eq(segs_circles(segs, 3, circ, 4, out, 1), 3, "every hit") eq(lst(out, 0, 8), "0,0,0.4,0,1,0.7,1,3,0.45", "by segment, then t")
  local shared = array(12, "f32") for i = 0, 11 do shared[i] = segs[i] end
  eq(segs_circles(shared, 3, circ, 4, shared), 2, "out is the segments array: the hits are found before they are written") eq(lst(shared, 0, 5), "0,0,0.4,1,3,0.45", "the same hits as with a separate out")
  eq(segs_circles(segs, 0, circ, 4, out), 0, "no segments") eq(segs_circles(segs, 3, circ, 0, out), 0, "no circles") eq(#segs_circles(segs, 3, circ, 0), 0, "no circles, a list")
  eq(segs_circles(fa({20, 0, 10, 0}), 1, circ, 4, out), 0, "a segment past the circles") eq(segs_circles(fa({1, 0, 3, 0}), 1, circ, 4, out), 0, "a segment that stops short")
  eq(segs_circles(fa({5, 0, 6, 0}), 1, circ, 4, out), 1, "a start inside a circle") eq(out[2], 0, "its index") eq(out[2 + 1], 0, "at t = 0")
  eq(segs_circles(fa({0, 0, 3, 0}), 1, fa({3.5, 0, 1}), 1, out), 1, "ends inside") near(out[2], 0.8333, "entry at t = 0.833")
  local p = fa({0, 0, 10, 0,  0, 0, 3, 0}) eq(segs_circles(fa({0, 0, 10, 0}), 1, fa({5, 0, 1,  5, 0, 1}), 2, out), 1, "equal circles: one hit, the lower index") eq(out[1], 0, "index 0")
  local d = fa({0, 0, 10, 0}) eq(segs_circles(d, 1, circ, 4, out, 2), 1, "mode 2: x, y, dx, dy") eq(out[1], 0, "same circle")
  local rec = fa({0, 0, 10, 0, 99, 99,   0, 5, 10, 5, 99, 99}) eq(segs_circles(rec, 2, circ, 4, out, 0, 6), 2, "records of 6 numbers") eq(lst(out, 0, 5), "0,0,0.4,1,3,0.45", "the same hits")
  local crec = fa({5, 0, 1, 7,  8, 0, 1, 7}) eq(segs_circles(fa({0, 0, 10, 0}), 1, crec, 2, out, 1, 4, 4), 2, "circles with a 4-number stride") eq(lst(out, 0, 5), "0,0,0.4,0,1,0.7", "found")
  local small = array(3, "f32") eq(segs_circles(segs, 3, circ, 4, small, 1), 1, "a full out keeps what fits") 
  ok(fails(function() segs_circles(segs, 3, circ, 4, array(9, "i32")) end), "out must be f32") ok(fails(function() segs_circles(segs, 9, circ, 4, out) end), "more segments than the array holds")
  ok(fails(function() segs_circles(segs, 3, circ, 4, out, 0, 3) end), "a stride below 4") ok(fails(function() segs_circles(5, 3, circ, 4, out) end), "arrays required")
  srand(11) local ns, nc = 120, 60 local S, C = array(ns * 4, "f32"), array(nc * 3, "f32")
  for i = 0, ns - 1 do local x, y = rnd(400), rnd(240) S[4 * i], S[4 * i + 1], S[4 * i + 2], S[4 * i + 3] = x, y, x + rnd(60) - 30, y + rnd(60) - 30 end
  for c = 0, nc - 1 do C[3 * c], C[3 * c + 1], C[3 * c + 2] = rnd(400), rnd(240), 3 + rnd(12) end
  local big, all = array(ns * 3, "f32"), array(ns * nc * 3, "f32")
  local hit_first, hit_all = segs_circles(S, ns, C, nc, big), segs_circles(S, ns, C, nc, all, 1)
  local want_first, want_all = {}, {}
  for s = 0, ns - 1 do local best, bt for c = 0, nc - 1 do
    local t = ref_hit(S[4 * s], S[4 * s + 1], S[4 * s + 2] - S[4 * s], S[4 * s + 3] - S[4 * s + 1], C[3 * c], C[3 * c + 1], C[3 * c + 2])
    if t then want_all[#want_all + 1] = {s, c, t} if not bt or t < bt then best, bt = c, t end end end
    if bt then want_first[#want_first + 1] = {s, best, bt} end end
  eq(hit_first, #want_first, "random scene: first hits") eq(hit_all, #want_all, "random scene: all hits") ok(hit_first > 10, "the scene has hits")
  for k, w in ipairs(want_first) do eq(big[3 * k - 3], w[1], "first hit seg " .. k) eq(big[3 * k - 2], w[2], "first hit circle " .. k) near(big[3 * k - 1], w[3], "first hit t " .. k) end
  table.sort(want_all, function(p, q) if p[1] != q[1] then return p[1] < q[1] end if abs(p[3] - q[3]) > 1e-4 then return p[3] < q[3] end return p[2] < q[2] end)
  for k, w in ipairs(want_all) do eq(all[3 * k - 3], w[1], "all hits seg " .. k) near(all[3 * k - 1], w[3], "all hits t " .. k) end
end)
