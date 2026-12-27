-- Page: algorithms in C: one call instead of a loop. A grid is an array: cell (cx, cy) is g[cy * GW + cx].
local P = {title = "Algorithms: astar, raycast"}
local GW, GH, C = 20, 8, 8
local g = array(GW * GH, "u8")
for wx = 4, 14, 5 do for cy = 0, GH - 1 do if cy ~= wx * 3 % GH then g[cy * GW + wx] = 1 end end end
local goal, goals = 1, {{19, 7}, {19, 0}, {10, 3}, {2, 7}}
local function drawgrid(ox, oy)
  rect(ox - 1, oy - 1, ox + GW * C, oy + GH * C, 7)
  for cy = 0, GH - 1 do for cx = 0, GW - 1 do
    if g[cy * GW + cx] ~= 0 then rectfill(ox + cx * C, oy + cy * C, ox + cx * C + 6, oy + cy * C + 6, 7) end
  end end
end
function P.draw(x, y, w, h, t)
  drawgrid(x, y) drawgrid(x + 175, y)
-- >>
  if btnp(BTN_A) then goal = goal % #goals + 1 end
  local gx, gy = goals[goal][1], goals[goal][2]
  for p in all(astar(g, GW, 0, 0, gx, gy, true)) do   -- {x, y} cells
    circfill(x + p[1] * C + 3, y + p[2] * C + 3, 1, 7)
  end
  local a = sin(t / 400) * 0.1                 -- a ray from (1.5, 3.5)
  local d = raycast(g, GW, 1.5, 3.5, cos(a), sin(a), 30) or 30
  local ex, ey = 1.5 + cos(a) * d, 3.5 + sin(a) * d
  line(x + 187, y + 28, x + 175 + ex * C, y + ey * C, 7)
-- <<
  legend(x, y + 70, "Ⓐ goal", "also flood", "distmap", "fov", "overlaps", "life")
end
return P
