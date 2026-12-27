local ship = sprite{"o..#....", "o...##..", "o.######", "o..#####", "o..#####", "o.######", "o...##..", "o..#...."}
local TXT = "The quick brown fox jumps over the lazy dog and says Привет, мир!"
function _init()
  cls(0)
  tri(8, 40, 38, 40, 23, 10, 7) trifill(48, 40, 78, 40, 63, 10, 7)
  polyfill({100, 10, 108, 28, 128, 28, 112, 38, 118, 56, 100, 44, 82, 56, 88, 38, 72, 28, 92, 28}, 7)
  poly({150, 10, 158, 28, 178, 28, 162, 38, 168, 56, 150, 44, 132, 56, 138, 38, 122, 28, 142, 28}, false, 7)
  trifill(190, 40, 220, 40, 205, 10, 3) fillp(0x5a5a) trifill(230, 40, 260, 40, 245, 10, 7) fillp()
  for i = 0, 7 do rspr(ship, 20 + i * 28, 80, i / 8) end
  rspr(ship, 270, 80, 0, 3) rspr(ship, 310, 80, 0.25, {2, 1}) rspr(ship, 350, 80, 0, {-2, 2})
  fillp(0x5a5a) rectfill(10, 106, 70, 130, 7) fillp() drawmode("xor") rectfill(20, 112, 60, 124, 7) drawmode()
  rectfill(80, 106, 140, 130, 7) drawmode("paper") circfill(110, 118, 8, 7) drawmode()
  for i = 0, 8 do dither(i / 8) rectfill(150 + i * 12, 106, 160 + i * 12, 130, 7) end dither()
  text_outline("OUTLINE", 262, 112, 7) rectfill(258, 124, 330, 130, 7) text_outline("on ink", 270, 123, 7)
  rect(8, 140, 128, 190, 7) textbox(TXT, 10, 142, 116, "left", 7)
  rect(138, 140, 258, 190, 7) textbox(TXT, 140, 142, 116, "center", 7)
  rect(268, 140, 388, 190, 7) textbox(TXT, 270, 142, 116, "right", 7)
  textstep(5) print("textstep(5): 80 columns of the small font fit in 400 pixels, more or less", 8, 196, 7) textstep()
  sheet(1, 32, 32, 16, 16) target(1) cls(0) circfill(16, 16, 12, 7) circfill(16, 16, 6, 0) line(0, 0, 31, 31, 7) target()
  sheet(2, 120, 56, 8, 8) sheet(0) grab(2, 0, 0, 8, 10, 120, 56)
  sheet(1) for i = 0, 4 do sspr(0, 0, 32, 32, 280 + i * 20, 206, 16 + i * 2, 16 + i * 2) end
  sheet(2) sspr(0, 0, 120, 56, 8, 208, 60, 28) sspr(0, 0, 120, 56, 80, 208, 60, 28, true)
  sheet(0)
end
function _update() end
function _draw() end
