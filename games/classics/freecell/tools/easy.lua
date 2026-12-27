-- Arguments FROM TO. Finds easy deals: the solution needs a short search, few moves and few free cells.
dofile("tools/stub.lua") dofile("main.lua")
local res = {}
for no = tonumber(arg[1]), tonumber(arg[2]) do
  P, hist, autos = deal_piles(no), {}, {}
  W_HOME, W_ORDER, W_BREAK, W_BLOCK, W_CELL, W_EMPTY, W_DEPTH = table.unpack(WEIGHTS[1])
  solve_start(P)
  local r, n repeat n = solve_count() r = solve_step(1) until r ~= nil or n > 70
  if r and r ~= "?" then
    local full, first = 0, 99
    for i, m in ipairs(r) do
      apply(m)
      local c = 0 for p = 1, 4 do c = c + #P[p] end
      full = max(full, c)
      if first == 99 and #P[5] + #P[6] + #P[7] + #P[8] > 1 then first = i end
    end
    res[#res + 1] = {no, n, #r, full, first, n + 3 * #r + 25 * full + 4 * first}
  end
end
table.sort(res, function(a, b) return a[6] < b[6] end)
for i = 1, 8 do local x = res[i] io.write(string.format("deal %d: positions %d, moves %d, cells %d, second card home at move %d\n", x[1], x[2], x[3], x[4], x[5])) end
