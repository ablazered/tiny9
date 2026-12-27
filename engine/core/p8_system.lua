function rotl(a, n) a, n = floor(a or 0), floor(n or 0) & 31 return (a << n) | (a >>> (32 - n)) end
function rotr(a, n) a, n = floor(a or 0), floor(n or 0) & 31 return (a >>> n) | (a << (32 - n)) end

local cstat = stat
local CLOCK_NOTE = "stat(80..95): Tiny9 has no real-time clock; the date counts from 2026-01-01 00:00:00 when the program starts"
local function clock(i)
  note("clock", CLOCK_NOTE)
  local s = floor(time())
  local v = {2026, 1, 1, s // 3600 % 24, s // 60 % 60, s % 60}
  return v[i + 1]
end
local function audio(i)
  if i == 57 then return music_playing() end
  note("stat-audio", "stat(16..26, 46..56): there is no sfx bank or pattern list on Tiny9, so no sfx index or pattern number; stat(57) tells whether music() plays")
  return (i < 50 or i == 54) and -1 or 0
end
_G.stat = function(n)      -- The function is set through _G because the local `stat` in this chunk is the C function.
  n = floor(tonumber(n) or 0)
  if n >= 16 and n <= 26 then return audio(n + 30)
  elseif n >= 46 and n <= 57 then return audio(n)
  elseif n >= 80 and n <= 85 then return clock(n - 80)
  elseif n >= 90 and n <= 95 then return clock(n - 90)
  elseif n == 6 then return ""                                        -- stat(4) returns 0 so that a program that uses the value as a number keeps running.
  elseif n == 100 then return nil
  elseif n == 110 or n == 120 or n == 121 then return false
  end
  return cstat(n)
end

local stopped
function run() _restart() end                                  -- the program restarts between frames
function reboot() _restart() end
function stop(msg)                                             -- The rest of the callback runs before the program exits to the shell.
  printh("stop" .. (msg ~= nil and ": " .. tostr(msg) or ""))
  stopped = true
  exit()
end
function reset() camera() clip() fillp(0) pal() palt() color(7) cursor(0, 0) end
function extcmd(cmd)
  if cmd == "pause" then _menu_open()
  elseif cmd == "reset" then run()
  elseif cmd == "go_back" or cmd == "shutdown" then exit()
  else note("extcmd:" .. tostr(cmd), "extcmd(\"" .. tostr(cmd) .. "\") is not available on Tiny9; only \"pause\", \"reset\", \"go_back\" and \"shutdown\" exist") end
end
local update60, draw60 = __update, __draw
function __update() if not stopped then update60() end end
function __draw() if not stopped then draw60() end end

-- menuitem: the program's lines in the system menu. core/sys.c shows up to 8 lines.
local items, current = {}, nil
function menuitem(index, label, cb)
  index = index == nil and current or index
  local slot, mask = floor(tonumber(index) or 0) & 255, floor(tonumber(index) or 0) >> 8 & 255
  if slot < 1 or slot > 8 then note("menuitem", "menuitem(i, label, f): i is 1..8") return end
  if label == nil then items[slot] = nil _menu_item(slot, nil, 0) return end
  local it = items[slot]
  if not it then
    if not cb then return end
    it = {mask = mask} items[slot] = it
  end
  it.cb = cb or it.cb
  if index ~= current then it.mask = mask end
  _menu_item(slot, tostr(label), it.mask)   -- Mask bits are the buttons that do not choose the line: bit i of 0xff00 = button i (0 left, 1 right, 4 O).
end
function __menu(slot, buttons)      -- Called by core/sys.c when the line is chosen. Buttons: 1 left, 2 right, 16 A (PICO-8 O).
  local it = items[slot]
  if not it then return false end
  current = slot
  local keep = it.cb(buttons)
  current = nil
  return keep == true
end
