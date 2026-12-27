-- Solves deals and checks every solution against the rules. Arguments: FROM TO STEP [W...]
min, max = math.min, math.max
dofile("src/rules.lua") dofile("src/solver.lua")
local a, b, st = tonumber(arg[1]), tonumber(arg[2]), tonumber(arg[3])
arg[4] = arg[4] or "1" for i, w in ipairs({1, 1, 7, 3, 11, 7, 4}) do arg[3 + i] = arg[5] and arg[3 + i] or w end
if arg[4] then W_HOME, W_ORDER, W_BREAK, W_BLOCK, W_CELL, W_EMPTY, W_DEPTH = table.unpack((function() local t = {} for i = 4, 10 do t[#t + 1] = tonumber(arg[i]) end return t end)()) end
if arg[11] then SOLVE_MAX = tonumber(arg[11]) end
function auto_all(P) local n = 0 while true do local x, y = auto_from(P) if not x then return n end transfer(P, x, y, 1) n = n + 1 end end
local ns, ls, fail, none, cnt = {}, {}, {}, {}, 0
local todo = {} if os.getenv("DEALS") then for x in os.getenv("DEALS"):gmatch("%d+") do todo[#todo + 1] = tonumber(x) end else for d = a, b, st do todo[#todo + 1] = d end end
for _, d in ipairs(todo) do
  local P = deal_piles(d)
  cnt = cnt + 1
  solve_start(P)
  local r, n
  repeat n = solve_count() r = solve_step(1) until r ~= nil
  if r == false then none[#none + 1] = d .. "(" .. n .. ")" elseif r == "?" then fail[#fail + 1] = d
  else
    ns[#ns + 1] = n ls[#ls + 1] = #r
    for i, m in ipairs(r) do
      local x, y, k = (m >> 8) + 1, (m >> 4 & 15) + 1, m & 15
      local f = fits(P, x, y)
      if not (f == k or f > k and y > 8 and #P[y] == 0) then print("BAD", d, i, x, y, k, f) os.exit(1) end
      transfer(P, x, y, k) auto_all(P)
    end
    if #P[5] + #P[6] + #P[7] + #P[8] ~= 52 then print("NOT WON", d) os.exit(1) end
  end
end
table.sort(ns) table.sort(ls)
local function q(t, p) return t[max(1, math.ceil(#t * p))] or 0 end
local s, l = 0, 0 for i = 1, #ns do s = s + ns[i] l = l + ls[i] end
print(string.format("deals %d solved %d gaveup %d none %d | positions avg %.0f med %d p90 %d p99 %d | moves avg %.1f p90 %d", cnt, #ns, #fail, #none, s / max(1, #ns), q(ns, .5), q(ns, .9), q(ns, .99), l / max(1, #ls), q(ls, .9)))
if #none > 0 then print("none:", table.concat(none, " ")) end
if #fail > 0 and #fail < 200 then print("gave up:", table.concat(fail, " ")) end
