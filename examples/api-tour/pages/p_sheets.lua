-- Page: sheets and maps (PICO-8 names): a sheet is a 1-bit picture of tiles, a map is a grid of tile numbers.
local P = {title = "Sheets and maps"}
function P.enter()
-- >>
  for i = 0, 7 do
    sset(8 + i, i, 7) sset(15 - i, i, 7)             -- tile 1: a cross
    sset(16 + i, 0, 7) sset(16 + i, 7, 7)            -- tile 2: a box
    sset(16, i, 7) sset(23, i, 7)
  end
  for c = 0, 24 do mset(c, 0, 1 + c % 2) end
-- <<
end
function P.draw(x, y, w, h, t)
-- >>
  map(0, 0, x, y, 25, 1)                             -- 25 cells
  spr(1, x, y + 24, 2, 1)                            -- tiles 1 and 2
  sspr(8, 0, 16, 8, x + 30, y + 24, 60 + sin(t / 60) * 9, 32)
  camera(-t % 50, 0)                                 -- a scrolled map
  map(0, 0, x + 120, y + 30, 6, 1)
  camera()
-- <<
  print("also fget, mget, sget, sheetop, mapmove", x, y + 66, 7)
end
return P
