local function box_game()
  local p, Sd = PL[CP], SEAT[CP + 1]
  local tx, ty = Sd.bx, Sd.by
  local clipbox = { tx - 32, ty - 60, 104, 60 }
  yak_talk("За 3 буквы ПРЕМИЯ!", "Внесите шкатулки!")
  V.phase = "box-rise"
  V.bx = { items = {}, clip = clipbox }
  local jy = ty + 60
  for i = 30, 0, -1 do
    sound(1000 - i * 20, 10)
    V.bx.items = { { "box_open", tx - 32, jy - 46 }, { "box_open", tx + 24, jy - 46 }, { "box_money", tx + 26, jy - 60 } }
    jy = jy - 2
    delay(i)
  end
  V.bx.clip = nil
  waitkey(5000)
  V.bx.items = {}
  sound(1000, 10); V.bx.items[1] = { "box_closed", tx - 32, ty - 41 }
  sound(100, 10); V.bx.items[2] = { "box_closed", tx + 24, ty - 41 }
  sound(500, 10)
  waitkey(2000)
  V.phase = "box-closed"
  local k = rand(20) + 10                                  -- The parity of the swap count k decides which box holds the money.
  for i = k, 0, -1 do
    sound(rand(100) + 50, 10); delay(50)
    if i & 1 == 0 then V.bx.items = { { "box_closed", tx - 32, ty - 41 }, { "box_closed", tx + 24, ty - 41 } }
    else V.bx.items = { { "box_closed", tx - 6, ty - 36 }, { "box_closed", tx + 4, ty - 46 } } end
  end
  yak_silent(); yak_talk("Где деньги?", "Выбирайте!")
  local j = decision("", "", "Левая", "Правая")
  yak_silent()
  k = k & 1
  V.bx.items = { { "box_open", tx - 32, ty - 46 }, { "box_open", tx + 24, ty - 46 }, { "box_money", tx - 30 + 56 * k, ty - 60 } }
  if j == k then
    yak_talk("Браво!!!", "Вы отгадали!")
    p.score = p.score + 100
  else yak_talk("Увы! Эта", "шкатулка пуста!") end
  V.phase = "box-result"
  waitkey(INF)
  yak_silent()
  V.bx = nil
  update_money(CP)
  S.moves = 0
end
local function spin()
  local i, j = (rand(10) + 5) << 1, 10
  V.phase = "spin"
  repeat
    S.sector = (S.sector + 1) & 31
    V.wheel = S.sector
    sound(i * 10 + 55, 10)
    delay(j)
    j, i = j + 3, i - 1
  until i == 0
  local segs = {}
  for n = 1, 30 do pw(segs, 1000 - n * 30, n // 5 + n // 3) end
  playsegs(segs)
  return S.sector >>> 1
end
