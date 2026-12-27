-- Page: juice, built in: shake, flash, particles, popup, transitions.
local P = {title = "fx: shake, particles, popup"}
function P.draw(x, y, w, h, t)
-- >>
  if btnp(BTN_A) then shake(4, 12) popup("+100", x + 60, y + 30) end
  if btnp(BTN_B) then emit("explosion", x + 200, y + 40) end
  if btnp(BTN_X) then transition("iris", 24) end
  if btnp(BTN_Y) then flash(5) emit("confetti", x + 120, y, 40) end
  if t % 5 == 0 then emit("trail", x + t * 3 % 300, y + 70, 1) end
-- <<
  legend(x, y + 4, "Ⓐ shake", "Ⓑ explosion", "Ⓧ iris", "Ⓨ confetti")
  legend(x, y + 16, "also freeze", "weather", "tween", "title", "gameover")
end
return P
