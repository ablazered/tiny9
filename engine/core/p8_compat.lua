function mapdraw() note("mapdraw", "mapdraw() is not available on Tiny9; draw a map with map(cell_x, cell_y, x, y, w, h)") end

unpack = table.unpack
table.getn = function(t) return #t end
math.pow = function(a, b) return a ^ b end
math.round = function(x) return floor(x + 0.5) end
math.log10 = function(x) return math.log(x, 10) end
math.mod, math.atan2 = math.fmod, function(y, x) return math.atan(y, x) end
math.cosh = function(x) return (2.718281828 ^ x + 2.718281828 ^ -x) / 2 end

local T0 = 1767225600   -- 2026-01-01 00:00:00 UTC, the fixed start of os.time()
os = {
  time = function() return T0 + floor(time()) end,
  clock = function() return time() end,
  date = function(f)
    if type(f) == "string" and ssub(f, -2) == "*t" then
      return {year = 2026, month = 1, day = 1, hour = 0, min = 0, sec = floor(time()) % 60, wday = 5, yday = 1, isdst = false}
    end
    return "2026-01-01 00:00:00"
  end,
  getenv = function() return nil end,
  exit = function() exit() end,
  difftime = function(a, b) return a - (b or 0) end,
}
io = {
  write = function(...)
    local t = {...}
    for i = 1, select("#", ...) do t[i] = tostr(t[i]) end
    printh(table.concat(t))
  end,
  read = function() return nil end,
  open = function() return nil, "files are not available on Tiny9" end,
}
local MODULES = {math = math, string = string, table = table, os = os, io = io, utf8 = utf8, coroutine = coroutine}
-- require(name) loads a cart part (blob "name.lua", tools/pack.py --module) or a standard library. It reads nothing outside the cart.
local require_part = _require_part
function require(name)
  local m = type(name) == "string" and require_part(name)
  if m then return m end
  m = MODULES[name]
  if m then return m end
  note("require:" .. tostr(name), "require(\"" .. tostr(name) .. "\") finds no such part in the cart (parts are added with pack.py --module NAME=FILE); there is no file system on Tiny9")
  return {}
end

local function ghost(name, hint, fields)
  local g = {}
  setmetatable(g, {__index = function(_, k) return fields and fields[k] or g end, __call = function() note(name, name .. " is not available on Tiny9; " .. hint) end})
  _G[name] = g
end
local TINY = "define _init(), _update(), _draw() and draw with cls, rectfill, print, spr(sprite{...}, x, y)"
local POINTER = {}
setmetatable(POINTER, {__index = function() return POINTER end, __call = function() note("love.mouse", "no mouse on Tiny9: use a d-pad cursor") end})
ghost("love", TINY, {mouse = POINTER})
ghost("pyxel", TINY)
ghost("playdate", TINY)
ghost("pygame", TINY)

