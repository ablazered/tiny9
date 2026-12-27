-- Page: timers and tweens. They count updates (not while the game is frozen or the menu is open).
local P = {title = "Timers and tween"}
local box, beat, k, late = {x = 0}, 0, 1, false
local names = {"linear", "outQuad", "outBack", "outBounce", "outElastic", "inOutSine"}
function P.enter()
-- >>
  every(15, function() beat = beat + 1 end)           -- repeating
-- <<
  box.x, late = 0, false
end
function P.draw(x, y, w, h, t)
-- >>
  if btnp(BTN_A) then
    k = k % #names + 1 box.x = 0
    tween(box, "x", w - 60, 45, names[k])             -- easings.net names
  end
  if btnp(BTN_B) then after(30, function() late = true end) end   -- once
  rectfill(x + box.x, y + 18, x + box.x + 20, y + 38, 7)
-- <<
  print("ease " .. names[k] .. "  beat " .. beat .. (late and "  after(30)" or ""), x, y, 7)
  legend(x, y + 50, "Ⓐ tween", "Ⓑ after(30)")
end
return P
