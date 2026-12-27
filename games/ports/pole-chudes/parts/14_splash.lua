local function qd(fn) V.q[#V.q + 1] = fn end
local function qk(fn) qd(fn); V.all[#V.all + 1] = fn end      -- V.all keeps the operations of the finished picture for a replay when the player turns real colors on or off.
local TITLE = " КАПИТАЛШОУ "
local HELP = { "СПРАВКА: Для перемещения своей руки используйте крестовину.", "Ввод - кнопка A (как ПРОБЕЛ), START - Enter." }
local function show_players()
  qd(function()
    pfill(0, 217, 400, 11, nil, 0)
    ctxt("Игроков: " .. NH .. "   (влево/вправо меняют)   A - начать игру", 200, 218, 0)
  end)
end
local function splash(quick)
  V.scr, V.slide, V.etext, V.bub, V.pb = "splash", nil, nil, nil, nil
  freeze(); V.all = {}
  local function step(ms) if not quick then delay(ms) end end
  local function wk(ms) if not quick then waitkey(ms) end end
  qk(function() pfill(0, 0, 400, 228, nil, 0) end)
  local function field() fill(20, 25, 600, 321, 8, 7) end
  if quick then qk(field) end
  for i = 0, quick and -1 or 160 do qd(function() fill(20 + i, 345 - i, 600 - 2 * i, 1, 8, 7) end); if i % 4 == 0 then step(40) end end
  wk(2000)
  for i = 0, quick and -1 or 160 do
    qd(function()
      fill(180 - i, 185 - i, 280 + 2 * i, 1, 8, 7)
      for d = 0, 1 do
        fill(180 - i - d, 185 - i, 1, 1 + 2 * i, 8, 7); fill(459 + i + d, 185 - i, 1, 1 + 2 * i, 8, 7)
      end
    end)
    if i % 4 == 0 then step(40) end
  end
  if not quick then V.all[#V.all + 1] = field end
  local function rows(j) for r = 0, 8 do fill(j, 25 + 40 * r, 10, 3, nil, 4) end end
  local function columns(yy) for c = 0, 12 do fill(19 + 50 * c, yy, 3, 8, nil, 4) end end
  for j = 20, 610, 10 do qd(function() rows(j) end); step(10) end
  for yy = 25, 337, 8 do qd(function() columns(yy) end); step(10) end
  V.all[#V.all + 1] = function() for j = 20, 610, 10 do rows(j) end for yy = 25, 337, 8 do columns(yy) end end
  V.phase = "splash-grid"
  wk(2500)
  qk(function() put("logo_pole", 90, 60); put("logo_chudes", 280, 60) end)
  V.phase = "splash-logo"
  wk(2500)
  V.phase = "splash-title"
  local x, f = -15, 0
  for i = 1, 12 do
    local ch = TITLE:sub(i == 1 and 1 or (i - 1) * 2, i == 1 and 1 or (i - 1) * 2 + 1)
    x = x + 50 + (i == 9 and 15 or 0)
    f = f + 100
    local cx = X(x)
    if i > 1 and i < 12 then qk(function()
      for d = 0, 8 do txt(ch, cx + d % 3 - 1, Y(238) + d // 3 - 1) end
      txt(ch, cx, Y(238), 0)
    end) end
    if not quick then sound(f, 10); delay(250) end
  end
  qk(function()
    ctxt("Сделал Дима Башуров из Арзамаса-16 (E-Mail: 0669@RFNC.NNOV.SU )", 200, 1, 0)
    ctxt("Телефон в Арзамасе-16: (83130) 5-92-73", 200, 9, 0)
    for i, ch in ipairs(letters_of("Посвящается друзьям")) do otxt(ch, X(80) + (i - 1) * 16, Y(27) + 5) end
    pfill(0, Y(300), 400, 228 - Y(300), nil, 0)
    for i, l in ipairs(HELP) do ctxt(l, 200, Y(300) + (i - 1) * 10 + 1, 0) end
  end)
  show_players()
  V.all[#V.all + 1] = show_players
  V.phase = "splash-help"
  while not KEY and not ENT do
    if btnp(LEFT, -1) then NH = (NH + 2) % 3; show_players() elseif btnp(RIGHT, -1) then NH = (NH + 1) % 3; show_players() end
    yield()
  end
  KEY, ENT, V.keep, V.all = false, false, false, nil
end
