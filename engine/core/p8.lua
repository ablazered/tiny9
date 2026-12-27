_cstat = stat                                                  -- Saves the C stat: the system part replaces the global.
local floor, type, tonumber, tostring = math.floor, type, tonumber, tostring
local tinsert, tremove, sfind, ssub, sbyte, schar = table.insert, table.remove, string.find, string.sub, string.byte, string.char
local spack, sformat = string.pack, string.format
local tone_at, sfx_at, snd_clear, frame, sfx_block = tone_at, sfx_at, snd_clear, frame, _sfx_block
local note, stat, tostr, printh, all_note = _note, _cstat, tostr, printh, _all_note

function add(t, v, i)
  if t == nil then return end
  if i ~= nil and type(i) ~= "number" and type(v) == "number" then
    v, i = i, v
    note("add-order", "add(t, i, v) is table.insert order; on Tiny9 it is add(t, v, i)")
  end
  if i then
    local n = #t + 1
    i = floor(i)
    tinsert(t, i < 1 and 1 or i > n and n or i, v)
  else t[#t + 1] = v end
  return v
end

function del(t, v)
  if t == nil then return end
  for i = 1, #t do
    if t[i] == v then tremove(t, i) return v end
  end
end

function deli(t, i)
  if t == nil then return end
  local n = #t
  i = i and floor(i) or n
  if i < 1 or i > n then return end
  return tremove(t, i)
end

function count(t, v)
  if t == nil then return 0 end
  if v == nil then return #t end
  local n = 0
  for i = 1, #t do if t[i] == v then n = n + 1 end end
  return n
end

-- Iterates the live table, so deleting the current item does not skip the next one. The item is returned twice to support `for i, v in all(t)`.
function all(t)
  t = t or {}
  local i, cur = 0, nil
  return function()
    if i == 0 then all_note() end
    if i == 0 or t[i] == cur then i = i + 1 end
    cur = t[i]
    return cur, cur
  end
end

function foreach(t, f)
  for v in all(t) do f(v) end
end

function sub(s, i, j)
  i = i and floor(i) or 1
  if j == true then j = i end
  return ssub(tostr(s), i, j and floor(j) or -1)
end

-- flags: 0x1 unsigned hex string (other characters are 0), 0x2 signed 32-bit integer >> 16, 0x4 failed conversion gives 0, not nothing
function tonum(v, flags)
  flags = flags and floor(flags) or 0
  local k, r = type(v)
  if k == "number" then r = v
  elseif k == "string" then
    if flags & 1 ~= 0 then
      local n = 0                                           -- int32 arithmetic wraps: n is the signed value of the 32 bits
      for c in v:lower():gmatch(".") do n = n * 16 + (tonumber(c, 16) or 0) end
      r = flags & 2 ~= 0 and n / 65536 or n < 0 and n + 4294967296.0 or n
    elseif flags & 2 ~= 0 then r = floor(tonumber(v) or 0) / 65536
    else r = tonumber(v) end
  elseif v == true then r = 1
  elseif v == false then r = 0 end
  if r == nil and flags & 4 ~= 0 then return 0 end
  return r
end

function chr(...)
  local t = {...}
  for i = 1, #t do t[i] = schar(floor(tonumber(t[i]) or 0) % 256) end
  return table.concat(t)
end

function ord(s, i, n)
  if type(s) ~= "string" then return end
  i = i and floor(i) or 1
  return sbyte(s, i, i + (n and floor(n) or 1) - 1)
end

function pack(...) return table.pack(...) end

function split(s, sep, conv)
  s = s == nil and "" or tostr(s)
  if sep == nil then sep = "," end
  if conv == nil then conv = true end
  local out = {}
  if s == "" then return out end
  if type(sep) == "number" then
    local n = floor(sep)
    if n < 1 then n = 1 end
    for i = 1, #s, n do out[#out + 1] = ssub(s, i, i + n - 1) end
  elseif sep == "" then
    for i = 1, #s do out[i] = ssub(s, i, i) end
  else
    local i, ls = 1, #sep
    while true do
      local a = sfind(s, sep, i, true)
      if not a then out[#out + 1] = ssub(s, i) break end
      out[#out + 1] = ssub(s, i, a - 1)
      i = a + ls
    end
  end
  if conv then
    for i = 1, #out do
      local v = tonumber(out[i])
      if v ~= nil then out[i] = v end
    end
  end
  return out
end
string.split = split

-- %d takes the floor of a fractional number. Other conversions work as in Lua.
function string.format(fmt, ...)
  local args = {...}
  local n, k = select("#", ...), 0
  for conv in tostr(fmt):gmatch("%%[-+ #0]*%d*%.?%d*([%a%%])") do
    if conv ~= "%" then
      k = k + 1
      local a = args[k]
      if type(a) == "number" and (conv == "d" or conv == "i" or conv == "x" or conv == "X" or conv == "c" or conv == "o") then
        args[k] = floor(a)
      end
    end
  end
  return sformat(fmt, table.unpack(args, 1, n))
end

function band(a, b) return floor(a or 0) & floor(b or 0) end
function bor(a, b) return floor(a or 0) | floor(b or 0) end
function bxor(a, b) return floor(a or 0) ~ floor(b or 0) end
function bnot(a) return ~floor(a or 0) end
function shl(a, n) return floor(a or 0) << floor(n or 0) end
function shr(a, n) return floor(a or 0) >> floor(n or 0) end       -- Arithmetic shift (the >> operator too): the sign stays.
function lshr(a, n) return floor(a or 0) >>> floor(n or 0) end

cocreate, coresume, costatus, yield = coroutine.create, coroutine.resume, coroutine.status, coroutine.yield

function __init() local f = _init or init if f then f() end end
function __update() local f = _update60 or _update or update if f then f() end end
function __draw() local f = _draw or draw or TIC if f then f() end end
function __sleep() if _sleep then _sleep() end end

function cartdata() return true end

local has_part = has
function has(name)
  if has_part(name) then return true end
  if type(name) == "string" and type(_G[name]) == "function" then
    note("has:" .. name, "has(\"" .. name .. "\"): an ordinary function always exists; has() is for optional parts (sound, music, save, sheet, ...)")
    return true
  end
  return false
end

-- The sound, system, compat and fx parts load at the first use of one of their names to save memory. Program definitions are kept.
local api_same, api_set = _api_same, _api_set   -- The list of engine API functions is in C, outside the Lua heap.

-- wraps: engine functions that the part wraps in Lua. Each wrapper counts as the engine function unless the program replaced the name.
local function load_part(part, names, wraps)
  local before = {}
  for _, name in ipairs(names) do before[name] = rawget(_G, name) end
  for _, name in ipairs(wraps or {}) do before[name] = rawget(_G, name) end
  _part(part)
  local function settle(name)
    local was = before[name]
    if was ~= nil and not api_same(name, was) then _G[name] = was
    else
      local now = rawget(_G, name)
      if type(now) == "function" then api_set(name, now) end
    end
  end
  for _, name in ipairs(names) do settle(name) end
  for _, name in ipairs(wraps or {}) do settle(name) end
end

local function lazy(part, names, wraps)
  for _, name in ipairs(names) do
    local stub
    stub = function(...)
      load_part(part, names, wraps)
      local f = _G[name]
      if f == stub then note("lazy:" .. name, name .. "() is not available") return end
      return f(...)
    end
    _G[name] = stub
  end
end
local sound_names = {"sfx", "music", "play"}
lazy("sound", sound_names)
_G.sfx_at = function(delay, b)
  local ty = type(b)
  if ty == "table" then
    if not _sfx_bytes then load_part("sound", sound_names) end
    b = _sfx_bytes(b)
  elseif ty ~= "userdata" and (ty ~= "string" or #b ~= 12) then error("sfx_at: argument 2 must be a table of sfx fields or 12 bytes", 2) end
  return sfx_at(delay, b)
end
lazy("system", {"rotl", "rotr", "run", "reboot", "stop", "reset", "extcmd", "stat", "menuitem"})
lazy("compat", {"mapdraw"})
lazy("fx", {"tween", "tween_stop", "transition", "transition_cover", "transition_uncover", "after", "every", "cancel", "cancel_all", "jingle", "title", "gameover"}, {"fx_clear"})
local compat_names = {"mapdraw", "unpack", "os", "io", "require", "love", "pyxel", "playdate", "pygame"}
local function lazy_read(tab, part, names)
  setmetatable(tab, {__index = function(t, k) if names[k] then load_part(part, compat_names) return rawget(t, k) end end})
end
lazy_read(_G, "compat", {unpack = 1, os = 1, io = 1, require = 1, love = 1, pyxel = 1, playdate = 1, pygame = 1})
lazy_read(math, "compat", {pow = 1, round = 1, log10 = 1, mod = 1, atan2 = 1, cosh = 1})
lazy_read(table, "compat", {getn = 1})
-- The fx part receives the original engine functions, so later redefinitions by the program do not affect the part.
_fxn = {ease_id = _ease_id, ease_at = _ease_at, bigprint = _bigprint, font = font, ease = ease, max = max, min = min, flr = flr, sin = sin,
        timer_start = timer_start, timer_next = timer_next, timer_cancel = timer_cancel, timer_clear = timer_clear, fx_clear = fx_clear}

function lerp(a, b, t) return a + (b - a) * t end
function clamp(v, lo, hi) return v < lo and lo or v > hi and hi or v end
