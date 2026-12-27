local TOP = {}                                             -- 8 records {name, score}, kept in the save, 32 bytes each
local function top_load()
  for i = 1, 8 do
    local s = save_get((i - 1) * 32, 32)
    local nm, sc = "", nil
    if s and #s == 32 then nm, sc = s:sub(1, 22):gsub(" +$", ""), tonumber(s:sub(23)) end
    TOP[i] = (nm ~= "" and sc) and { nm, sc } or { TOP0[i][1], TOP0[i][2] }
  end
end
local function top_save()
  for i = 1, 8 do save_put((i - 1) * 32, string.format("%-22s%-10d", TOP[i][1], TOP[i][2])) end
end
local AD_LINES = { "Компьютерная игра", "продается по адресу", "101000-Ц, МОСКВА,", "проезд Серова, 11.", "25 самых первых", "покупателей будут",
  "приглашены со", "своими семьями", "на съемки телеигры", "ПОЛЕ ЧУДЕС!" }
local function slide_in(y0, clipb, fn, k0, half)
  V.slide = { y = y0, clip = clipb, fn = fn }
  local k = k0
  for i = 79, 0, -1 do
    V.slide.y = y0 - 2 * (79 - i)
    sound(k, 10)
    k = k + 20
    delay(half and i >>> 1 or i)
  end
end
local function adware()
  if S.stage >= 7 then return end
  yak_silent(); yak_talk("РЕКЛАМНАЯ", "ПАУЗА!")
  waitkey(INF)
  yak_silent()
  slide_in(331, 333, function(y)
    local top = Y(y) - (331 - y) * 26 // 158               -- The panel grows by 26 rows while rising, to fit the text in the 6x10 font.
    local logo = SP.adware
    pfill(293, top, 107, 228 - top, nil, 1)
    color(0); blit(logo.b, logo.w, logo.h, 346 - logo.w // 2, top + 11, 0)
    if TT then cblit(logo, 346 - logo.w // 2, top + 11) end
    for i, l in ipairs(AD_LINES) do
      if text_width(l) > 105 then textstep(5) end
      txt(l, 346 - text_width(l) // 2, i == 1 and top + 2 or top + 43 + (i - 2) * 9, 0)
      textstep()
    end
    color(7)
  end, 120, true)
  V.phase = "adware"
  waitkey(INF)
  V.slide, V.phase = nil, "after-ad"
end
local function top_panel(inserted)
  return function(y)
    local x0, y0 = scene_w() - 114, Y(y)
    pfill(x0, y0, 114, 98, nil, 0)
    ctxt("8 лучших игроков,", x0 + 57, y0, 0); ctxt("выигравших ФИНАЛ!", x0 + 57, y0 + 9, 0)
    for i = 1, 8 do
      local ry, c = y0 + 8 + i * 10, i == inserted and 1 or 0
      local sc = TOP[i][2] .. "$"
      if c == 1 then pfill(x0 + 1, ry - 1, 112, 10, -1) end
      txt((i - 1) .. " " .. TOP[i][1], x0 + 4, ry, c); txt(sc, x0 + 110 - text_width(sc), ry, c)
    end
  end
end
local function endgame()
  local p = PL[CP]
  if S.winner < 3 then
    V.scr, V.pk, V.bub, V.pb = "end", CP, nil, nil
    V.etext = { { "Товарищ " .. p.name .. "!", X(240), Y(190) - 3 }, { "Вы выиграли в ФИНАЛЕ и набрали " .. p.score .. " очков!", X(240), Y(208) - 3 },
      { "Торговый дом ТУСАР и ПОЛЕ ЧУДЕС дарит Вам", X(240), Y(226) - 3 },
      { PRIZES[rand(10) + 1] .. " компании PROCTER & GAMBLE!", X(240), Y(244) - 3 } }
    for i = 4, 6 do local l = PRIZE_TEXT[i]; V.etext[#V.etext + 1] = { l[1], X(240), Y(l[2]) - 3 } end
    for i, s in ipairs(AUTHOR) do V.etext[#V.etext + 1] = { s, scene_w() // 2, AUTHOR_Y + (i - 1) * 9 } end
    yak_talk("Поздравляю! Вы", "выиграли финал!")
    V.phase = "end"
    waitkey(INF)
    yak_silent()
  end
  local ins = 0
  for n = 1, 8 do
    if TOP[n][2] < p.score then
      table.insert(TOP, n, { p.name, p.score })
      TOP[9] = nil
      ins = n
      break
    end
  end
  top_save()
  slide_in(323, 325, top_panel(ins), 20, false)
  V.phase = "top8"
  waitkey(INF)
  V.slide, V.etext = nil, nil
end
