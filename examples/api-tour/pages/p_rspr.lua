-- Page: rotation and scale of a sprite.
local arrow = sprite{"....#....", "...###...", "..#####..", ".#######.", "....#....", "....#....", "....#....", "....#...."}
local P = {title = "rspr: rotate and scale"}
function P.draw(x, y, w, h, t)
-- >>
  local a = t / 120                      -- turns: 1 = a full circle
  rspr(arrow, x + 20, y + 30, a, 1)      -- x, y: the center
  rspr(arrow, x + 80, y + 30, a, 3)
  rspr(arrow, x + 150, y + 30, 0.25, 1 + sin(a) * 1.5)
  rspr(arrow, x + 220, y + 30, -a, {2, 3})   -- {sx, sy}; < 0 mirrors
  local ang = atan2(300 - x - 20, 60 - y - 30)   -- facing a point
-- <<
  print("atan2: " .. flr(ang * 360) .. " deg", x + 280, y + 24, 7)
end
return P
