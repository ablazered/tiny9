-- test_rnd.c reads two saved values: slot 0 of dset is the check count, and slot 1 is 1 when all checks pass.
local n = 0
local function ok(c, name) n += 1 if not c then error("FAIL " .. name, 2) end end
local function eq(a, b, name) ok(a == b, name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function fails(f, ...) return not pcall(f, ...) end

local t = {"a", "b", "c"}
srand(7)
local cnt = {a = 0, b = 0, c = 0}
local N = 30000
for i = 1, N do local v = rnd(t, {1, 2, 7}) cnt[v] += 1 end
ok(abs(cnt.a / N - 0.1) < 0.01 and abs(cnt.b / N - 0.2) < 0.01 and abs(cnt.c / N - 0.7) < 0.01, "distribution " .. cnt.a .. " " .. cnt.b .. " " .. cnt.c)
local w = array(3, "f32") w[0] = 1 w[1] = 2 w[2] = 7
srand(7) local s1 = {} for i = 1, 50 do s1[i] = rnd(t, w) end
srand(7) local s2 = {} for i = 1, 50 do s2[i] = rnd(t, {1, 2, 7}) end
eq(table.concat(s1), table.concat(s2), "an array of weights gives the table's picks")
srand(9) local a1 = {} for i = 1, 20 do a1[i] = rnd(t, {3, 0, 1}) end
srand(9) local a2 = {} for i = 1, 20 do a2[i] = rnd(t, {3, 0, 1}) end
eq(table.concat(a1), table.concat(a2), "the same seed gives the same picks")
for i = 1, 20 do ok(a1[i] ~= "b", "a weight of 0 is never picked") end
eq(rnd({"x"}, {0.5}), "x", "one element")
eq(rnd({"x", "y"}, {0, 4}), "y", "the only positive weight")
eq(rnd({"x", "y"}, {4, 0}), "x", "the only positive weight, first")
srand(5) eq(rnd(t, {0, 0, 0}), nil, "all weights 0 gives nil") local after0 = rnd()
srand(5) eq(after0, rnd(), "all weights 0 draws nothing")
srand(5) rnd(t, {1, 1, 1}) local after1 = rnd()
srand(5) rnd() eq(after1, rnd(), "a pick draws once")
eq(rnd({}, {}), nil, "empty lists give nil")
ok(fails(rnd, t, {1, -1, 1}), "a negative weight is an error")
ok(fails(rnd, t, {1, 1}), "lengths must match")
ok(fails(rnd, t, {1, "x", 1}), "a weight must be a number")
ok(fails(rnd, t, 5), "weights must be a table or an array")
eq(type(rnd(t)), "string", "rnd(t) is unchanged")

srand(3)
local sum, sq = 0, 0
for i = 1, N do local v = rnd_normal() sum += v sq += v * v end
local mean = sum / N
local sd = sqrt(sq / N - mean * mean)
ok(abs(mean) < 0.02 and abs(sd - 1) < 0.02, "standard normal " .. mean .. " " .. sd)
srand(3)
sum, sq = 0, 0
for i = 1, N do local v = rnd_normal(100, 10) sum += v sq += v * v end
mean = sum / N sd = sqrt(sq / N - mean * mean)
ok(abs(mean - 100) < 0.2 and abs(sd - 10) < 0.2, "mean 100, sd 10: " .. mean .. " " .. sd)
srand(5) local x1 = rnd_normal() local y1 = rnd()
srand(5) rnd() rnd() eq(y1, rnd(), "rnd_normal draws twice")
srand(5) local p = rnd_normal(3, 2) srand(5) eq(rnd_normal() * 2 + 3, p, "rnd_normal(mean, sd) scales the standard value")

-- Compare interior cells only: the first and last column of a row read the neighboring row.
local W, H = 60, 50
local src, loop = array(W * H, "i16"), {}
srand(11)
for i = 0, W * H - 1 do src[i] = rnd(100) \ 1 end
local tmp = array(W * H, "i16")
local first, count = W + 1, (H - 2) * W - 2
for _, d in ipairs({-1, 1, -W, W}) do tmp:add(src, 1, first, count, 1, first + d) end
tmp:mul(0.25) tmp:clamp(0, 60)
local bad = 0
for y = 1, H - 2 do for x = 1, W - 2 do
  local i = y * W + x
  local want = (src[i - 1] + src[i + 1] + src[i - W] + src[i + W]) * 0.25 \ 1
  want = min(max(want, 0), 60)
  if tmp[i] ~= want then bad += 1 end
end end
eq(bad, 0, "the smoothing recipe equals the loop")

local mask = array(8 * 5, "u8")
local rows = {"11..1...", "11..1.11", "....1.11", ".1....1.", ".1.....1"}
for y = 1, 5 do for x = 1, 8 do mask[(y - 1) * 8 + x - 1] = rows[y]:sub(x, x) == "1" and 1 or 0 end end
local lab = array(8 * 5, "i16") lab:copy(mask)
local comps = 0
while true do
  local i = lab:find(1)
  if not i then break end
  comps += 1
  lab:flood(8, i % 8, i \ 8, comps + 1)
end
eq(comps, 5, "components, four-way")
eq(lab[0], 2, "the first component is labeled 2") eq(lab[4], 3, "the second") eq(lab[14], 4, "the third") eq(lab[25], 5, "the fourth") eq(lab[39], 6, "a cell touching another only at a corner is its own component") eq(lab[1], 2, "a cell of the first") eq(lab[2], 0, "an empty cell stays 0")
local lab8 = array(8 * 5, "i16") lab8:copy(mask)
local c8 = 0
while true do
  local i = lab8:find(1)
  if not i then break end
  c8 += 1
  lab8:flood(8, i % 8, i \ 8, c8 + 1, true)
end
eq(c8, 4, "components, eight-way")

local function first(seed) srand(seed) return tostr(rnd()) .. "," .. tostr(rnd()) end
local seen, twins = {}, 0
for _, s in ipairs({1, 1048577, 2097153, 16777216, 16777217, 2147483647, -2147483647, -1, 0, 0.5, 0.25, 0.0001, 0.0002, 1e10, 1e11, -1e10}) do
  local f = first(s) if seen[f] then twins += 1 end seen[f] = true
end
eq(twins, 0, "different seeds give different sequences")
eq(first(7), first(7.0), "a whole number is the same seed as an integer and as a float")
eq(first(12), (function() math.randomseed(12) return tostr(rnd()) .. "," .. tostr(rnd()) end)(), "math.randomseed is srand")
local used = {} local n2 = 0
srand(1) local vals = {} for i = 1, 3000 do vals[i] = rnd() end
for i = 1, 3000 do local f = first(vals[i]) if not used[f] then used[f] = true n2 += 1 end end
ok(n2 > 2990, "srand(rnd()) has more than 4096 outcomes: " .. n2 .. " of 3000")

do
  local seen, lo, hi = {}, 99, -99
  for i = 1, 600 do local v = rndi(-2, 3) seen[v] = true lo = min(lo, v) hi = max(hi, v) end
  eq(lo, -2, "rndi(-2, 3) lowest") eq(hi, 3, "rndi(-2, 3) highest") for v = -2, 3 do ok(seen[v], "rndi(-2, 3) gives " .. v) end
  eq(rndi(5, 5), 5, "rndi(5, 5)") srand(4) local one = rndi(6) srand(4) eq(rndi(6, nil), one, "rndi(n, nil) is rndi(n)") srand(4) eq(rndi(1, 6), one + 1, "rndi(1, 6) draws as rndi(6)")
  local good, why = pcall(rndi, 3, 2) ok(not good and tostr(why):find("below"), "rndi(3, 2) is an error")
end

dset(0, n) dset(1, 1)
function _update() end function _draw() end
