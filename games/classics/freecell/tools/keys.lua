-- Argument DEAL: the button presses that play the solver's solution of the deal, one letter per press (l r u d a).
dofile("tools/stub.lua") dofile("main.lua") layout()
P, hist, autos = deal_piles(tonumber(arg[1])), {}, {}
local r
for _, w in ipairs(WEIGHTS) do
  W_HOME, W_ORDER, W_BREAK, W_BLOCK, W_CELL, W_EMPTY, W_DEPTH = table.unpack(w)
  if not r or r == "?" then solve_start(P) repeat r = solve_step(100) until r ~= nil end
end
local function path(s, next, ok)
  local q, seen, i = {{s, ""}}, {[s] = true}, 1
  while q[i] do
    local c, w = q[i][1], q[i][2]
    if ok(c) then return w end
    for d = 0, 3 do local t = next(c, d) if not seen[t] then seen[t] = true q[#q + 1] = {t, w .. sub("lrud", d + 1, d + 1)} end end
    i = i + 1
  end
end
cur = 9
local out = {}
for _, m in ipairs(r) do
  local a, b, k = (m >> 8) + 1, (m >> 4 & 15) + 1, m & 15
  local to, best = places(a)
  local h = {a = a, to = to, i = best}
  local w = path(cur, step, function(c) return c == a end) .. "a" .. path(best * 32 + to[best].k, function(s, d) h.i = s // 32 h.to[h.i].k = s % 32 local i, q = step_held(h, d) return i * 32 + (q or h.to[i].most) end,
    function(s) return to[s // 32].b == b and s % 32 == k end) .. "a"
  out[#out + 1] = w
  apply(m)
  cur = a
  if #P[a] == 0 then cur = b end
  if #P[cur] == 0 or cur > 4 and cur < 9 then cur = near(cur, cur > 8) or near(cur, true) or near(cur, false) or 9 end
end
io.write(table.concat(out, " "), "\n")
