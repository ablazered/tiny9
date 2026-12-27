-- Each section runs in its own frame because of the 2,000,000 instruction budget.
local n = 0
local sections = {}
local function section(f) sections[#sections + 1] = f end
local function ok(c, name) n += 1 if not c then error("FAIL " .. name, 2) end end
local function eq(a, b, name) ok(a == b, name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function fails(f, ...) return not pcall(f, ...) end
local function arr(list, kind) local a = array(#list, kind or "u8") for i = 1, #list do a[i - 1] = list[i] end return a end
local function lst(a, i, j) local t = {} for k = i or 0, j or #a - 1 do t[#t + 1] = a[k] end return table.concat(t, ",") end
local function same(a, b) for i = 1, #a do if a[i] != b[i] then return false end end return #a == #b end

section(function()
  local t = {1, 2, 3, 4, 5, 6, 7, 8} local r = shuffle(t)
  ok(r == t, "shuffle returns the table") table.sort(t) eq(table.concat(t, ","), "1,2,3,4,5,6,7,8", "shuffle keeps the elements")
  eq(#shuffle({}), 0, "shuffle of nothing") eq(shuffle({7})[1], 7, "shuffle of one")
  srand(5) local a = shuffle({1, 2, 3, 4, 5, 6}) srand(5) local b = shuffle({1, 2, 3, 4, 5, 6})
  ok(same(a, b), "shuffle follows srand")
  local seen, perms = {}, 0
  for i = 1, 6000 do local p = shuffle({1, 2, 3}) local k = p[1] * 100 + p[2] * 10 + p[3] seen[k] = (seen[k] or 0) + 1 end
  for k, c in pairs(seen) do perms += 1 ok(c > 800 and c < 1200, "shuffle is uniform: " .. k .. " " .. c) end
  eq(perms, 6, "all 6 orders of 3 appear")
  local function w(s, c) return table.concat(wrap(s, c), "|") end
  eq(w("hello world foo", 5), "hello|world|foo", "wrap words") eq(w("a b c", 3), "a b|c", "wrap fills a line")
  eq(w("", 10), "", "wrap of an empty string is one empty line") eq(#wrap("", 10), 1, "one line")
  eq(w("abcdefghij", 4), "abcd|efgh|ij", "wrap cuts a long word") eq(w("a bcdefgh", 4), "a|bcde|fgh", "wrap cuts a long word after a short one")
  eq(w("ab\ncd", 10), "ab|cd", "wrap keeps new lines") eq(w("ab\n\ncd", 10), "ab||cd", "wrap keeps blank lines")
  eq(w("  a   b  ", 10), "a b", "wrap collapses spaces") eq(w("привет мир", 6), "привет|мир", "wrap counts UTF-8 characters")
  eq(w("привет мир", 12), "привет мир", "two Cyrillic words fit by characters") eq(w("exactly ten", 11), "exactly ten", "the last column fits")
  eq(w("x y", 0), "x|y", "columns below 1 count as 1")
end)

section(function()
  local a = arr({1, 2, 3, 4}) eq(a:sum(), 10, "sum") eq(a:sum(1, 2), 5, "sum of a range") eq(a:sum(2), 7, "sum from") eq(a:sum(9), 0, "sum from outside") eq(a:sum(0, 0), 0, "sum of nothing")
  eq(array(0):sum(), 0, "sum of an empty array") eq(arr({-5, 3}, "i16"):sum(), -2, "negative sum") eq(arr({1.5, 2.25}, "f32"):sum(), 3.75, "f32 sum")
  eq(arr({2147483647, 2147483647}, "i32"):sum(), 2147483647, "sum is limited to int32")
  local c = arr({5, 5, 0, 5, 7}) eq(c:count(5), 3, "count") eq(c:count(0), 1, "count 0") eq(c:count(9), 0, "count none") eq(c:count(5, 2), 1, "count from") eq(c:count(5, 0, 2), 2, "count range")
  eq(c:count(261), 3, "count compares the value as it would be stored (261 is 5 in a u8 array)")
  eq(c:find(5), 0, "find") eq(c:find(5, 1), 1, "find from") eq(c:find(7), 4, "find last") eq(c:find(9), nil, "find none") eq(c:find(5, 9), nil, "find from outside")
  local f = arr({0.5, 1.5, 0.5}, "f32") eq(f:count(0.5), 2, "f32 count") eq(f:find(1.5), 1, "f32 find") eq(f:find(1), nil, "f32 keeps fractions apart")
  eq(c:equal(arr({5, 5, 0, 5, 7})), true, "equal") eq(c:equal(arr({5, 5, 0, 5, 8})), false, "not equal") eq(c:equal(arr({5, 5})), false, "different lengths")
  eq(c:equal(arr({5, 5, 0, 5, 7}, "i32")), true, "equal across kinds") eq(c:equal(arr({5, 5}), 0, 0, 2), true, "equal in a range")
  eq(c:equal(arr({0, 5, 7}), 0, 2, 3), true, "equal at offsets") eq(c:equal(arr({5, 5}), 0, 0, 3), false, "n beyond the source")
  eq(arr({1, 2}, "f32"):equal(arr({1, 2}, "u8")), true, "f32 equals u8") eq(arr({1.5}, "f32"):equal(arr({1}, "u8")), false, "f32 fraction differs")
  eq(array(0):equal(array(0)), true, "two empty arrays")
  ok(fails(c.equal, c, 5), "equal needs an array") 
  for t = 1, 120 do
    local kind = ({"u8", "i8", "u16", "i16", "i32", "f32"})[1 + t % 6] local len = flr(rnd(40)) local a = array(len, kind)
    for i = 0, len - 1 do a[i] = flr(rnd(8)) - 3 end
    local s, cnt, first, v = 0, 0, nil, flr(rnd(8))
    for i = 0, len - 1 do s += a[i] if a[i] == v then cnt += 1 first = first or i end end
    eq(a:sum(), s, "random sum " .. kind) eq(a:count(v), cnt, "random count " .. kind) eq(a:find(v), first, "random find " .. kind)
    local b = array(len, kind) b:copy(a) eq(a:equal(b), true, "copy is equal") if len > 0 then b[len - 1] = b[len - 1] + 1 eq(a:equal(b), false, "changed is not equal") end
  end
end)

section(function()
  local data = V.noise
  for _, c in ipairs(data) do
    noise_seed(c[1]) noise_detail(c[2], c[3])
    local v = c[7] == 1 and noise(c[4]) or c[7] == 2 and noise(c[4], c[5]) or noise(c[4], c[5], c[6])
    ok(v * 65536 == c[8], "noise vector " .. c[1] .. " " .. c[4] .. " " .. c[5] .. " " .. c[6] .. ": " .. tostr(v * 65536) .. " ~= " .. c[8])
  end
  noise_seed(7) noise_detail(4, 0.5)
  local lo, hi, a = 1, 0, {}
  for i = 1, 600 do local x, y = rnd(40), rnd(40) local v = noise(x, y) lo = min(lo, v) hi = max(hi, v) a[i] = v end
  ok(lo >= 0 and hi <= 0.9375, "noise stays in range (0.9375 is the top of 4 octaves of 0.5)") ok(hi - lo > 0.2, "noise varies")
  local worst = 0
  for i = 1, 400 do local x, y = rnd(30), rnd(30) worst = max(worst, abs(noise(x + 1 / 256, y) - noise(x, y)), abs(noise(x, y + 1 / 256) - noise(x, y))) end
  ok(worst < 4 / 256, "noise is continuous: " .. worst)
  eq(noise(-3.25, 4.5), noise(3.25, 4.5), "noise uses the absolute value of a negative coordinate") eq(noise(3.5), noise(3.5, 0, 0), "missing coordinates are 0")
  noise_seed(1) local p = noise(10.3, 5.7) noise_seed(2) local q = noise(10.3, 5.7) noise_seed(1) eq(noise(10.3, 5.7), p, "the same seed gives the same value") ok(p != q, "another seed gives another value")
  local diff = 0 for i = 1, 50 do noise_seed(1) local a1 = noise(i * 0.37, 1.1) noise_seed(9) if noise(i * 0.37, 1.1) != a1 then diff += 1 end end ok(diff > 40, "seeds change the field")
  noise_detail(1, 0.5) noise_seed(3) local m = 0 for i = 1, 300 do m = max(m, noise(rnd(20), rnd(20))) end ok(m <= 0.5, "one octave has the top 0.5")
  noise_detail(4, 0.5) noise_seed(3) local a4 = noise(2.3, 4.1) noise_detail(1, 0.5) noise_seed(3) ok(noise(2.3, 4.1) != a4, "octaves change the value")
  noise_detail(4, 0.5) noise_seed(3) noise_detail(0, 0) noise_seed(3) eq(noise(2.3, 4.1), a4, "noise_detail(0, 0) keeps the settings")
  noise_detail(8, 0.5) noise_seed(3) local k1 = noise(2.3, 4.1) noise_detail(8) noise_seed(3) eq(noise(2.3, 4.1), k1, "a missing falloff keeps it") noise_detail(4, 0.5)
  eq(type(noise(1, 2)), "number", "noise is a number") noise_seed(0) eq(noise(0, 0, 0) >= 0, true, "noise at the origin")
  noise_detail(4, 4) noise_seed(1) local big = 0 for i = 1, 200 do big = max(big, noise(rnd(20), rnd(20))) end ok(big <= 1, "a strong falloff is limited to 1") noise_detail(4, 0.5)
end)

local function naive(cells, w, h, rule, wrap)
  local b, s = {}, {} local bt, st = rule:upper():match("B(%d*)"), rule:upper():match("S(%d*)")
  for c in bt:gmatch("%d") do b[tonum(c)] = true end for c in st:gmatch("%d") do s[tonum(c)] = true end
  local out = {}
  for y = 0, h - 1 do for x = 0, w - 1 do
    local k = 0
    for dy = -1, 1 do for dx = -1, 1 do if dx != 0 or dy != 0 then
      local xx, yy = x + dx, y + dy
      if wrap then xx %= w yy %= h end
      if xx >= 0 and xx < w and yy >= 0 and yy < h then k += cells[yy * w + xx + 1] end
    end end end
    local alive = cells[y * w + x + 1] == 1
    out[y * w + x + 1] = ((alive and s[k]) or (not alive and b[k])) and 1 or 0
  end end
  return out
end

section(function()
  for _, c in ipairs(V.life) do
    local rule, wrap, w, h, cells, want = c[1], c[2] == 1, c[3], c[4], c[5], c[6]
    local src, dst = arr(cells), array(w * h, "u8") dst:fill(9)
    local live = life(src, dst, w, rule, wrap) local live_want = 0 for i = 1, w * h do live_want += want[i] end
    ok(lst(dst) == table.concat(want, ","), "life vector " .. rule .. " " .. w .. "x" .. h .. " wrap " .. tostr(wrap)) eq(live, live_want, "life returns the live cells")
    ok(lst(src) == table.concat(cells, ","), "life leaves src alone")
  end
  for t = 1, 60 do
    local w, h = 1 + flr(rnd(10)), 1 + flr(rnd(8)) local cells = {} for i = 1, w * h do cells[i] = rnd(1) < 0.4 and 1 or 0 end
    local rule = t % 2 == 0 and "B3/S23" or "B36/S23" local wrap = t % 3 != 0
    local dst = array(w * h, "i16") life(arr(cells, "i16"), dst, w, rule, wrap)
    ok(lst(dst) == table.concat(naive(cells, w, h, rule, wrap), ","), "life against the naive loop " .. t)
  end
  local function run(cells, w, h, gens, wrap) local a, b = arr(cells), array(w * h, "u8") for g = 1, gens do life(a, b, w, "B3/S23", wrap) a, b = b, a end return a end
  local block = {0,0,0,0, 0,1,1,0, 0,1,1,0, 0,0,0,0} eq(lst(run(block, 4, 4, 5, false)), table.concat(block, ","), "a block is still")
  local blinker = {0,0,0,0,0, 0,0,1,0,0, 0,0,1,0,0, 0,0,1,0,0, 0,0,0,0,0}
  ok(lst(run(blinker, 5, 5, 1, false)) != table.concat(blinker, ","), "a blinker flips") eq(lst(run(blinker, 5, 5, 2, false)), table.concat(blinker, ","), "a blinker has period 2")
  local glider = {} for i = 1, 64 do glider[i] = 0 end for _, p in ipairs({{1,0},{2,1},{0,2},{1,2},{2,2}}) do glider[p[2] * 8 + p[1] + 1] = 1 end
  local g4 = run(glider, 8, 8, 4, true) local want = {} for i = 1, 64 do want[i] = 0 end for _, p in ipairs({{1,0},{2,1},{0,2},{1,2},{2,2}}) do want[(p[2] + 1) * 8 + p[1] + 2] = 1 end
  eq(lst(g4), table.concat(want, ","), "a glider moves by (1, 1) in 4 generations") eq(lst(run(glider, 8, 8, 32, true)), table.concat(glider, ","), "a glider returns after 32 generations on an 8x8 torus")
  local seeds = {0,0,0,0,0, 0,0,1,0,0, 0,0,1,0,0, 0,0,0,0,0, 0,0,0,0,0} local sa, sb = arr(seeds), array(25, "u8") life(sa, sb, 5, "B2/S") ok(sb:sum() > 0, "the rule B2/S (Seeds) works")
  eq(life(arr({1, 1, 1}), array(3, "u8"), 3), 1, "life returns the count") eq(life(array(4, "u8"), array(4, "u8"), 2, "B3/S23", true), 0, "an empty field stays empty")
  local f = arr({1, 1, 1, 1}, "f32") local g = array(4, "f32") life(f, g, 2, "B3/S23", true) eq(g:sum(), 0, "f32 fields work (a full 2x2 torus counts 8 neighbors)")
  ok(fails(life, array(4, "u8"), array(4, "u8")), "life needs the width") ok(fails(life, array(4, "u8"), array(4, "u8"), "B3/S23"), "a rule where the width belongs is an error")
  local a = array(4, "u8") ok(fails(life, a, a, 2), "src and dst must differ") ok(fails(life, array(4, "u8"), array(3, "u8"), 2), "dst too small")
  ok(fails(life, array(4, "u8"), array(4, "u8"), 2, "X9"), "a bad rule") ok(fails(life, array(4, "u8"), array(4, "u8"), 0), "width 0") ok(fails(life, array(4, "u8"), array(4, "u8"), 5), "width over the length")
  ok(fails(life, array(4, "u8"), array(4, "u8"), 2, "B3/S23/B3"), "a rule with B twice")
  sheet(2, 16, 16) sheet(3, 16, 16)
  local cells = {} for i = 1, 256 do cells[i] = rnd(1) < 0.4 and 1 or 0 end sheet(2) for y = 0, 15 do for x = 0, 15 do sset(x, y, cells[y * 16 + x + 1] == 1 and 7 or 0) end end
  local live = life(2, 3, "B3/S23", true) local want = naive(cells, 16, 16, "B3/S23", true) sheet(3) local w2 = 0
  for y = 0, 15 do for x = 0, 15 do ok((sget(x, y) == 7) == (want[y * 16 + x + 1] == 1), "sheet life cell") w2 += want[y * 16 + x + 1] end end eq(live, w2, "sheet life returns the live cells")
  ok(fails(life, 2, 2), "the same sheet twice") ok(fails(life, 2, 0), "different sizes") sheet(0)
end)
