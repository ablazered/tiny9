-- name: Smallest Lua game
-- id: smallest-lua-game
-- how: Catch the falling dots
-- controls: left/right=move
x, score, d = 200, 0, {x = 100, y = 0}
function _update()
  x = mid(12, x + (btn(1) and 4 or 0) - (btn(0) and 4 or 0), SCREEN_W - 12)
  d.y += 3
  if d.y > SCREEN_H - 16 then
    if abs(d.x - x) < 16 then score += 1 sfx("coin") end
    d = {x = rnd(SCREEN_W), y = 0}
  end
end
function _draw()
  cls(0) circfill(d.x, d.y, 6, 7) rectfill(x - 12, SCREEN_H - 16, x + 12, SCREEN_H - 8, 7)
  print("score " .. score, 4, 4, 7)
end
