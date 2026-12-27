-- Engine functions for running the rules and the cursor in host Lua
min, max, abs, flr = math.min, math.max, math.abs, math.floor
function mid(a, b, c) return max(min(a, b), min(max(a, b), c)) end
function add(t, v) t[#t + 1] = v return v end
function deli(t, i) return table.remove(t, i) end
function all(t) local i = 0 return function() i = i + 1 return t[i] end end
function ord(s, i) return string.byte(s, i or 1) end
sub = string.sub
function tostr(v) return tostring(v) end
tonum = tonumber
function rndi(n) return math.random(0, n - 1) end
function srand(n) math.randomseed(n) end
function width() return 400 end function height() return 240 end
function sprite(r) return {w = #r[1], h = #r} end
SV = {} function dget(i) return SV[i] or 0 end function dset(i, v) SV[i] = v end
function nop() end
sfx, snd, print, rect, rectfill, spr, music, jingle, emit = nop, nop, print, nop, nop, nop, nop, nop, nop
BTN_LEFT, BTN_RIGHT, BTN_UP, BTN_DOWN, BTN_A, BTN_B, BTN_X, BTN_Y, BTN_START = 0, 1, 2, 3, 4, 5, 6, 7, 8
function bfs(s, next, ok)
  local q, seen, i = {{s, 0}}, {[s] = true}, 1
  while q[i] do
    local c, n = q[i][1], q[i][2]
    if ok(c) then return n end
    for d = 0, 3 do local t = next(c, d) if t and not seen[t] then seen[t] = true q[#q + 1] = {t, n + 1} end end
    i = i + 1
  end
end
