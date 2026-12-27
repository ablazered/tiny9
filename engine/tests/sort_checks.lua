-- Checks a:sort, a:gather, a:scatter, a:select and cull against plain Lua. dset(0) is the check count. dset(1) is 1 when all checks pass.
local n = 0
local function ok(c, name) n += 1 if not c then error("FAIL " .. name, 2) end end
local function eq(a, b, name) ok(a == b, name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function fails(f, ...) return not pcall(f, ...) end
local function arr(list, kind) local a = array(#list, kind or "f32") for i = 1, #list do a[i - 1] = list[i] end return a end
local function lst(a, from, to) local t = {} for i = from or 0, (to or #a - 1) do t[#t + 1] = tostr(a[i]) end return table.concat(t, ",") end
local function nan() local a = array(1, "f32") a:op("div", 0) return a[0] end
local function pick(a, ...) local t = {} for _, i in ipairs{...} do t[#t + 1] = tostr(a[i]) end return table.concat(t, "|") end
local NAN = nan()
local function isnan(v) return v ~= v end

local a = arr({5, 3, 9, 1, 7}, "u8")
ok(a:sort() == a, "sort returns the array")
eq(lst(a), "1,3,5,7,9", "sort ascending")
a:sort(0, true)
eq(lst(a), "9,7,5,3,1", "sort descending")
a = arr({3, 1, 2, 9, 5, 4, 8}, "i16")
a:sort(0, false, 1, 4)
eq(lst(a), "1,2,3,9,5,4,8", "sort the first 4")
a:sort(0, false, 1, 0) a:sort(0, false, 1, -3)
eq(lst(a), "1,2,3,9,5,4,8", "sort of nothing")
a:sort(nil, nil, nil, 100)
eq(lst(a), "1,2,3,4,5,8,9", "n above the length is cut")

a = arr({10, 3, 20, 1, 30, 2, 5, 9}, "i32")
a:sort(1, false, 2)
eq(lst(a), "20,1,30,2,10,3,5,9", "sort by field 1")
a:sort(0, true, 2)
eq(lst(a), "30,2,20,1,10,3,5,9", "sort by field 0, descending")
a = arr({3, 9, 2, 1, 7, 7, 1}, "u8")
a:sort(0, false, 3)
eq(lst(a), "1,7,7,3,9,2,1", "the incomplete record at the end is not touched")
ok(fails(function() a:sort(3, false, 3) end), "key = stride is an error")
ok(fails(function() a:sort(-1, false, 3) end), "negative key is an error")
ok(fails(function() a:sort(0, false, 0) end), "stride 0 is an error")
ok(fails(function() a:sort(1) end), "key 1 of a stride of 1 is an error")

do
  srand(11)
  local r = array(3000, "i32")
  for i = 0, 999 do r[i * 3] = flr(rnd(10)) r[i * 3 + 1] = i r[i * 3 + 2] = i * 2 end
  r:sort(0, false, 3)
  local good = true
  for i = 1, 999 do
    local k0, k1 = r[(i - 1) * 3], r[i * 3]
    if k0 > k1 or (k0 == k1 and r[(i - 1) * 3 + 1] >= r[i * 3 + 1]) or r[i * 3 + 2] ~= r[i * 3 + 1] * 2 then good = false end
  end
  ok(good, "1000 records with 10 keys: sorted and stable, records whole")
  r:sort(0, true, 3)
  good = true
  for i = 1, 999 do
    local k0, k1 = r[(i - 1) * 3], r[i * 3]
    if k0 < k1 or (k0 == k1 and r[(i - 1) * 3 + 1] >= r[i * 3 + 1]) then good = false end
  end
  ok(good, "descending with ties keeps the order of equal keys")
end

do
  local f = array(8, "f32")
  local tag = array(8, "f32")
  local vals = {2, NAN, -1, 0, NAN, 7, 0, 1}
  for i = 1, 8 do f[i - 1] = vals[i] end
  f:sort()
  eq(lst(f, 0, 5), "-1,0,0,1,2,7", "NaN last ascending (numbers)")
  ok(isnan(f[6]) and isnan(f[7]), "NaN last ascending")
  for i = 1, 8 do f[i - 1] = vals[i] end
  f:sort(0, true)
  eq(lst(f, 0, 5), "7,2,1,0,0,-1", "NaN last descending (numbers)")
  ok(isnan(f[6]) and isnan(f[7]), "NaN last descending")
  local r = array(10, "f32")
  local ks = {NAN, 1, 1, NAN, 0}
  for i = 1, 5 do r[(i - 1) * 2] = ks[i] r[(i - 1) * 2 + 1] = i end
  r:sort(0, false, 2)
  eq(pick(r, 1, 3, 5, 7, 9), "5|2|3|1|4", "NaN keys keep their order")
  for i = 1, 5 do r[(i - 1) * 2] = ks[i] r[(i - 1) * 2 + 1] = i end
  r:sort(0, true, 2)
  eq(pick(r, 1, 3, 5, 7, 9), "2|3|5|1|4", "NaN keys descending: numbers then NaNs in order")
  local z = arr({0, 1, -0.0, 2, 0, 3}, "f32")
  z:sort(0, false, 2)
  eq(pick(z, 1, 3, 5), "1|2|3", "0 and -0 are equal")
end

do
  for _, kind in ipairs{"u8", "i8", "u16", "i16", "i32", "f32"} do
    local lo = (kind == "u8" or kind == "u16") and 0 or -50
    local a, ref = array(60, kind), {}
    srand(5)
    for i = 0, 59 do local v = lo + flr(rnd(100)) a[i] = v end
    for i = 0, 59 do ref[i + 1] = a[i] end
    table.sort(ref)
    a:sort()
    local t = {} for i = 0, 59 do t[i + 1] = a[i] end
    eq(table.concat(t, ","), table.concat(ref, ","), "sort " .. kind)
  end
  local a = array(4, "i32")
  a[0] = 16777217 a[1] = 16777216 a[2] = 16777218 a[3] = -16777217
  a:sort()
  eq(lst(a), "-16777217,16777216,16777217,16777218", "i32 compared as integers above 2^24")
  a:sort(0, true)
  eq(lst(a), "16777218,16777217,16777216,-16777217", "... descending")
end

do
  local src = arr({10, 11, 12, 13, 14, 15}, "i16")
  local idx = arr({5, 0, 2, 2}, "i32")
  local d = array(4, "i16")
  ok(d:gather(src, idx) == d, "gather returns the array")
  eq(lst(d), "15,10,12,12", "gather")
  d = array(6, "f32")
  d:gather(src, idx, 2)
  eq(lst(d), "0,0,10,11,14,15", "gather records of 2 (the destination holds 3, the first index is outside)")
  idx = arr({1, 9, -1, 5, 6}, "i32")
  d = arr({7, 7, 7, 7, 7}, "i16")
  d:gather(src, idx)
  eq(lst(d), "11,0,0,15,0", "gather: a position outside src gives 0")
  d = arr({7, 7, 7, 7, 7, 7}, "i16")
  d:gather(src, arr({2, 5}, "i32"), 2)
  eq(lst(d), "14,15,0,0,7,7", "gather w = 2: a record past the end of src is 0, the rest of dst stays")
  idx = arr({0x13, 0x22, 0x31}, "u8")
  d = array(3, "i16")
  d:gather(src, idx, 1, 7)
  eq(lst(d), "13,12,11", "gather with a mask")
  d = array(2, "u8")
  d:gather(arr({1.9, -1.5, 300.7}, "f32"), arr({0, 1}, "u8"))
  eq(lst(d), "1,254", "gather converts as a write: f32 floored, wrapped in u8")
  d = array(2, "f32")
  d:gather(arr({100000, 3}, "i32"), arr({0, 1}, "i16"))
  eq(lst(d), "100000,3", "gather i32 into f32")
  ok(fails(function() d:gather(src, idx, 0) end), "gather w = 0 is an error")
  ok(fails(function() d:gather(src) end), "gather without idx is an error")
  d = array(3, "i32")
  d:gather(arr({1, 2, 3}, "i32"), array(0, "i32"))
  eq(lst(d), "0,0,0", "gather with no indices writes nothing")
  local col = arr({5, 6, 7, 8}, "i32")
  local keys = arr({30, 10, 20, 40}, "i32")
  local order = array(4, "i32") for i = 0, 3 do order[i] = i end
  local pairs2 = array(8, "i32")
  for i = 0, 3 do pairs2[i * 2] = keys[i] pairs2[i * 2 + 1] = i end
  pairs2:sort(0, false, 2)
  for i = 0, 3 do order[i] = pairs2[i * 2 + 1] end
  local sorted = array(4, "i32") sorted:gather(col, order)
  eq(lst(sorted), "6,7,5,8", "gather follows an order")
end

do
  local d = array(6, "i16")
  local idx = arr({4, 0, 2}, "i32")
  local src = arr({1, 2, 3}, "i16")
  ok(d:scatter(idx, src) == d, "scatter returns the array")
  eq(lst(d), "2,0,3,0,1,0", "scatter")
  d = array(4, "i16") d:scatter(arr({1, 1, 1}, "i32"), arr({5, 6, 7}, "i16"))
  eq(lst(d), "0,7,0,0", "scatter: the last write wins")
  d = array(6, "i16") d:scatter(arr({2, 0}, "i32"), arr({1, 2, 3, 4}, "i16"), 2)
  eq(lst(d), "3,4,0,0,1,2", "scatter records of 2")
  d = array(4, "i16") d:scatter(arr({1, 9, -1, 3}, "i32"), arr({5, 6, 7, 8}, "i16"))
  eq(lst(d), "0,5,0,8", "scatter: an index outside is dropped")
  d = array(3, "i16") d:scatter(arr({1}, "i32"), arr({1, 2}, "i16"), 2)
  eq(lst(d), "0,0,1", "scatter: the part of a record outside is dropped, the part inside is written")
  d = array(4, "i16") d:scatter(arr({0x12, 0x21}, "u8"), arr({5, 6}, "i16"), 1, 3)
  eq(lst(d), "0,6,5,0", "scatter with a mask")
  d = array(3, "u8") d:scatter(arr({0, 1}, "i32"), arr({257.5, -1}, "f32"))
  eq(lst(d), "1,255,0", "scatter converts as a write")
  d = array(3, "i16") d:scatter(arr({0, 1, 2}, "i32"), arr({5, 6}, "i16"))
  eq(lst(d), "5,6,0", "scatter: as many records as src holds")
  ok(fails(function() d:scatter(arr({0}, "i32"), src, 0) end), "scatter w = 0 is an error")
  local perm = arr({3, 1, 4, 0, 2}, "i32")
  local x = arr({50, 51, 52, 53, 54}, "i16")
  local g, back = array(5, "i16"), array(5, "i16")
  g:gather(x, perm) back:scatter(perm, g)
  eq(lst(back), lst(x), "scatter inverts gather")
end

do
  local a = arr({5, 1, 8, 3, 8, 0, 4}, "u8")
  local out = array(10, "i32")
  eq(a:select(out, 3, 5), 3, "select count")
  eq(lst(out, 0, 2), "0,3,6", "select indices")
  eq(a:select(out, 8, 8), 2, "select one value")
  eq(lst(out, 0, 1), "2,4", "select one value: indices")
  eq(a:select(out, 9, 20), 0, "select nothing")
  eq(a:select(out, 0, 255), 7, "select all")
  out = array(2, "i32")
  eq(a:select(out, 0, 255), 2, "select with out smaller than the count: how many fit")
  eq(lst(out), "0,1", "... the first ones")
  out = array(10, "i32")
  eq(a:select(out, 1, 8, -1, 2), 4, "select from i")
  eq(lst(out, 0, 3), "2,3,4,6", "select from i: indices")
  eq(a:select(out, 1, 8, -1, 2, 2), 2, "select from i, n")
  eq(lst(out, 0, 1), "2,3", "select from i, n: indices")
  eq(a:select(out, 0, 255, -1, 5, 100), 2, "select n above the end is cut")
  eq(a:select(out, 0, 255, -1, 50), 0, "select from beyond the end")
  eq(a:select(out, 0, 255, -1, -1), 0, "select from a negative start")
  eq(a:select(out, 0, 255, nil, 0, -2), 0, "select a negative n")
  local m = arr({0x11, 0x21, 0x32, 0x13, 0x41}, "u8")
  eq(m:select(out, 1, 1, 15), 3, "select with a mask")
  eq(lst(out, 0, 2), "0,1,4", "select with a mask: indices")
  eq(m:select(out, 2, 2, 0xf0), 0, "select with a mask: the value 0x20 is not 2")
  eq(m:select(out, 0x20, 0x30, 0xf0), 2, "select with a mask 0xf0")
  local f = arr({0.5, 1.5, NAN, 2.25, -1, 1}, "f32")
  eq(f:select(out, 1, 2), 2, "select f32 compares the value (1.5 and 1)")
  eq(lst(out, 0, 1), "1,5", "select f32: indices")
  eq(f:select(out, 0, 1000), 4, "select: NaN never matches")
  eq(f:select(out, -2, -1), 1, "select a negative range")
  eq(f:select(out, 1, 1, 3), 2, "select f32 with a mask floors first (1.5 and 1 are 1, 2.25 is 2, -1 & 3 is 3, 0.5 is 0, a NaN never matches)")
  eq(f:select(out, 0, 0, 3), 1, "select f32 with a mask: a NaN is not 0")
  ok(fails(function() a:select(array(3, "i16"), 0, 1) end), "select needs an i32 out")
  ok(fails(function() a:select(nil, 0, 1) end), "select needs out")
  local i16 = arr({-5, 0, 5}, "i16")
  eq(i16:select(out, -5, 0), 2, "select i16")
end

do
  local pool = arr({1, 10, 0, 20, 1, 30, 0, 40, 1, 50}, "i16")
  local old = array(5, "i32")
  eq(cull(pool, 5, 2, 0, old), 3, "cull count")
  eq(lst(pool), "1,10,1,30,1,50,0,0,0,0", "cull: kept records in order, the rest zeroed")
  eq(lst(old, 0, 2), "0,2,4", "cull: old indices")
  pool = arr({0, 1, 0, 2, 0, 3}, "u8")
  eq(cull(pool, 3, 2, 0), 0, "cull of everything")
  eq(lst(pool), "0,0,0,0,0,0", "cull of everything: zeroed")
  pool = arr({3, 2, 1, 0, 9, 5}, "i32")
  eq(cull(pool, 6, 1, 0, nil, 2, 5), 3, "cull lo and hi")
  eq(lst(pool), "3,2,5,0,0,0", "cull lo and hi: result")
  pool = arr({1, 2, 3, 4, 5, 6}, "i32")
  eq(cull(pool, 6, 1, 0, nil, 3), 4, "cull with only lo (no upper limit)")
  eq(lst(pool), "3,4,5,6,0,0", "cull with only lo: result")
  pool = arr({5, 0, 6, 1, 7, 0, 8, 1, 9, 1}, "u8")
  eq(cull(pool, 4, 2, 1), 2, "cull with n smaller than the array")
  eq(lst(pool), "6,1,8,1,0,0,0,0,9,1", "cull with n: the records after n stay")
  pool = arr({0.5, 1, 0, 2.5}, "f32")
  eq(cull(pool, 4, 1, 0), 2, "cull f32: 0.5 is below 1")
  eq(lst(pool), "1,2.5,0,0", "cull f32: result")
  pool = arr({0.5, 1, 0, 2.5}, "f32")
  eq(cull(pool, 4, 1, 0, nil, 0.5, 1), 2, "cull f32 with a fractional lo")
  eq(lst(pool), "0.5,1,0,0", "cull f32 with a fractional lo: result")
  pool = arr({NAN, 1, 0}, "f32")
  eq(cull(pool, 3, 1, 0), 1, "cull: NaN is not in range")
  pool = arr({1, 1, 1, 0, 1, 1}, "u8")
  eq(cull(pool, 100, 2, 0), 3, "cull n above the array is cut")
  pool = arr({1, 1, 0, 1}, "u8")
  eq(cull(pool, 4, 1, 0, array(0, "i32")), 3, "cull with an empty old index array")
  pool = arr({1, 0, 1, 1, 0, 1}, "u8")
  old = array(2, "i32")
  eq(cull(pool, 6, 1, 0, old), 4, "cull with a short old index array")
  eq(lst(old), "0,2", "cull with a short old index array: the first ones")
  pool = arr({1, 1, 1}, "u8")
  eq(cull(pool, 3, 1, 0), 3, "cull with nothing to remove")
  eq(cull(pool, 0, 1, 0), 0, "cull of no records")
  eq(cull(pool, -4, 1, 0), 0, "cull of a negative count")
  ok(fails(cull, pool, 3, 1, 1), "cull field = stride is an error")
  ok(fails(cull, pool, 3, 0, 0), "cull stride 0 is an error")
  ok(fails(cull, pool, 3, 1, 0, array(3, "i16")), "cull needs an i32 old index array")
  ok(fails(cull, 5, 3, 1, 0), "cull needs an array")
  local life, name = arr({1, 0, 1, 0, 1}, "u8"), arr({10, 11, 12, 13, 14}, "i16")
  local oi = array(5, "i32")
  local k = cull(life, 5, 1, 0, oi)
  local moved = array(5, "i16") moved:gather(name, oi)
  eq(k, 3, "parallel compaction: count")
  eq(lst(moved, 0, 2), "10,12,14", "parallel compaction with gather")
end

dset(0, n)
dset(1, 1)
function _update() end function _draw() end
