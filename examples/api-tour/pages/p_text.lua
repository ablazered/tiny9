-- Page: text and fonts. The lines between "-- >>" and "-- <<" are printed under the demo: the demo runs them.
local P = {title = "Text and fonts"}
function P.draw(x, y, w, h, t)
-- >>
  font(0) print("font 0: é Русский Ελληνικά", x, y, 7)
  font(1) print("font 1: 6x12", x, y + 12, 7)
  font(2) print("font 2: 8x16", x, y + 26, 7)
  font(0) print("你好，世界！ こんにちは", x, y + 44, 7)
  text_scaled("BIG", x + 270, y + 12, 3, 7)
  text_outline("outline", x + 270, y + 44)
  textbox("textbox breaks at spaces", x, y + 60, 120, "left", 7)
  print("ⒶⒷⓍⓎ★♥▲▼", x + 270, y + 62, 7)
-- <<
end
return P
