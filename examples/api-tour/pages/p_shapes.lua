-- Page: shapes and patterns.
local P = {title = "Shapes and patterns"}
function P.draw(x, y, w, h, t)
-- >>
  rect(x, y, x + 30, y + 20, 7)
  rectfill(x + 36, y, x + 66, y + 20, 7)
  circ(x + 90, y + 10, 10, 7)  circfill(x + 118, y + 10, 10, 7)
  oval(x + 135, y, x + 175, y + 20, 7)
  rrect(x + 182, y, 40, 20, 6, 7)
  trifill(x + 230, y + 20, x + 245, y, x + 260, y + 20, 7)
  polyfill({x + 270, y + 20, x + 285, y, x + 300, y + 20}, 7)
  for i = 0, 15 do                          -- color = ink density
    rectfill(x + 12 * i, y + 30, x + 12 * i + 10, y + 44, i)
  end
  fillp(0xA5A5) rectfill(x, y + 52, x + 60, y + 70, 7)
  fillp(0x0F0F) circfill(x + 100, y + 62, 12, 7) fillp()
-- <<
  print("pset, pget, line, tri, poly, fillp", x + 140, y + 56, 7)
end
return P
