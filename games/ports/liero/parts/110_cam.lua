do
-- Cam.x and Cam.y are the top-left corner of the view in level pixels. The camera follows OpenLiero (Viewport::process), with a single view on the human worm instead of its 158x158 split-screen view for every worm.
Cam.x, Cam.y = 0, 0

local function fit(v, size, view) if view >= size then return -((view - size) // 2) end return clamp(v, 0, size - view) end
function Cam.fit_x(x) return fit(x, LW, VW) end
function Cam.fit_y(y) return fit(y, LH, VH) end
local function limit(x, y) return fit(x, LW, VW), fit(y, LH, VH) end

function Cam.center(cx, cy) Cam.x, Cam.y = limit(cx - VW // 2, cy - VH // 2) end

function Cam.scroll(cx, cy, speed)
  local tx, ty = limit(cx - VW // 2, cy - VH // 2)
  Cam.x = Cam.x + clamp(tx - Cam.x, -speed, speed)
  Cam.y = Cam.y + clamp(ty - Cam.y, -speed, speed)
end

function Cam.sees(x, y) return x > Cam.x and x < Cam.x + VW and y > Cam.y and y < Cam.y + VH end

function Cam.process(w)
  if w.killed <= 0 then
    if w.vis then
      if w.steer_n > 0 then Cam.center(w.steer_x // w.steer_n, w.steer_y // w.steer_n) else Cam.center(ftoi(w.x), ftoi(w.y)) end
    else Cam.scroll(ftoi(w.x), ftoi(w.y), 4) end
  elseif w.hp <= 0 then Cam.center(ftoi(w.x), ftoi(w.y)) end
end
end
