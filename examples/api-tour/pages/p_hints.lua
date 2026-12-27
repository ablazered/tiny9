-- Page: the strip under the screen. The tour calls hints{} every frame with its own labels and P.hints.
local P = {title = "Hints strip"}
local sets, k = {{A = "place", B = "delete"}, {A = "run", B = "jump", X = "fire"}, {A = "talk", lr = "choose"}, {}}, 1
function P.draw(x, y, w, h, t)
-- >>
  if btnp(BTN_A) then k = k % #sets + 1 end
  P.hints = sets[k]                      -- the tour passes it to hints{}
  P.pin = btn(BTN_B)                     -- hold B: labels stay on
  button_icon(BTN_A, x, y + 40, 7)       -- the console's button icon
-- <<
  print("hints{A = \"run\", B = \"jump\"}", x, y + 4, 7)
  legend(x, y + 16, "Ⓐ labels", "hold Ⓑ: pin")
  print(" the console button icon", x + 12, y + 40, 7)
end
return P
