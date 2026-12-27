-- id: rogue
-- name: Rogue
-- Rogue 5.4.4 (Toy, Wichman, Arnold; BSD license, see LICENSE.TXT of the original) recreated function by function for the Tiny9 console.
-- Every Lua function names the C file it was ported from. Chars are integers (as in C); 'str_t' etc. are plain numbers.
-- Lua has floored // and %, C truncates: div() and mod() are the C operators where an operand can be negative.
-- how: Ⓑ opens the command menu
--   Ⓧ shows the pack
--   Ⓨ or select + direction: run
--   start: repeat count (20s)
-- controls: dpad=move A=stairs, pick up, search B=command menu X=inventory Y=run (with a direction) select=run to the next thing start=repeat count
-- screen: min 384x168

ENGINE_RND = rndi                                        -- Engine random generator, seeded from entropy.
function div(a, b) local q = a // b; if q < 0 and q * b ~= a then q = q + 1 end return q end
function mod(a, b) return math.fmod(a, b) end
function abs(a) if a < 0 then return -a end return a end
function sgn1(a) if a < 0 then return -1 elseif a > 0 then return 1 end return 0 end
function max(a, b) if a > b then return a end return b end
function min(a, b) if a < b then return a end return b end
function B(x) return x and 1 or 0 end
function ch(s) return string.byte(s) end
function isalpha(c) return (c >= 65 and c <= 90) or (c >= 97 and c <= 122) end
function isdigit(c) return c >= 48 and c <= 57 end
function islower(c) return c >= 97 and c <= 122 end
function isupper(c) return c >= 65 and c <= 90 end
function isspace(c) return c == 32 or (c >= 9 and c <= 13) end
function toupper(c) if islower(c) then return c - 32 end return c end
function tolower(c) if isupper(c) then return c + 32 end return c end
function CTRL(c) return c & 31 end

-- A subset of C sprintf: %d, %s, %c and %%, with flags, width, '*' width and precision.
function sprintf(f, ...)
  local args, n = {...}, 0
  local function nxt() n = n + 1; return args[n] end
  return (string.gsub(f, "%%([-0 #+]*)(%*?%d*)%.?(%*?%d*)l?([dsc%%xX])", function(fl, w, p, k)
    if k == "%" then return "%" end
    if w == "*" then w = tostring(nxt()) end
    if p == "*" then p = tostring(nxt()) end
    local v = nxt()
    if k == "s" then v = v == nil and "(null)" or tostring(v) end
    if k == "d" or k == "x" or k == "X" then v = math.tointeger(v) or math.floor(v) end
    if k == "c" then v = v & 255 end
    return string.format("%" .. fl .. w .. (p ~= "" and "." .. p or "") .. k, v)
  end))
end

seed = 0
dnum = 0
function RN() seed = seed * 11109 + 13849; return (seed >>> 16) & 0xffff end
function rnd(range) if range == 0 then return 0 end return math.fmod(RN(), range) end
function roll(number, sides)
  local dtotal = 0
  while number > 0 do number = number - 1; dtotal = dtotal + rnd(sides) + 1 end
  return dtotal
end

function ce(a, b) return a.x == b.x and a.y == b.y end
function copyc(c) return { x = c.x, y = c.y } end
function setc(dst, src) dst.x = src.x; dst.y = src.y; return dst end
function dist(y1, x1, y2, x2) return (x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1) end
function dist_cp(c1, c2) return dist(c1.y, c1.x, c2.y, c2.x) end
function copy_stats(s) return { s_str = s.s_str, s_exp = s.s_exp, s_lvl = s.s_lvl, s_arm = s.s_arm, s_hpt = s.s_hpt, s_dmg = s.s_dmg, s_maxhp = s.s_maxhp } end
function atoi(s) return tonumber(s:match("^%s*([+-]?%d+)")) or 0 end
