-- Page: sound effects, by name or from numbers.
local P = {title = "sfx: names and numbers"}
local k = 0
local names = {"coin", "pickup", "jump", "hit", "hurt", "explosion", "laser", "shoot", "powerup", "blip", "select"}
function P.draw(x, y, w, h, t)
-- >>
  if btnp(BTN_A) then
    k = k % #names + 1
    sfx(names[k])                                   -- a preset by name
  end
  if btnp(BTN_B) then
    sfx{wave = "saw", freq = 800, slide = -600, ms = 300}
  end
  if btnp(BTN_X) then sfx{wave = "tri", freq = 220 + t % 8 * 60} end
-- <<
  legend(x, y, "Ⓐ preset", "Ⓑ saw sweep", "Ⓧ triangle")
  for i, n in ipairs(names) do
    print((i == k and ">" or " ") .. n, x + (i - 1) % 4 * 90, y + 16 + (i - 1) // 4 * 12, 7)
  end
end
return P
