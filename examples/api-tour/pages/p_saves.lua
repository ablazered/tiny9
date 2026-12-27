-- Page: saves. 64 numbers per game, kept on the device under the game's id.
dset(0, dget(0) + 1)                                  -- slot 0: how many times the tour was started
local P = {title = "Saves: dget, dset"}
function P.draw(x, y, w, h, t)
-- >>
  if btnp(BTN_A) then dset(1, dget(1) + 1) sfx("coin") end
  if btnp(BTN_B) then dset(1, 0) end                  -- write on change only
  print("slot 0, tour starts: " .. dget(0), x, y, 7)
  print("slot 1, Ⓐ adds, Ⓑ clears: " .. dget(1), x, y + 14, 7)
-- <<
  print("numbers stay: close, reopen", x, y + 30, 7)
  legend(x, y + 44, "also save_get", "save_put", "serialize")
end
return P
