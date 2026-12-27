-- Benchmark of raycaster wall columns: MODE "lua" draws them with rectfill, MODE "sheets" with sspr.
local seed = 5
local function rnd(n) seed = (seed * 25173 + 13849) & 0xFFFF return (seed >> 3) % n end
local TEX = {}
for t = 0, 7 do
  TEX[t] = {}
  for c = 0, 63 do TEX[t][c] = {} for r = 0, 63 do TEX[t][c][r] = (rnd(7) < 3 or r % 16 == 0 or c % 32 == 0) and 1 or 0 end end
end
local RUNS = {}
for t = 0, 7 do for c = 0, 63 do
  local runs, r = {}, 0
  while r < 64 do
    if TEX[t][c][r] == 1 then
      local r0 = r
      while r < 64 and TEX[t][c][r] == 1 do r = r + 1 end
      runs[#runs + 1] = r0 runs[#runs + 1] = r
    else r = r + 1 end
  end
  RUNS[t * 64 + c] = runs
end end
if MODE == "sheets" then
  sheet(1, 512, 64, 64, 64)
  for t = 0, 7 do for c = 0, 63 do for r = 0, 63 do sset(t * 64 + c, r, TEX[t][c][r] == 1 and 7 or 1) end end end
end
local f = 0
function init() end
function update() f = f + 1 end
function draw()
  cls(0)
  color(1)
  for x = 0, 199 do
    local h = 16 + (x * 7 + f * 5) % 200
    local top = 120 - h // 2
    local tex, tc = (x // 25) % 8, (x * 3 + f // 2) % 64
    if MODE == "lua" then
      local runs = RUNS[tex * 64 + tc]
      for k = 1, #runs, 2 do
        local y0, y1 = top + (runs[k] * h + 63) // 64, top + (runs[k + 1] * h + 63) // 64
        if y1 > y0 then rectfill(x * 2, y0, 2, y1 - y0) end
      end
    else
      sspr(tex * 64 + tc, 0, 1, 64, x * 2, top, 2, h)
    end
  end
end
