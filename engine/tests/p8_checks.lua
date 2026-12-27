-- Checks of PICO-8 semantics, run by tests/test_p8.c. Save slot 0 receives the number of passed checks.
local n = 0
local function ok(c, name) n += 1 if not c then error("FAIL " .. name, 2) end end
local function eq(a, b, name) ok(a == b, name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function near(a, b, name) ok(abs(a - b) < 0.0001, name .. ": " .. tostr(a) .. " ~= " .. tostr(b)) end
local function ink(x0, y0, x1, y1)
  local c = 0
  for y = y0, y1 do for x = x0, x1 do if pget(x, y) == 7 then c += 1 end end end
  return c
end

local mine = function() return "mine" end
gameover, extcmd, mapdraw = mine, mine, mine
cancel(0) menuitem(1) local _ = unpack
ok(gameover == mine and extcmd == mine and mapdraw == mine, "the program's own gameover, extcmd and mapdraw survive the fx, system and compat parts")
ok(type(tween) == "function" and type(after) == "function" and type(rotr) == "function", "the parts' other functions are there")
eq(lerp(0, 10, 0.5), 5, "lerp") eq(clamp(5, 0, 3), 3, "clamp") eq(clamp(-1, 0, 3), 0, "clamp low")

eq(flr(-0.5), -1, "flr negative") eq(flr(3.7), 3, "flr") eq(flr(), 0, "flr nil") eq(flr("2.5"), 2, "flr string")
eq(ceil(3.2), 4, "ceil") eq(ceil(-3.2), -3, "ceil negative") eq(abs(-4), 4, "abs")
eq(min(3, 1), 1, "min") eq(max(3, 1), 3, "max") eq(max(-5), 0, "max with one argument") eq(min(2, 9, 0), 0, "min of three") eq(max(2, 9, 4, 11, 3), 11, "max of five") eq(max(-3, -1, -2), -1, "max of three negative numbers")
eq(min(5), 0, "min with one argument") eq(min(5, nil, 7), 0, "nil in the middle of min is 0") eq(max(-5, -7, nil), 0, "nil at the end of max is 0") eq(min(4.5, "2.5", 3), 2.5, "strings and fractions in min")
do local many = {} for i = 1, 200 do many[i] = (i * 37) % 201 end eq(max(unpack(many)), 200, "max of a list") eq(min(unpack(many)), 1, "min of a list") end
eq(mid(1, 5, 3), 3, "mid") eq(mid(7, 2, 4), 4, "mid 2") eq(mid(0, 10, 5), 5, "mid 3") eq(mid(5, 0, 10), 5, "mid 4") eq(mid(10, 0, 5), 5, "mid 5")
eq(sgn(-3), -1, "sgn negative") eq(sgn(0), 1, "sgn 0 is 1") eq(sgn(2), 1, "sgn")
eq(sqrt(16), 4, "sqrt") eq(sqrt(-1), 0, "sqrt negative") near(sqrt(2), 1.41421356, "sqrt 2")
eq(sin(0.25), -1, "sin(0.25) is -1") eq(sin(0), 0, "sin 0") eq(sin(0.75), 1, "sin(0.75)") eq(sin(0.5), 0, "sin(0.5)") eq(cos(0), 1, "cos 0")
eq(cos(0.5), -1, "cos(0.5)") eq(cos(0.25), 0, "cos(0.25)") near(sin(0.125), -0.70710678, "sin(0.125)")
eq(atan2(1, 0), 0, "atan2 right") eq(atan2(0, -1), 0.25, "atan2 up") eq(atan2(-1, 0), 0.5, "atan2 left") eq(atan2(0, 1), 0.75, "atan2 down")
srand(5) local r1 = rnd() srand(5) eq(rnd(), r1, "srand repeats")
local lo, hi = 1, 0
for i = 1, 500 do local v = rnd(10) lo = min(lo, v) hi = max(hi, v) end
ok(lo >= 0 and hi < 10 and hi > 8, "rnd(10) in [0,10) and not an integer generator") ok(rnd(10) != flr(rnd(10)) or rnd(10) != flr(rnd(10)), "rnd gives fractions")
local picks = {} for i = 1, 60 do picks[rnd({"a", "b", "c"})] = true end
ok(picks.a and picks.b and picks.c, "rnd(table) picks elements") eq(rnd({}), nil, "rnd of an empty table")
eq(rnd(0), 0, "rnd(0)") ok(rnd(-1) <= 0, "rnd negative")
srand(3) local m1 = math.random(1, 6) srand(3) eq(math.random(1, 6), m1, "math.random follows srand") ok(math.random() < 1, "math.random()")
ok(math.random(3, 3) == 3 and math.random(5) <= 5, "math.random range") math.randomseed(9) local m2 = math.random(100) math.randomseed(9) eq(math.random(100), m2, "math.randomseed")

eq(u8(257), 1, "u8 wraps") eq(u8(-1), 255, "u8 of -1") eq(u8(3.9), 3, "u8 floors") eq(i8(200), -56, "i8 wraps") eq(i8(127), 127, "i8 keeps 127") eq(i8(-129), 127, "i8 below -128")
eq(u16(65537), 1, "u16 wraps") eq(u16(-1), 65535, "u16 of -1") eq(i16(40000), -25536, "i16 wraps") eq(i16(32767), 32767, "i16 keeps 32767")

eq(tostr(3), "3", "tostr int") eq(tostr(1.5), "1.5", "tostr float") eq(tostr(6 / 2), "3", "whole float prints without .0") eq(tostr(nil), "[nil]", "tostr nil")
eq(tostr(true), "true", "tostr bool") eq(tostr({}), "[table]", "tostr table") eq(tostr("x"), "x", "tostr string") eq(tostr(), "", "tostr()")
eq(6 / 2 .. "", "3", "concat of a whole float") eq(7 / 2 .. "", "3.5", "concat of a fraction") eq(tostring(2 ^ 2), "4", "tostring of a power")
eq(tostr(1, true), "0x0001.0000", "tostr hex") eq(tonum("12"), 12, "tonum") eq(tonum("x"), nil, "tonum bad") eq(tonum(5), 5, "tonum number") eq(tonum(true), 1, "tonum true")
eq(sub("hello", 2, 3), "el", "sub") eq(sub("hello", 3), "llo", "sub open end") eq(sub("hello", -2), "lo", "sub negative") eq(chr(65), "A", "chr") eq(ord("A"), 65, "ord") eq(chr(72, 105), "Hi", "chr many")
eq(string.format("%d", 3.7), "3", "format %d floors") eq(string.format("%s %d", "a", 4), "a 4", "format") eq(string.format("%5.1f", 2.25), "  2.2", "format %f")

local s = split("1,2,3") eq(#s, 3, "split count") eq(s[2], 2, "split converts numbers") eq(split("a,b")[2], "b", "split strings")
eq(split("a|b|c", "|")[3], "c", "split sep") eq(#split("abc", ""), 3, "split chars") eq(split("1,2", ",", false)[1], "1", "split no convert")
eq(#split("abcdef", 2), 3, "split chunks") eq(split("abcdef", 2)[3], "ef", "split chunk text") eq(#split("1,,2"), 3, "split empty field") eq(split("1,,2")[2], "", "split empty field is a string")
eq(#split(""), 0, "split empty") eq(split("0x10")[1], 16, "split hex")
eq(#("ab"):split(""), 2, "string:split is split") eq(string.split("1-2", "-")[2], 2, "string.split with a separator")

local t = {}
eq(add(t, "a"), "a", "add returns the value") add(t, "b") add(t, "c") add(t, "z", 1)
eq(t[1], "z", "add at index") eq(#t, 4, "add count") eq(del(t, "b"), "b", "del returns") eq(#t, 3, "del count") eq(del(t, "nope"), nil, "del missing")
eq(deli(t, 1), "z", "deli") eq(t[1], "a", "deli shifts") eq(deli(t), "c", "deli last") eq(#t, 1, "deli count") eq(deli({}), nil, "deli empty") eq(count(t), 1, "count")
eq(count({1, 2, 1, 1}, 1), 3, "count value") local sum = 0 foreach({1, 2, 3}, function(v) sum += v end) eq(sum, 6, "foreach")
local list = {1, 2, 3, 4, 5} local seen = {}
for v in all(list) do add(seen, v) if v % 2 == 0 then del(list, v) end end
eq(#seen, 5, "all visits every item although the current one is deleted") eq(#list, 3, "all with del") add(nil, 1) eq(count(nil), 0, "nil tables are tolerated") foreach(nil, print)
for v in all(nil) do ok(false, "all(nil)") end
local pairs_v, pairs_i, plain = 0, 0, 0
for i, v in all({4, 8}) do pairs_v += v pairs_i += i end eq(pairs_v, 12, "for i, v in all: v is the element") eq(pairs_i, 12, "for i, v in all: i is the element too")
for v in all({4, 8}) do plain += v end eq(plain, 12, "for v in all is unchanged")

local a = 1
a += 2 eq(a, 3, "+=") a -= 1 eq(a, 2, "-=") a *= 5 eq(a, 10, "*=") a /= 4 eq(a, 2.5, "/=") a %= 2 eq(a, 0.5, "%=") a ^= 2 eq(a, 0.25, "^=")
local str = "x" str ..= "y" eq(str, "xy", "..=") local b = 7 b \= 2 eq(b, 3, "\\=") eq(7 \ 2, 3, "\\") eq(-7 \ 2, -4, "\\ floors")
local o = {n = 1, list = {5}} o.n += 1 eq(o.n, 2, "field +=") o["n"] *= 3 eq(o.n, 6, "index *=") o.list[1] += 1 eq(o.list[1], 6, "nested +=")
local calls = 0 local function k() calls += 1 return 1 end local t2 = {0} t2[k()] += 5 eq(calls, 1, "the index is evaluated once") eq(t2[1], 5, "indexed +=")
g_total = 1 g_total += 1 eq(g_total, 2, "global +=") local up = 0 local function bump() up += 1 end bump() bump() eq(up, 2, "upvalue +=")
ok(1 != 2, "!=") ok(not (1 != 1), "!= equal") ok("a" != "b", "!= strings") eq(1 ~= 2, true, "~= works") eq(0b101, 5, "binary literal") eq(0b1111111111111111, 65535, "16 bit binary literal")
eq(#"a != b += c \\ ?", 15, "the PICO-8 tokens inside strings are untouched") eq(7 // 2, 3, "// works")
local x = 0
if (false) x = 1
x += 5
eq(x, 5, "one-line if (false) skips its statement, the next line runs")
if (true) x = 9 x += 1
eq(x, 10, "one-line if runs the statements of its line")
if (x == 10) then x = 11 end eq(x, 11, "if (c) then is the normal if") if x == 11 then x = 12 elseif x == 12 then x = 13 else x = 14 end eq(x, 12, "if elseif else")
if (x == 12) x = 20 else_marker = 1
eq(x, 20, "one-line if with trailing statement")
local function early(v)
  if (v) return 1
  return 2
end
eq(early(true), 1, "if (v) return") eq(early(false), 2, "if (false) return skipped")
for i = 1, 3 do
  if (i == 2) goto continue
  x += i
  ::continue::
end
eq(x, 24, "if (c) goto")

cls(0) rect(2, 3, 5, 6, 7)
eq(pget(2, 3), 7, "rect corner") eq(pget(5, 6), 7, "rect far corner") eq(pget(5, 3), 7, "rect top right") eq(pget(3, 4), 0, "rect is hollow") eq(pget(6, 3), 0, "rect ends at x1") eq(ink(0, 0, 20, 20), 12, "rect outline pixels")
cls(0) rectfill(10, 10, 12, 11, 7) eq(ink(0, 0, 30, 30), 6, "rectfill 3x2") rectfill(20, 20, 18, 19, 7) eq(ink(18, 19, 20, 20), 6, "rectfill corners in any order")
cls(0) pset(1, 1, 7) eq(pget(1, 1), 7, "pset") pset(1, 1, 0) eq(pget(1, 1), 0, "pset 0 is paper") pset(-0.5, 0, 7) eq(pget(0, 0), 0, "fractions floor: -0.5 is -1") pset(2.9, 0, 7) eq(pget(2, 0), 7, "2.9 is 2") eq(pget(3, 0), 0, "not 3")
pset() pset(nil, nil, nil) rectfill() circfill(5) print() line() flr() cls()
cls(0) line(0, 0, 3, 0, 7) eq(ink(0, 0, 10, 0), 4, "line includes both ends") line(5, 5, 8, 8, 7) eq(pget(8, 8), 7, "diagonal end") line(10, 10) eq(pget(10, 10), 7, "line(x, y) continues from the last end point") eq(pget(9, 9), 7, "and runs diagonally")
cls(0) circfill(20, 20, 2, 7) eq(pget(20, 20), 7, "circfill center") eq(pget(22, 20), 7, "circfill radius") eq(pget(23, 20), 0, "circfill ends at r")
cls(0) circ(20, 20, 3, 7) eq(pget(23, 20), 7, "circ ring") eq(pget(20, 20), 0, "circ is hollow")
cls(0) ovalfill(10, 10, 14, 14, 7) eq(pget(12, 12), 7, "oval center") eq(pget(10, 10), 0, "oval corner is outside") eq(pget(10, 12), 7, "oval left middle") eq(pget(14, 12), 7, "oval right middle") eq(pget(12, 10), 7, "oval top middle")
cls(0) oval(10, 10, 20, 16, 7) eq(pget(15, 13), 0, "oval outline is hollow") eq(pget(10, 13), 7, "oval outline left") eq(pget(20, 13), 7, "oval outline right") eq(pget(15, 10), 7, "oval outline top") eq(pget(15, 16), 7, "oval outline bottom")
cls(7) eq(ink(0, 0, 5, 5), 36, "cls(7) fills with ink") cls(0) eq(ink(0, 0, 5, 5), 0, "cls(0)") cls(13) eq(ink(0, 0, 15, 15), 128, "cls(13) is a 50% dither") cls()
for c, count in pairs({[0] = 0, [1] = 48, [2] = 80, [3] = 96, [4] = 112, [5] = 96, [6] = 208, [7] = 256, [8] = 96, [9] = 176, [10] = 224, [11] = 144, [12] = 144, [13] = 128, [14] = 176, [15] = 224}) do
  cls(0) rectfill(0, 0, 15, 15, c) eq(ink(0, 0, 15, 15), count, "rectfill color " .. c)
end
cls(7) rectfill(0, 0, 3, 3, 0) eq(ink(0, 0, 3, 3), 0, "a color 0 fill paints paper") cls(0)
for c = 0, 15 do cls(0) pset(0, 0, c) eq(pget(0, 0), c >= 2 and 7 or 0, "pset color " .. c .. " is solid ink from 2 up") end
cls(0) line(0, 0, 5, 0, 8) eq(ink(0, 0, 5, 0), 6, "a line is solid, not dithered") cls(0) color(8) pset(0, 0) eq(pget(0, 0), 7, "color() sets the pen") color(0) pset(0, 0) eq(pget(0, 0), 0, "pen 0 erases") color()
cls(0) print("x", 0, 0, 8) ok(ink(0, 0, 5, 9) > 0, "print in color 8 is visible") cls(0) print("x", 0, 0, 1) eq(ink(0, 0, 5, 9), 0, "print in color 1 is paper") cls(0) print("x", 0, 0, 7) local glyph = ink(0, 0, 5, 9) cls(0) print("x", 0, 0, 13) eq(ink(0, 0, 5, 9), glyph, "print is never dithered")
cls(0) fillp(0b1010010110100101) rectfill(0, 0, 3, 3, 7) fillp()
eq(pget(0, 0), 0, "fillp bit set: untouched") eq(pget(1, 0), 7, "fillp bit clear: drawn") eq(pget(0, 1), 7, "fillp row 2") eq(pget(1, 1), 0, "fillp row 2 b") eq(pget(3, 3), 0, "fillp row 4") eq(pget(2, 3), 7, "fillp row 4 b") eq(ink(0, 0, 3, 3), 8, "half the pixels")
cls(7) fillp(0b1010010110100101) rectfill(0, 0, 3, 3, 0) fillp() eq(pget(0, 0), 7, "fillp keeps the old pixel") eq(pget(1, 0), 0, "fillp clears the others") cls(0) rectfill(0, 0, 3, 3, 7) eq(ink(0, 0, 3, 3), 16, "fillp() ends the pattern")
cls(0) camera(5, 5) pset(5, 5, 7) eq(pget(5, 5), 7, "pget uses the camera too") camera() eq(pget(0, 0), 7, "camera(5,5): world (5,5) is screen (0,0)") eq(pget(5, 5), 0, "camera() resets")
cls(0) clip(0, 0, 4, 4) pset(10, 10, 7) pset(2, 2, 7) clip() eq(pget(10, 10), 0, "clip rejects") eq(pget(2, 2), 7, "clip accepts") pset(10, 10, 7) eq(pget(10, 10), 7, "clip() resets")
cls(0) eq(print("ab", 10, 10), 22, "print returns the x after the text (6 px per letter)") eq(print("", 3, 3), 3, "empty text returns x")
cls(0) print("a", 0, 0, 7) print("b") ok(ink(0, 10, 5, 19) > 0, "print without x, y goes on the line below") eq(ink(0, 0, 5, 9) > 0, true, "the first line stays") cls(0) print("a", 0, 0, 7) cls() print("b") ok(ink(0, 0, 5, 9) > 0, "cls resets the cursor")
eq(font(), 0, "font() starts at 0") font(1) eq(font(), 1, "font(1) returns the font in use") cls(0) eq(print("ab", 10, 10, 7), 22, "print advances 6 px in font 1") ok(ink(10, 10, 15, 21) > 0, "font 1 draws")
font(2) cls(0) eq(print("ab", 10, 10, 7), 26, "print advances 8 px in font 2") print("c") ok(ink(10, 32, 17, 41) > 0, "print without x, y goes 16 px down in font 2 (the c is in rows 31..37)")
font(7) eq(font(), 2, "an unknown id leaves the font unchanged") font("text", 0, 0) eq(font(), 2, "font(text, x, y) is not TIC-80's here") cls(0) eq(text_width("Hello"), 40, "text_width follows the font") font(0) eq(text_width("Hello"), 30, "font(0) is back at 6x10")
cls(0) font(1) print("\u{24B6}", 0, 0, 7) ok(ink(0, 0, 5, 11) >= 10, "print draws the button icon") font(0)
cls(0) cursor(20, 30) print("c") ok(ink(20, 30, 26, 40) > 0, "cursor(x, y)") cls(0) print(12.5, 0, 0, 7) ok(ink(0, 0, 40, 9) > 0, "print of a number") print(nil, 0, 20, 7) print(true) print({}) print(print)
cls(0) print("a", 0, 0, 7) eq(ink(0, 0, 5, 9) > 0, true, "print draws") cls(0) print("a", 0, 0) color(7) eq(ink(0, 0, 5, 9) > 0, true, "print(s, x, y) keeps the pen")
local img = sprite{"#.#", ".#.", "o.o"}
cls(7) spr(img, 10, 10) eq(pget(10, 10), 7, "sprite ink") eq(pget(11, 10), 7, "sprite transparent keeps the screen") eq(pget(11, 11), 7, "sprite middle") eq(pget(10, 12), 0, "sprite o paints paper") eq(pget(11, 12), 7, "sprite . is transparent")
cls(0) spr(img, 10, 10) eq(ink(10, 10, 12, 12), 3, "sprite on paper") cls(0) spr(img, 10, 10, true) eq(pget(12, 10), 7, "flip_x") eq(pget(10, 10), 7, "flip_x symmetric") cls(0) spr(sprite{"#..", "...", "..."}, 10, 10, true) eq(pget(12, 10), 7, "flip_x moves the corner") cls(0) spr(sprite{"#..", "...", "..."}, 10, 10, false, true) eq(pget(10, 12), 7, "flip_y moves the corner")
local fresh = sprite{"##"} fresh.w = 8 eq(fresh.w, 2, "a field write on a sprite is ignored") eq(fresh.nosuch, nil, "an unknown sprite field is nil") eq(fresh[1], nil, "a numeric sprite index is nil")
eq(img.w, 3, "sprite w") eq(img.h, 3, "sprite h") cls(0) spr(sprite{".1.", "707"}, 0, 0) eq(ink(0, 0, 2, 1), 3, "digits are ink except 0 (transparent)") cls(0) spr(sprite("#.\n.#"), 0, 0) eq(ink(0, 0, 1, 1), 2, "sprite from one multi-line string")
spr(1, 5, 5) spr() sspr() map() pal() palt() eq(mget(1, 1), 0, "mget without a map") fget(1) mset(1, 1, 1) sget(1, 1) cls(0) circfill(3, 3, 1, 7)
eq(btn(), 0, "btn() is a bitfield") eq(btn(0), false, "btn(0)") eq(btn(9), false, "btn out of range") eq(btn(0, 1), false, "player 2") eq(btnp(), 0, "btnp()") eq(btnp(4), false, "btnp(4)") eq(BTN_A, 4, "BTN_A is the PICO-8 index") eq(SCREEN_W, 400, "SCREEN_W") eq(SCREEN_H, 240, "SCREEN_H") eq(width(), 400, "width()") eq(height(), 240, "height()")
eq(os.time() >= 1767225600, true, "os.time has a fixed epoch") eq(os.clock(), 0, "os.clock at start") eq(type(os.date()), "string", "os.date") eq(type(os.date("*t")), "table", "os.date *t") io.write("io.write goes to the console\n")
eq(require("math"), math, "require of a built-in module") eq(type(require("nosuchmodule")), "table", "require of an unknown module") eq(unpack({1, 2}), 1, "unpack") eq(select("#", unpack({1, 2})), 2, "unpack all") eq(math.pow(2, 3), 8, "math.pow") eq(math.floor(2.5), 2, "math.floor") eq(#os.date(), 19, "os.date fixed format")
eq(type(time()), "number", "time()") eq(_G.t(), time(), "t() is time()") eq(stat(7) == 30 or stat(7) == 60, true, "stat(7) is the frame rate") eq(cartdata("x"), true, "cartdata") dset(0, 1.5) eq(dget(0), 1.5, "dset/dget") dset(63, 7) eq(dget(63), 7, "last slot") dset(64, 9) eq(dget(64), 0, "slot 64 does not exist")
local co = cocreate(function() yield(1) return 2 end) local _, v1 = coresume(co) eq(v1, 1, "coroutines") eq(band(6, 3), 2, "band") eq(bor(4, 1), 5, "bor") eq(shl(1, 4), 16, "shl") eq(shr(16, 2), 4, "shr") eq(bxor(5, 1), 4, "bxor")
sfx("coin") sfx("nosuchsound") sfx(3) sfx(-1) sfx({wave = "tri", freq = 330, slide = 100, ms = 100}) sfx({}) sfx() music("t120 o4 l8 cdefgab>c") music("") music(3) music(nil) play("c") music("t200 l16 o5 c#d- e.. r4 n40 mn >>x<<")
eq(invert(), true, "invert() toggles on") eq(invert(), false, "invert() toggles off") eq(invert(true), true, "invert(true)") eq(invert(true), true, "invert(true) twice")
eq(invert(0), false, "invert(0) is off") eq(invert(1), true, "invert(1) is on") eq(invert(false), false, "invert(false)") eq(invert(nil), false, "invert(nil) is off")
cls(7) eq(pget(5, 5), 7, "invert does not touch the frame buffer") cls(0)
eq(1 && 2, 2, "&& is and") eq(nil || 5, 5, "|| is or") eq(!false, true, "!x is not x") eq(!(1 == 2), true, "!(...)") eq(1 & 3, 1, "& is still the bit operator") eq(1 | 2, 3, "| is still the bit operator")
local cnt = 0 cnt++ cnt++ eq(cnt, 2, "x++")
local c3 = 0 for i = 1, 5 do if i % 2 == 0 then continue end c3 += i local after = i end eq(c3, 9, "continue skips to the next iteration (locals after it are fine)")
local c4 = 0 local w = 0 while w < 6 do w += 1 for j = 1, 3 do if j == 2 then continue end c4 += 1 end if w > 2 then continue end c4 += 100 end eq(c4, 6 * 2 + 200, "continue in nested loops")
local continue = 3 eq(continue, 3, "continue is still a plain name when it is used as one") continue = continue + 1 eq(continue, 4, "continue assigned")
eq({10, 20, 30}[2], 20, "{...}[i]") eq({x = 7}.x, 7, "{...}.x")
local lenient = nil
eq(lenient.x, nil, "nil.x is nil") eq(lenient.x.y.z, nil, "nil.x.y.z is nil") lenient.x = 1 eq(#lenient, 0, "#nil is 0")
local seen = 0 for k, v in pairs(lenient) do seen += 1 end eq(seen, 0, "pairs(nil) has no items") for i, v in ipairs(lenient) do seen += 1 end eq(seen, 0, "ipairs(nil) has no items")
local grid = {{1, 2}, {3, 4}} eq(grid[5][1], nil, "a row past the grid is nil") eq(grid[1][2], 2, "a valid index is unchanged")
local holder = {} eq(holder:missing(), nil, "a missing method is a call of nil") eq(holder.field(), nil, "a missing field function is a call of nil") local nofun eq(nofun(), nil, "a local nil is a call of nil")
eq(btn(1) - btn(0) + 3, 3, "booleans are 1 and 0 in arithmetic") eq(true + true, 2, "true + true") eq(false * 5, 0, "false * 5") eq(true > false, true, "true > false") eq("x" .. true, "xtrue", "true in ..")
eq((5).y, nil, "number.y is nil") eq((5)(), 5, "a number called gives the number") local sp = sprite{"#"} eq(sp:h_missing(), nil, "missing method of a sprite")
local lst = {} add(lst, "a") add(lst, "b") add(lst, 1, "c") eq(lst[1], "c", "add(t, i, v) is the table.insert order") eq(#lst, 3, "add(t, i, v) inserts") add(lst, 5, 2) eq(lst[2], 5, "add(t, v, i) with numbers is unchanged") add(lst, 7, 99) eq(lst[#lst], 7, "add(t, v, 99) appends when the index is past the end")
eq(sprite{}.w, 1, "sprite{} is a 1x1 empty picture")
-- The expected values are from the PICO-8 manual.
eq(5 ^^ 3, 6, "^^ is xor") eq(0b0110 ^^ 0b0011, 0b0101, "^^ bits") eq(5 ~ 3, 6, "~ is xor too") eq(1 <<> 1, 2, "<<> rotates left") eq(1 >>< 1, -2147483648, ">>< rotates right") eq(rotl(0x80000000, 1), 1, "rotl wraps the top bit") eq(rotr(1, 1), -2147483648, "rotr wraps the low bit")
eq(rotl(0x12345678, 8), 0x34567812, "rotl by a byte") eq(rotr(0x12345678, 8), 0x78123456, "rotr by a byte") eq(rotl(5, 0), 5, "rotl by 0") eq(rotl(5, 32), 5, "rotl by 32 is a full turn") eq(3 <<> 1 + 1, 12, "<<> binds like the shifts") eq(1 + 1 <<> 1, 4, "+ binds tighter than <<>")
local bits = 3 bits |= 4 eq(bits, 7, "|=") bits &= 6 eq(bits, 6, "&=") bits ^^= 2 eq(bits, 4, "^^=") bits <<= 2 eq(bits, 16, "<<=") bits >>= 1 eq(bits, 8, ">>=") bits >>>= 1 eq(bits, 4, ">>>=") bits <<>= 1 eq(bits, 8, "<<>=") bits >><= 3 eq(bits, 1, ">><=")
eq(-8 >> 1, -4, ">> keeps the sign") eq(-8 >>> 1, 2147483644, ">>> shifts in zeros") eq(lshr(-8, 1), 2147483644, "lshr") eq(bnot(0), -1, "bnot") eq(bxor(0b1010, 0b0110), 0b1100, "bxor manual") eq(band(67, 63), 3, "67 & 63 is 3 as in the manual") eq(67 & 63, 3, "& operator")
eq(0b101.1, 5.5, "binary literal with a fraction") eq(0x1.8, 1.5, "hex literal with a fraction") eq(9 \ 2, 4, "9 \\ 2 is 4") eq(-9 \ 2, -5, "\\ is floor division")
local wi = 0 while (wi < 5) wi += 1
eq(wi, 5, "while (c) stmt") local wj = 0 while (wj < 3) wj += 1 wj += 10
eq(wj, 11, "the one-line while body takes the rest of its line (+1 +10 per pass)") local wk = 9 if (wk > 5) wk = 1 else wk = 2
eq(wk, 1, "if (c) a else b: then") wk = 9 if (wk < 5) wk = 1 else wk = 2
eq(wk, 2, "if (c) a else b: else") wk = 0 if (false) wk = 1 else wk += 4 wk += 1
eq(wk, 5, "the else part takes the rest of the line")
eq(#"a\*3b", 4, "\\* is one control character") eq(ord("\*"), 1, "\\* is 1") eq(ord("\#"), 2, "\\# is 2") eq(ord("\-"), 3, "\\- is 3") eq(ord("\|"), 4, "\\| is 4") eq(ord("\+"), 5, "\\+ is 5") eq(ord("\^"), 6, "\\^ is 6") eq(ord("\a"), 7, "\\a") eq(ord("\f"), 12, "\\f") eq(ord("\0"), 0, "\\0")
eq(tostr(17, 0x1), "0x0011.0000", "tostr hex") eq(tostr(17, 0x3), "0x00110000", "tostr 0x3") eq(tostr(17, 0x2), "1114112", "tostr 0x2") eq(tostr(-1, 0x2), "-65536", "tostr 0x2 negative") eq(tostr(1.5, 0x1), "0x0001.8000", "tostr hex fraction") eq(tostr(17, 0), "17", "tostr flags 0") eq(tostr(true), "true", "tostr true")
eq(tonum("ff", 0x1), 255, "tonum hex") eq(tonum("1114112", 0x2), 17, "tonum 0x2") eq(tonum("1234abcd", 0x3), 0x1234.abcd, "tonum 0x3") eq(tonum("hoge"), nil, "tonum of text is nothing") eq(tonum("hoge", 0x4), 0, "tonum 0x4 gives 0") eq(tonum("17.5"), 17.5, "tonum string") eq(tonum("zz", 0x1), 0, "tonum hex: other characters are 0") eq(tonum(17.5), 17.5, "tonum number")
local o1, o2, o3 = ord("1234", 2, 3) eq(o1, 50, "ord index") eq(o2, 51, "ord n results") eq(o3, 52, "ord third") eq(ord("@"), 64, "ord") eq(ord("123", 9), nil, "ord out of range") eq(ord(5), nil, "ord of a number") eq(chr(104, 101, 108, 108, 111), "hello", "chr many")
eq(sub("the quick brown fox", 5, 9), "quick", "sub manual") eq(sub("the quick brown fox", 5), "quick brown fox", "sub open") eq(sub("the quick brown fox", 5, true), "q", "sub(s, i, true) is one character") eq(sub("abc", 2, 2), "b", "sub 2,2")
eq(#pack(1, nil, 3), 3, "pack keeps the holes") eq(pack(1, 2, 3).n, 3, "pack n") eq(select("#", unpack({1, 2, 3})), 3, "unpack")
eq(type(nil), "nil", "type") eq(type(1), "number", "type number") eq(type("x"), "string", "type string") eq(type({}), "table", "type table") eq(type(print), "function", "type function")
eq(select(2, "a", "b", "c"), "b", "select") eq(select("#", 1, 2, 3), 3, "select #") eq(rawlen({1, 2}), 2, "rawlen") eq(rawequal({}, {}), false, "rawequal") eq(rawget(setmetatable({}, {__index = function() return 1 end}), "x"), nil, "rawget") eq(getmetatable(setmetatable({}, {})) ~= nil, true, "getmetatable")
local vec = {__add = function(a, b) return {x = a.x + b.x} end} local v1, v2 = setmetatable({x = 2}, vec), setmetatable({x = 1}, vec) eq((v1 + v2).x, 3, "metatables")
local co2 = cocreate(function(a) local b = yield(a + 1) return b * 2 end) local ok1, r1 = coresume(co2, 1) local ok2, r2 = coresume(co2, 10) eq(r1, 2, "coroutine yield value") eq(r2, 20, "coroutine return") eq(costatus(co2), "dead", "costatus dead") eq(costatus(cocreate(function() end)), "suspended", "costatus suspended")
local okx, errx = coresume(cocreate(function() error("boom") end)) eq(okx, false, "an error in a coroutine does not stop the program") ok(errx ~= nil, "coresume gives the message")
cls(0) pal(7, 0) rectfill(0, 0, 3, 3, 7) eq(ink(0, 0, 3, 3), 0, "pal(7, 0): color 7 is drawn as 0") pset(1, 1, 7) eq(pget(1, 1), 0, "pal also maps pset") pal() cls(0) rectfill(0, 0, 3, 3, 7) eq(ink(0, 0, 3, 3), 16, "pal() resets the draw palette")
pal({[7] = 0}) cls(0) pset(1, 1, 7) eq(pget(1, 1), 0, "pal(table) with a key") pal() cls(0) pset(1, 1, 2) eq(pget(1, 1), 7, "color 2 is ink without pal") pal({1, 1, 5, 5, 5, 6, 7, 13, 6, 7, 7, 6, 13, 6, 7, 1}) cls(0) pset(1, 1, 2) eq(pget(1, 1), 0, "pal(table) of 16 entries: color 2 is drawn as 1 (paper)") pal()
pal(2, 7) cls(0) pset(1, 1, 2) eq(pget(1, 1), 7, "pal(2, 7): color 2 is drawn as 7 (ink)") pal(2, 2) pset(2, 1, 2) eq(pget(2, 1), 7, "pal(c, c) is the identity (color 2 is ink)") pal(1, 7) pset(3, 1, 1) eq(pget(3, 1), 7, "color 1 as 7") pal()
cls(0) rrectfill(0, 0, 10, 6, 2, 7) eq(pget(0, 0), 0, "rrectfill: the corner is cut") eq(pget(2, 0), 7, "rrectfill: the top edge") eq(pget(5, 3), 7, "rrectfill: inside") eq(pget(9, 5), 0, "rrectfill: the far corner is cut") eq(ink(0, 0, 9, 5), 48, "rrectfill with radius 2 cuts 3 pixels from each corner (60 - 12)")
cls(0) rrect(0, 0, 10, 6, 2, 7) eq(pget(5, 0), 7, "rrect: top edge") eq(pget(5, 5), 7, "rrect: bottom edge") eq(pget(0, 3), 7, "rrect: left edge") eq(pget(9, 3), 7, "rrect: right edge") eq(pget(5, 3), 0, "rrect: hollow") eq(pget(0, 0), 0, "rrect: the corner is cut")
cls(0) rrectfill(0, 0, 10, 6, 0, 7) eq(ink(0, 0, 9, 5), 60, "rrect with radius 0 is a rectangle") cls(0) rrectfill(0, 0, 0, 6, 2, 7) eq(ink(0, 0, 9, 5), 0, "rrect with width 0 draws nothing") cls(0) rrectfill(0, 0, 4, 4, 99, 7) eq(pget(0, 0), 0, "the radius is limited to half the size") eq(pget(2, 2), 7, "the limited radius still fills the middle")
cls(0) line() line(5, 5) eq(ink(0, 0, 20, 20), 0, "line() then line(x, y) only sets the end point") line(8, 5, 7) eq(ink(0, 0, 20, 20), 4, "the next line(x, y) draws from it (5,5)-(8,5)") eq(pget(5, 5), 7, "from the set end point")
cls(0) clip(0, 0, 10, 10) clip(5, 5, 10, 10, true) pset(7, 7, 7) pset(12, 12, 7) pset(2, 2, 7) clip() eq(pget(7, 7), 7, "clip(.., true): inside both") eq(pget(12, 12), 0, "clip(.., true): outside the old rectangle") eq(pget(2, 2), 0, "clip(.., true): outside the new one")
cls(0) clip(0, 0, 10, 10) clip(5, 5, 10, 10) pset(12, 12, 7) clip() eq(pget(12, 12), 7, "clip without the flag replaces the rectangle")
cls(0) circ(20, 20, -1, 7) circfill(20, 20, -1, 7) eq(ink(10, 10, 30, 30), 0, "a negative radius draws nothing") cls(0) circfill(20, 20, 0, 7) eq(pget(20, 20), 7, "radius 0 is a point")
cls(0) cursor(5, 7) print("x") local cx0 = ink(5, 7, 10, 16) ok(cx0 > 0, "cursor(x, y)") cls(0) cursor(0, 0, 7) print("y") ok(ink(0, 0, 5, 9) > 0, "cursor(x, y, c) sets the color") color(7)
cls(0) camera(5, 5) camera() eq(print("hoge", 0, -20, 7), 24, "print returns the right-most x (off screen too)")
cls(0) eq(print("ab\0cd", 0, 0, 7), 12, "\\0 ends the text") cls(0) eq(print("\*3a", 0, 0, 7), 18, "\\* repeats the next character: 3 of them") eq(ink(0, 0, 17, 9) >= 3 * ink(0, 0, 5, 9), true, "the repeated character is drawn 3 times")
cls(0) print("\-0a", 30, 0, 7) ok(ink(14, 0, 19, 9) > 0 and ink(30, 0, 35, 9) == 0, "\\- shifts the cursor by P0 - 16 pixels (here -16)") eq(print("\-ga", 30, 0, 7), 36, "\\-g shifts by 0") cls(0) print("a\|ra", 0, 20, 7) ok(ink(6, 31, 11, 40) > 0 and ink(6, 20, 11, 30) == 0, "\\| shifts down by P0 - 16 (11 here)")
eq(print("a\tb", 0, 0, 7), 30, "\\t goes to the next tab stop (4 characters) and b follows") eq(print("a\rb", 0, 0, 7), 6, "\\r returns to the start of the line (b over a)") eq(print("ab\bc", 0, 0, 7), 12, "\\b steps back one character")
cls(0) print("a\nb", 0, 0, 7) ok(ink(0, 10, 5, 19) > 0, "\\n goes to the next line") eq(print("\+gga", 0, 0, 7), 6, "\\+ with P0 = P1 = 16 does not move")
color(0) print("\f7x", 0, 0) cls(0) pset(0, 0) eq(pget(0, 0), 7, "\\f7 sets the foreground color and it stays after the print") color(7)
cls(0) print("\#7\f0ab", 0, 0) ok(ink(0, 0, 11, 9) > 40, "\\#7 draws a background behind the text") cls(0) print("\#0ab", 0, 0, 7) ok(ink(0, 0, 11, 9) > 0, "\\#0 background (paper) under ink text")
cls(0) print("\^j55x", 0, 0, 7) ok(ink(20, 20, 25, 29) > 0 and ink(0, 0, 10, 10) == 0, "\\^j jumps to P0 * 4, P1 * 4") cls(7) print("\^c0", 0, 0, 7) eq(ink(0, 0, 20, 20), 0, "\\^c0 clears the screen")
cls(0) print("\^ux", 0, 0, 7) ok(ink(0, 9, 5, 9) == 6, "\\^u underlines (row 9 of the cell is solid)") cls(0) print("\^ix", 0, 0, 7) ok(ink(0, 0, 5, 9) > 30, "\\^i inverts: a solid cell with the letter cut out")
cls(0) eq(print("\^:ff00000000000000", 0, 0, 7), 8, "\\^: one-off character is 8 wide") eq(ink(0, 0, 7, 0), 8, "its first row is solid") cls(0) print("\^.\255\0\0\0\0\0\0\0", 0, 0, 7) eq(ink(0, 0, 7, 0), 8, "\\^. takes 8 raw bytes")
cls(0) print("\^:0100000000000000", 0, 0, 7) eq(pget(0, 0), 7, "one-off characters: the low bit is the left pixel") eq(pget(7, 0), 0, "and the high bit the right one")
cls(0) print("\^w\^tx", 0, 0, 7) eq(ink(0, 0, 11, 19) > ink(0, 0, 5, 9), true, "\\^w with \\^t makes the text 2x") cls(0) print("\^pxy", 0, 0, 7) eq(ink(0, 0, 23, 19) > ink(0, 0, 11, 9), true, "\\^p is wide and tall")
cls(0) print("a\^sg\tb", 0, 0, 7) ok(ink(16, 0, 21, 9) > 0, "\\^s sets the tab stop width in pixels (here 16)")
music(-1) eq(stat(6), "", "stat(6) is the empty parameter string") eq(stat(57), false, "stat(57): no music playing") eq(stat(110), false, "stat(110): not in frame-by-frame mode") eq(stat(100), nil, "stat(100): no breadcrumb") eq(stat(80), 2026, "stat(80): the year of the fixed clock") eq(stat(46), -1, "stat(46): no sfx on channel 0") eq(stat(4), 0, "stat(4): no clipboard (0)")
eq(stat(7), stat(8), "stat(7) and stat(8) are the frame rate") ok(stat(0) > 0, "stat(0) is the Lua memory in KB") ok(stat(1) >= 0, "stat(1) is the cpu share") eq(stat(32), 0, "no mouse") eq(stat(34), 0, "no mouse buttons") eq(stat(999), 0, "an index without a meaning is 0")
music("c d e") eq(stat(57), true, "stat(57) while music() plays") music(-1) eq(stat(57), false, "stat(57) after music(-1)")
camera(5, 5) clip(0, 0, 3, 3) fillp(0b1010101010101010) color(1) pal(7, 0) reset() cls(0) pset(0, 0, 7) pset(5, 5) fillp() eq(pget(0, 0), 7, "reset(): camera, pal and clip are back") eq(pget(5, 5), 7, "reset(): color is 7 again") clip() camera() pal() cursor(0, 0) color(7)
eq(menuitem(1, "x"), nil, "menuitem without a function is ignored") menuitem(1, "one", function() end) menuitem(1) menuitem(9, "bad", function() end) menuitem(0, "bad", function() end)
cls(0) sset(11, 0, 7) mset(0, 0, 1) tline(0, 0, 7, 0, 0, 0) eq(pget(3, 0), 7, "tline: pixel 3 samples sheet pixel (3, 0) of tile 1") eq(ink(0, 0, 7, 0), 1, "tline: transparent pixels are skipped")
cls(0) tline(0, 5, 7, 5, 0, 0, 0.125, 0, 2) eq(ink(0, 5, 7, 5), 0, "tline with a layer mask skips tiles whose flags do not match") fset(1, 1, true) tline(0, 5, 7, 5, 0, 0, 0.125, 0, 2) eq(pget(3, 5), 7, "tline with a matching layer mask draws")
cls(0) tline(10, 0, 10, 7, 0, 0, 0, 0.125) eq(ink(10, 0, 10, 7), 0, "tline down a column of tile 1 at x = 0 (sheet pixel (0, y) is clear)") sset(8, 3, 7) tline(10, 0, 10, 7, 0, 0, 0, 0.125) eq(pget(10, 3), 7, "tline with mdy: pixel i samples row i")
cls(0) tline(0, 0, 0, 0, 100, 0) eq(pget(0, 0), 0, "tline off the map draws nothing") mset(0, 0, 0) sset(11, 0, 0) sset(8, 3, 0) fset(1, 0)
cls(0) sset(8, 0, 7) mset(1, 0, 1) tline(0, 0, 7, 0, 1, 0, 0, 0) eq(pget(0, 0), 7, "tline with mdx = 0 repeats one sheet pixel") eq(ink(0, 0, 7, 0), 8, "all eight pixels") mset(1, 0, 0) sset(8, 0, 0)
cls(0) sset(8, 0, 7) mset(0, 0, 1) tline(16) tline(0, 0, 3, 0, 0, 0, 1, 0) eq(ink(0, 0, 3, 0), 1, "tline(16): coordinates are in pixels, mdx = 1 is one pixel") eq(pget(0, 0), 7, "the first pixel samples (0, 0)") tline(13) mset(0, 0, 0) sset(8, 0, 0) palt()

dset(0, n)
function _draw() end
