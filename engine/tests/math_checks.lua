-- Run by tests/test_math.c. dset(0) is the number of checks. dset(1) is 1 if all checks pass.
local n = 0
local function ok(c, name) n += 1 if not c then error("FAIL " .. name, 2) end end
local function eq(a, b, name) ok(a == b, name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function fails(f, ...) return not pcall(f, ...) end
local function near(a, b, name) ok(abs(a - b) <= 1e-5 * (1 + abs(b)), name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function arr(list, kind) local a = array(#list, kind or "f32") for i = 1, #list do a[i - 1] = list[i] end return a end
local function lst(a) local t = {} for i = 0, #a - 1 do t[#t + 1] = a[i] end return table.concat(t, ",") end

local function ref_count(g, w, h, x, y, r, v, diag)
  local c = 0
  for yy = y - r, y + r do for xx = x - r, x + r do
    if xx >= 0 and xx < w and yy >= 0 and yy < h and not (xx == x and yy == y) and (diag or xx == x or yy == y) then
      local cell = g[yy * w + xx]
      if v == nil and cell ~= 0 or v ~= nil and cell == v then c += 1 end
    end
  end end
  return c
end

local function check_neighbors(src_kind, dst_kind, w, h, r, v, diag, name)
  local g, s = {}, array(w * h, src_kind)
  for i = 0, w * h - 1 do local x = rnd(4) \ 1 g[i] = x < 2 and 0 or x - 1 s[i] = g[i] end
  local d = array(w * h, dst_kind)
  ok(d:neighbors(s, w, r, v, diag) == d, name .. " returns dst")
  for y = 0, h - 1 do for x = 0, w - 1 do
    eq(d[y * w + x], ref_count(g, w, h, x, y, r, v, diag), name .. " at " .. x .. "," .. y)
  end end
end

srand(11)
for _, kinds in ipairs({{"u8", "u8"}, {"i16", "i32"}, {"f32", "f32"}, {"u8", "i16"}}) do
  for _, r in ipairs({1, 2}) do for _, diag in ipairs({true, false}) do for _, v in ipairs({"none", 1, 2}) do
    check_neighbors(kinds[1], kinds[2], 9, 7, r, v ~= "none" and v or nil, diag, kinds[1] .. ">" .. kinds[2] .. " r" .. r .. " diag " .. tostr(diag) .. " v " .. tostr(v))
  end end end
end
do
  local s = arr({1, 1, 1, 1, 1, 1, 1, 1, 1}, "u8") local d = array(9, "u8")
  d:neighbors(s, 3) eq(lst(d), "3,5,3,5,8,5,3,5,3", "the defaults are r = 1, nonzero, diagonals: corners 3, edges 5, center 8")
  d:neighbors(s, 3, 1, nil, false) eq(lst(d), "2,3,2,3,4,3,2,3,2", "diag false counts the cross only: outside is 0")
  d:neighbors(s, 3, 1, 7) eq(lst(d), "0,0,0,0,0,0,0,0,0", "no cell holds 7")
  d:neighbors(arr({0, 2, 0, 0, 2, 2, 0, 0, 0}, "u8"), 3, 1, 2) eq(lst(d), "2,2,3,2,2,2,1,2,2", "v = 2, the center cell is not counted")
  local a = arr({1, 1, 1, 1, 1, 1}, "u8") local b = array(6, "u8") b:neighbors(a, 3, 5) eq(lst(b), "5,5,5,5,5,5", "a window larger than the grid sees every other cell")
  local sh = array(4, "u8") sh:fill(9) sh:neighbors(s, 3) eq(lst(sh), "3,5,3,5", "a shorter dst gets the cells that fit")
  local odd = arr({1, 1, 1, 1, 1, 1, 1}, "u8") local o = array(7, "u8") o:fill(9) o:neighbors(odd, 3) eq(lst(o), "3,5,3,3,5,3,9", "a grid of floor(n / w) rows: the last cell is untouched")
  local big = array(400, "u8") big:fill(1) local c = array(400, "u8") c:neighbors(big, 20, 9) eq(c[210], (19 * 19 - 1) & 255, "a count is stored like a write of dst[i]")
  local f = arr({0.5, 0.5, 0, 0.5}, "f32") local fd = array(4, "u8") fd:neighbors(f, 2, 1, 0.5) eq(lst(fd), "2,2,3,2", "an f32 grid is compared with the number")
  ok(fails(function() d:neighbors(s, 0) end), "a width of 0 is refused") ok(fails(function() d:neighbors(s, 3, 0) end), "a radius of 0 is refused")
  ok(fails(function() s:neighbors(s, 3) end), "dst and src must differ") ok(fails(function() d:neighbors(5, 3) end), "src must be an array")
  local sub = array(18, "u8") ok(fails(function() sub:neighbors(sub, 3) end), "the same array is refused")
end

local X = {-1.5, 0, 0.25, 0.5, 2, 9, -4, 100, 0.125, 7}
local Y = {2, -1, 0.5, 0.5, -3, 3, 4, 0.25, 1, -7}
local function each(op, f, bk)
  local a, b = arr(X), arr(Y) a:op(op, bk and b or nil)
  for i = 1, #X do eq(a[i - 1], f(X[i], Y[i]), op .. " " .. i) end
  ok(arr(X):op(op, bk and b or nil) ~= nil, op .. " returns a")
end
each("sqrt", function(x) return sqrt(x) end) each("abs", function(x) return abs(x) end) each("floor", function(x) return flr(x) end)
each("sin", function(x) return sin(x) end) each("cos", function(x) return cos(x) end)
each("min", function(x, y) return min(x, y) end, true) each("max", function(x, y) return max(x, y) end, true)
each("atan2", function(x, y) return atan2(x, y) end, true)
each("div", function(x, y) return x / y end, true)
do
  local a = arr({1, 2, 3}) a:op("div", 0) ok(a[0] > 1e30 and a[1] > 1e30, "div by 0 gives inf in f32")
  eq(sin(0.25), -1, "the engine sin is inverted") local q = arr({0.25, 0, 0.5, 0.75}) q:op("sin") eq(lst(q), "-1,0,0,1", "sin in turns, inverted")
  q = arr({0, 0.25, 0.5}) q:op("cos") eq(lst(q), "1,0,-1", "cos in turns")
  local t = arr({0, 0, 1, -1}) local u = arr({1, -1, 0, 0}) t:op("atan2", u) eq(lst(t), "0.75,0.25,0,0.5", "atan2(dx, dy) in turns, y down")
  eq(atan2(0, -1), 0.25, "the engine atan2(0, -1) is 0.25") local w = arr({0}) w:op("atan2", arr({-1})) eq(w[0], 0.25, "a:op atan2 follows it")
  local m = arr({4, 9, 16, 25}) m:op("div", 2) eq(lst(m), "2,4.5,8,12.5", "div by a number") m:op("min", 5) eq(lst(m), "2,4.5,5,5", "min with a number") m:op("max", 3) eq(lst(m), "3,4.5,5,5", "max with a number")
  local s = arr({-9, 4, -9, 16}) s:op("sqrt") eq(lst(s), "0,2,0,4", "sqrt of a negative number is 0, as the engine's")
  local i = arr({-3, 4, -5}, "i16") i:op("abs") eq(lst(i), "3,4,5", "abs on an i16 array") i:op("div", 2) eq(lst(i), "1,2,2", "an integer array stores the floored result")
  local u8 = arr({250, 3}, "u8") u8:op("max", 300) eq(lst(u8), "44,44", "a u8 result wraps like a write")
  local r = arr({1, 100, 3, 200, 5, 300, 7, 400}) r:op("sqrt", nil, 1, 3, 2) near(r[1], 10, "a span with i, n and step: the second field of each record") near(r[3], sqrt(200), "second record") near(r[5], sqrt(300), "third record") ok(r[0] == 1 and r[2] == 3 and r[7] == 400, "the other fields stay")
  local b = arr({4, 4, 4}) local c = arr({1, 2, 3, 4, 5}) c:op("div", b) eq(lst(c), "0.25,0.5,0.75,4,5", "b shorter than a cuts the span")
  local rb = arr({50, 0, 60, 0, 5, 0}) local ra = arr({10, 10, 20, 20, 30, 30}) ra:op("max", rb, 0, 3, 2) eq(lst(ra), "50,10,60,20,30,30", "b has a's start and step")
  local rc = arr({5, 0, 5, 0}) local rd = arr({1, 9, 7, 9}) rc:op("min", rd, 0, 2, 2) eq(lst(rc), "1,0,5,0", "b read at the same start and step")
  local z = arr({4}) z:op("sqrt", nil, 5) eq(lst(z), "4", "a start outside changes nothing")
  ok(fails(function() z:op("tan") end), "an unknown name is refused") ok(fails(function() z:op("div") end), "a binary operation needs b or k")
  ok(fails(function() z:op("div", nil, 0, 1, 0) end), "a step of 0 is refused") ok(fails(function() z:op("div", "x") end), "b must be an array or a number")
end

do
  local g = arr({0, 10, 20, 30, 40, 50}, "f32")
  eq(sample(g, 3, 0.5, 0.5), 0, "a cell center gives the cell") eq(sample(g, 3, 1.5, 0.5), 10, "center (1, 0)") eq(sample(g, 3, 2.5, 1.5), 50, "center (2, 1)")
  eq(sample(g, 3, 1, 0.5), 5, "halfway between two cells") eq(sample(g, 3, 1, 1), 20, "the middle of four cells: (0 + 10 + 30 + 40) / 4")
  near(sample(g, 3, 1.25, 0.5), 7.5, "a quarter of the way") near(sample(g, 3, 0.5, 0.75), 7.5, "a quarter of the way down")
  eq(sample(g, 3, -5, -5), 0, "the edge repeats on the left and top") eq(sample(g, 3, 99, 99), 50, "and on the right and bottom") eq(sample(g, 3, 99, 0.5), 20, "right edge, top row")
  eq(sample(g, 3, 0, 0.5, 0, 1), 10, "wrap x: halfway between cell 2 and cell 0 of the row is (20 + 0) / 2") eq(sample(g, 3, 0.5, 0, 0, 2), 15, "wrap y: halfway between row 1 and row 0 of the column: (30 + 0) / 2")
  eq(sample(g, 3, 3.5, 0.5, 0, 1), 0, "wrap x: one width right is the same cell") eq(sample(g, 3, -0.5, 0.5, 0, 1), 20, "wrap x: left of cell 0 is the last cell")
  eq(sample(g, 3, 1.9, 0.1, 1), 10, "nearest reads the cell that holds the point") eq(sample(g, 3, 2.99, 1.99, 1), 50, "nearest, last cell") eq(sample(g, 3, -3, 7, 1), 30, "nearest, edges repeat")
  eq(sample(g, 3, -0.5, 0.5, 1, 1), 20, "nearest with wrap x") eq(sample(g, 3, 0.5, 2.5, 1, 2), 0, "nearest with wrap y: row 2 is row 0")
  local u = arr({0, 255}, "u8") eq(sample(u, 2, 1, 0.5), 127.5, "a u8 grid") local i = arr({-100, 100}, "i16") eq(sample(i, 2, 1, 0.5), 0, "an i16 grid")
  local xs, ys, out = arr({0.5, 1, 1.5}), arr({0.5, 1, 0.5}), array(3, "f32")
  ok(sample(g, 3, xs, ys, out) == out, "the array form returns out") eq(lst(out), "0,20,10", "the array form")
  local o2 = array(2, "f32") sample(g, 3, xs, ys, o2, 1) eq(lst(o2), "0,40", "nearest, out shorter than the points")
  local o3 = array(3, "f32") o3:fill(-1) sample(g, 3, xs, ys, o3, 0, 0, 1) eq(lst(o3), "0,-1,-1", "n = 1")
  ok(fails(function() sample(g, 0, 1, 1) end), "a width of 0 is refused") ok(fails(function() sample(g, 3, 1, 1, 2) end), "mode 2 is refused") ok(fails(function() sample(5, 3, 1, 1) end), "the grid must be an array")
  ok(fails(function() sample(g, 3, xs, ys) end), "the array form needs out")
  eq(sample(array(0, "f32"), 3, 1, 1), 0, "an empty grid reads 0")
end

dset(0, n) dset(1, 1)
function _update() end function _draw() end
