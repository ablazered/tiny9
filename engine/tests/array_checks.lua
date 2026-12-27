-- tests/test_array.c runs these checks at load. Save slot 0 gets the number of passed checks.
local n = 0
local function ok(c, name) n += 1 if not c then error("FAIL " .. name, 2) end end
local function eq(a, b, name) ok(a == b, name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function fails(f, ...) return not pcall(f, ...) end
local function list(a, i, j) local t = {} for k = i or 0, j or #a - 1 do t[#t + 1] = a[k] end return table.concat(t, ",") end

local a = array(4)
eq(#a, 4, "default length") eq(a[0], 0, "zero filled") eq(tostring(a), 'array(4, "i32")', "tostring")
a[0] = 2147483647 a[1] = -2147483648 a[2] = 2^31 a[3] = -2^31 - 100
eq(a[0], 2147483647, "i32 max") eq(a[1], -2147483648, "i32 min") eq(a[2], 2147483647, "i32 saturates a float above") eq(a[3], -2147483648, "i32 saturates a float below")
a[0] = 3.9 a[1] = -0.5 eq(a[0], 3, "i32 floors") eq(a[1], -1, "i32 floors a negative")
a[0] = nil a[1] = true a[2] = "7" a[3] = false eq(list(a), "0,1,7,0", "nil is 0, true 1, a numeric string its number")

local u8 = array(5, "u8")
u8[0] = 256 u8[1] = 257 u8[2] = -1 u8[3] = 3.7 u8[4] = -0.5
eq(list(u8), "0,1,255,3,255", "u8 wraps and floors")
local i8 = array(4, "i8")
i8[0] = 127 i8[1] = 128 i8[2] = 255 i8[3] = -129
eq(list(i8), "127,-128,-1,127", "i8 wraps")
local u16 = array(4, "u16")
u16[0] = 65535 u16[1] = 65536 u16[2] = -1 u16[3] = 70000
eq(list(u16), "65535,0,65535,4464", "u16 wraps")
local i16 = array(4, "i16")
i16[0] = 32767 i16[1] = 32768 i16[2] = 65535 i16[3] = -32769
eq(list(i16), "32767,-32768,-1,32767", "i16 wraps")
local f = array(3, "f32")
f[0] = 1.5 f[1] = 3 f[2] = 0.1
eq(f[0], 1.5, "f32 keeps a fraction") eq(f[1], 3, "f32 whole") ok(abs(f[2] - 0.1) < 1e-6, "f32 keeps 0.1")
f[0] = nil eq(f[0], 0, "f32 nil is 0")
eq(array(0, "u8")[0], 0, "empty array reads 0") eq(#array(0), 0, "empty length")
eq(a[1.9], a[1], "a float index is floored") u8[1.5] = 9 eq(u8[1], 9, "a float index is floored on a write")

local b = array(3, "u8")
b[0] = 1 b[1] = 2 b[2] = 3
eq(b[-1], 0, "read below") eq(b[3], 0, "read past the end") eq(b[1000000], 0, "read far past")
b[3] = 9 b[-1] = 9 b[1e9] = 9
eq(list(b), "1,2,3", "writes out of range change nothing")
eq(b.nope, nil, "an unknown field is nil") b.nope = 1 eq(b.nope, nil, "an unknown field cannot be set")
eq(type(b.fill), "function", "methods") eq(type(array), "function", "global")

ok(fails(array, -1), "negative size") ok(fails(array, 4, "u32"), "unknown kind") ok(fails(array, 2, "u8", 5), "bytes must be a string or a blob")
ok(fails(getmetatable(b).__index, {}, 1), "the index function refuses a table") ok(fails(getmetatable(b).__newindex, "x", 1, 1), "the newindex function refuses a string")
ok(fails(array, 1e9, "u8"), "size over the limit") ok(fails(b.copy, b, {}), "copy from a table") ok(fails(b.fill), "fill without self")

local c = array(8, "u8")
c:fill(7) eq(list(c), "7,7,7,7,7,7,7,7", "fill all")
c:fill(0, 2, 3) eq(list(c), "7,7,0,0,0,7,7,7", "fill a range")
c:fill(9, 6) eq(list(c), "7,7,0,0,0,7,9,9", "fill to the end")
c:fill(1, 5, 100) eq(list(c), "7,7,0,0,0,1,1,1", "fill clips the count")
c:fill(2, 8) c:fill(2, -1) c:fill(2, 0, -3) eq(list(c), "7,7,0,0,0,1,1,1", "fill with a bad start or a negative count changes nothing")
c:fill(300) eq(c[0], 44, "fill wraps like a write")
local w = array(4, "i16") w:fill(-2) eq(list(w), "-2,-2,-2,-2", "fill i16")
local w4 = array(3, "i32") w4:fill(100000, 1, 1) eq(list(w4), "0,100000,0", "fill i32")
local w5 = array(3, "f32") w5:fill(0.5) eq(list(w5), "0.5,0.5,0.5", "fill f32")

local s = array(6, "u8")
for i = 0, 5 do s[i] = i + 1 end
local d = array(6, "u8")
d:copy(s) eq(list(d), "1,2,3,4,5,6", "copy all")
d:fill(0) d:copy(s, 2) eq(list(d), "3,4,5,6,0,0", "copy from si")
d:fill(0) d:copy(s, 1, 3) eq(list(d), "0,0,0,2,3,4", "copy to di, clipped by the room")
d:fill(0) d:copy(s, 0, 1, 2) eq(list(d), "0,1,2,0,0,0", "copy n")
d:fill(0) d:copy(s, 0, 0, 100) eq(list(d), "1,2,3,4,5,6", "copy clips an n that is too large")
d:fill(0) d:copy(s, 9) d:copy(s, 0, 9) d:copy(s, -1) eq(list(d), "0,0,0,0,0,0", "copy with a start outside changes nothing")
d:copy(s) d:copy(d, 0, 2, 4) eq(list(d), "1,2,1,2,3,4", "copy inside one array, overlapping to the right")
d:copy(s) d:copy(d, 2, 0, 4) eq(list(d), "3,4,5,6,5,6", "copy inside one array, overlapping to the left")
local wide = array(6, "i32") wide:copy(s) eq(list(wide), "1,2,3,4,5,6", "u8 into i32")
wide[0] = -1 wide[1] = 300 wide[2] = 2.5
local nar = array(6, "u8") nar:copy(wide) eq(list(nar, 0, 2), "255,44,2", "i32 into u8 wraps")
local fl = array(3, "f32") fl[0] = 2.75 fl[1] = -2.25 fl[2] = 70000.5
local sh = array(3, "i16") sh:copy(fl) eq(list(sh), "2,-3,4464", "f32 into i16 floors and wraps")
local back = array(3, "f32") back:copy(sh) eq(list(back), "2,-3,4464", "i16 into f32")

local p = array(3, "u16") p[0] = 0x1234 p[1] = 1 p[2] = 65535
eq(p:pack(), "\x34\x12\x01\x00\xff\xff", "u16 is little-endian")
local q = array(2, "i32") q[0] = -2 q[1] = 0x01020304
eq(q:pack(), "\xfe\xff\xff\xff\x04\x03\x02\x01", "i32 is little-endian")
local g = array(2, "f32") g[0] = 1 g[1] = -2
eq(g:pack(), "\x00\x00\x80\x3f\x00\x00\x00\xc0", "f32 is IEEE single")
for _, kind in ipairs({"u8", "i8", "u16", "i16", "i32", "f32"}) do
  local r = array(5, kind)
  for i = 0, 4 do r[i] = (i - 2) * 37 + 0.5 end
  local r2 = array(#r, kind, r:pack())
  eq(list(r2), list(r), "pack round trip " .. kind)
  eq(#r:pack(), 5 * ({u8 = 1, i8 = 1, u16 = 2, i16 = 2, i32 = 4, f32 = 4})[kind], "pack size " .. kind)
end
eq(list(array(4, "u8", "ab")), "97,98,0,0", "a short string leaves zeros")
eq(list(array(2, "u8", "abcdef")), "97,98", "a long string is cut")
eq(list(array(1, "u16", "\x01\x02")), "513", "bytes are little-endian")
eq(list(array(3, "i8", "\xff\x80\x7f")), "-1,-128,127", "bytes as i8")

local m8, one, big = -8, 1, 31
eq(-8 >> 1, -4, ">> on a negative constant") eq(m8 >> 1, -4, ">> by a constant") eq(m8 >> one, -4, ">> by a variable") eq(shr(-8, 1), -4, "shr")
eq(8 >> 1, 4, ">> positive") eq(-1 >> 31, -1, ">> keeps the sign") eq(-1 >> 40, -1, ">> by more than 31 of a negative") eq(5 >> 40, 0, ">> by more than 31")
eq(-5 >> 0, -5, ">> by 0") eq(8 >> -1, 16, ">> by a negative count shifts left") eq(-8 >> -1, -16, ">> by a negative count on a negative")
eq(m8 >>> 1, 2147483644, ">>> on a negative") eq(-8 >>> 1, 2147483644, ">>> on a negative constant") eq(m8 >>> one, 2147483644, ">>> by a variable") eq(lshr(-8, 1), 2147483644, "lshr")
eq(-1 >>> big, 1, ">>> 31") eq(-1 >>> 32, 0, ">>> 32") eq(-1 >>> 0, -1, ">>> 0") eq(8 >>> 1, 4, ">>> positive")
eq(16 >>> 1 + 1, 4, ">>> binds like >>") eq(1 << 4, 16, "<<") eq(1 << 31, -2147483648, "<< into the sign bit") eq(m8 << -1, 2147483644, "<< by a negative variable count is the logical shift")
eq(-8 << -1, 2147483644, "<< by a negative constant count is the logical shift") eq(shl(1, 4), 16, "shl")
eq(5 >> 1 >> 1, 1, ">> chains")

eq(muldiv(1000000, 1000000, 1000), 1000000000, "muldiv with a product over 32 bits")
eq(muldiv(2147483647, 2147483647, 2147483647), 2147483647, "muldiv largest")
eq(muldiv(-2147483647, 2147483647, 2147483647), -2147483647, "muldiv largest negative")
eq(muldiv(-7, 3, 2), -10, "muldiv truncates toward zero") eq(muldiv(7, -3, 2), -10, "muldiv sign 2") eq(muldiv(-7, -3, 2), 10, "muldiv sign 3") eq(muldiv(7, 3, -2), -10, "muldiv sign 4")
eq(muldiv(2147483647, 4, 2), 2147483647, "muldiv result above int32 saturates") eq(muldiv(-2147483647, 4, 2), -2147483648, "muldiv result below int32 saturates")
eq(muldiv(5, 5, 0), 0, "muldiv by zero") eq(muldiv(0, 5, 3), 0, "muldiv of zero") eq(muldiv(2.9, 3, 1), 6, "muldiv floors its arguments") eq(muldiv(-0.5, 3, 1), -3, "muldiv floors a negative fraction")
eq(muldiv(65536, 3, 4), 49152, "muldiv 16.16 style")
eq(idiv(7, 2), 3, "idiv") eq(idiv(-7, 2), -3, "idiv negative") eq(idiv(7, -2), -3, "idiv negative divisor") eq(idiv(-7, -2), 3, "idiv both negative") eq(-7 // 2, -4, "// still floors")
eq(idiv(0, 5), 0, "idiv zero") eq(idiv(5, 0), 0, "idiv by zero") eq(idiv(-2147483648, -1), 2147483647, "idiv overflow saturates") eq(idiv(7.9, 2.9), 3, "idiv floors its arguments")

srand(7)
local st = rnd_state()
eq(type(st), "string", "rnd_state is a value") eq(#st, 16, "rnd_state size")
local r1, r2, r3 = rnd(), rnd(100), rnd({10, 20, 30})
rnd_restore(st)
eq(rnd(), r1, "restore: rnd") eq(rnd(100), r2, "restore: rnd(n)") eq(rnd({10, 20, 30}), r3, "restore: rnd(table)")
local st2 = rnd_state() local x1 = rnd() srand(99) rnd() rnd_restore(st2) eq(rnd(), x1, "restore after srand and more draws")
local st4 = rnd_state() rnd_restore("short") rnd_restore(nil) rnd_restore(5) eq(rnd_state(), st4, "a bad argument is ignored")
srand(7) eq(rnd_state(), st, "the state after srand is the same every time")

collectgarbage() collectgarbage() collectgarbage("stop")
local base = collectgarbage("count")
local big = array(65536, "u8")
local grew = collectgarbage("count") - base
local base2 = collectgarbage("count")
local big32 = array(65536)
local grew32 = collectgarbage("count") - base2
eq(stat(0), flr(collectgarbage("count")), "stat(0) is the same count")
collectgarbage("restart")
ok(grew > 63.5 and grew < 66, "array(65536, u8) takes about 64 KB: " .. tostr(grew))
ok(grew32 > 255.5 and grew32 < 258, "array(65536) takes about 256 KB: " .. tostr(grew32))
big, big32 = nil, nil collectgarbage() collectgarbage()
ok(collectgarbage("count") < base + 8, "the memory comes back")

eq(type(collectgarbage("count")), "number", "count") eq(collectgarbage("collect"), 0, "collect")
eq(collectgarbage("incremental", 150, 200), "incremental", "incremental returns the previous mode") eq(collectgarbage("incremental"), "incremental", "incremental again")
eq(collectgarbage("generational"), "incremental", "generational returns the previous mode") eq(collectgarbage("incremental", 200, 100), "generational", "incremental after generational")
eq(collectgarbage("stop"), 0, "stop") eq(collectgarbage("isrunning"), false, "stopped") collectgarbage("restart") eq(collectgarbage("isrunning"), true, "restarted")

dset(0, n)
function _draw() end
