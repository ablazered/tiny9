-- Page: drawmode and dither.
local P = {title = "drawmode and dither"}
function P.draw(x, y, w, h, t)
-- >>
  rectfill(x, y, x + 140, y + 30, 7)
  drawmode("xor")                                  -- shows on any ground
  circfill(x + 70 + sin(t / 90) * 55, y + 15, 12, 7)
  drawmode("paper") print("punched", x + 4, y + 4, 7)
  drawmode()
  for i = 0, 8 do
    local u = x + 20 * i
    dither(i / 8) rectfill(u, y + 40, u + 18, y + 56, 7)
  end
  dither(0.5)
  circfill(x + 250, y + 30, 28, 7)
  dither()
-- <<
  print("invert() swaps ink and paper", x + 190, y + 66, 7)
end
return P
