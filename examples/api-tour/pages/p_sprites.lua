-- Page: sprites from text. Both marked blocks are printed, in file order.
-- >>
local ship = sprite{"....#....", "...###...", "..#####..",
                    ".#######.", "####.####", "#..###..#",
                    "...#.#...", "..#...#.."}
-- <<
local P = {title = "Sprites from text"}
function P.draw(x, y, w, h, t)
-- >>
  spr(ship, x, y)                          -- ink only
  spr(ship, x + 24, y, true)               -- flip x
  spr(ship, x + 48, y, false, true)        -- flip y
  fillp(0xA5A5) rectfill(x + 90, y, x + 200, y + 30, 7) fillp()
  spr(ship, x + 100, y + 10)
  sprite_outline(true)
  spr(ship, x + 150, y + 10)
  sprite_outline(false)
-- <<
  print(ship.w .. "x" .. ship.h .. " px; the ring is sprite_outline", x + 90, y + 40, 7)
end
return P
