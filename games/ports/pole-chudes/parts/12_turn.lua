local PRIZE_TEXT = {                                       -- left panel lines of the prize and final screens: {text, y on the DOS screen}
  { "Вы выбрали ПРИЗ и мы Вас поздравляем!", 208 }, { "Фирма ИНТЕРМОДА и ПОЛЕ ЧУДЕС дарит Вам", 226 },
  { false, 244 }, { "За ПРИЗОМ обращайтесь по адресу:", 262 }, { "101000-Ц, Москва, проезд Серова, 11", 280 },
  { "На конверте сделайте пометку КОМПЬЮТЕРНЫЙ ПРИЗ", 298 } }
local AUTHOR = { "Автор Дима Башуров из Российского Федерального Ядерного Центра", "Телефон в Арзамасе-16 : (831-30) 5-92-73   E-mail: 0669 @ RFNC. NNOV. SU" }
local AUTHOR_Y = 210
local function prize_lines(first, prize)
  V.etext = {}
  for _, l in ipairs(first) do V.etext[#V.etext + 1] = { l[1] or (prize .. " компании PROCTER & GAMBLE!"), X(240), Y(l[2]) - 3 } end
  for i, s in ipairs(AUTHOR) do V.etext[#V.etext + 1] = { s, scene_w() // 2, AUTHOR_Y + (i - 1) * 9 } end
end
local function freeze()                                    -- After this call, draw() only runs the queued operations on the kept screen.
  V.keep, V.once, V.q = true, true, {}
  yield()
end
local function prize_ceremony()
  V.scr, V.pk, V.bub, V.pb = "prize", CP, nil, nil
  local i, j = 3, 100
  while true do
    yak_talk("ПРИЗ или", MONEY_VALUES[i + 1] .. " рублей?")
    if decision("Беру    Беру", "ПРИЗ   ДЕНЬГИ", "Приз!", "Деньги.") > 0 then
      yak_talk("Забирайте", "свои ДЕНЬГИ!")
      freeze()
      V.phase = "rain"
      repeat
        sound(rand(50), 10)
        local x, y = rand(400), rand(295)
        V.q[#V.q + 1] = function() put("rub", x, y) end
        j = j - 100
      until j == 0
      break
    elseif i == 0 then
      yak_talk("Забирайте", "свой ПРИЗ!")
      prize_lines(PRIZE_TEXT, PRIZES[rand(10) + 1])
      V.phase = "prize-text"
      break
    end
    j, i = j * 10, i - 1
  end
  waitkey(INF)
  V.keep, V.scr, V.etext = false, "stage", nil
  remove_player()
end
local function take_turn()                                 -- Returns "again" (same player), "next", "won" or "removed" (wrong word guess or prize taken).
  local p = PL[CP]
  if S.moves > 2 and p.human then box_game() end
  yak_talk(SEAT[CP + 1].cap, "Вращайте барабан!")
  V.phase = "turn"
  if p.human and decision("Скажу   Кручу", "СЛОВО  БАРАБАН", "Слово!", "Поехали!") == 0 then return tell_word() end
  yak_silent()
  local i = spin()
  local size = p.score
  if i == 14 then
    yak_talk("Все деньги сгорели!", "Увы! Переход хода..")
    p.score = 0; update_money(CP)
    return "next"
  elseif i == 4 or i == 10 then
    yak_talk("У вас 0 очков!", "Увы! Переход хода..")
    return "next"
  elseif i == 12 then
    yak_talk("Сектор ПЛЮС!", "Открой любую букву!")
    local n = pick_plus()
    return open_letter(LIDX[S.word[n]], n, size) and "again" or "next"
  elseif i == 0 or i == 2 then
    yak_talk("Деньги удваиваются!", "Назовите букву!")
    size = p.score << ((i >>> 1) + 1)
  elseif i == 6 then
    yak_talk("Сектор ПРИЗ!", "ПРИЗ или играем?")
    if decision("Беру   Буду", "ПРИЗ  ИГРАТЬ", "Приз!", "Играем!", (not p.human) and 1 or nil) == 0 then
      prize_ceremony()
      return "removed"
    end
    yak_talk("Если так, то", "назовите букву.")
  else
    size = p.score + SECTOR_VALUES[i]
    yak_talk("У вас " .. SECTOR_VALUES[i] .. " очков!", "Назовите букву!")
    V.phase = "sector"
  end
  return open_letter(pick_letter(), 0, size) and "again" or "next"
end
local function play_stage()                                -- Returns false when no players remain.
  CP, S.moves = 0, 0
  repeat
    local r = take_turn()
    if r == "won" then break end
    if r ~= "again" then
      waitkey(2000)
      yak_silent()
      S.moves = 0
      local start = CP
      while true do
        CP = (CP + 1) % 3
        if PL[CP].spr then break elseif CP == start then return false end
      end
    end
  until S.remaind == 0
  yak_talk(PLAYER_NAMES[CP + 1], "выиграл раунд!")
  waitkey(1000)
  S.winner = CP
  return true
end
