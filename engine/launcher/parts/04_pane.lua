-- The first sentence of a group text is its summary in the single-column layout.
local function add_desc()
  local file, wifi, sound = sys_add_can(ADD_FILE) == 1, sys_add_can(ADD_WIFI) == 1, sys_add_can(ADD_SOUND) == 1
  if not (file or wifi or sound) then return tr("Игры на эту приставку записывают с компьютера.") end
  local how = file and (sound and tr("Выбери файл игры или прими её звуком.") or tr("Выбери файл игры."))
    or wifi and (sound and tr("Отправь игру по Wi-Fi с телефона или компьютера или прими её звуком.") or tr("Отправь игру по Wi-Fi с телефона или компьютера."))
    or tr("Прими игру звуком.")
  return how .. " " .. tr("Игру на Lua можно попросить у ИИ.")
end
local function group_desc(s)
  local k = s.key
  if k == "recent" then return tr("Игры, в которые ты играл последними, новые сверху.")
  elseif k == "own" then return tr("Игры, которые ты добавил сам. Файл открывается в эмуляторе своего типа.")
  elseif k == "featured" then return tr("Большие игры для Tiny9: переделки известных игр и оригиналы.")
  elseif k == "add" then return add_desc()
  elseif k == "s/DOS" then return tr("Старые игры для PC времён DOS, перенесённые на Tiny9.")
  elseif k == "s/Examples" then return tr("Примеры программ Tiny9 с исходниками: игра на Lua, программа на C и обзор движка.")
  elseif k == "s/Classics" then return tr("Короткие игры, которые знают все: карты, доски и головоломки.")
  elseif k == "s/Arduboy" then return tr("Игры для Arduboy, консоли с экраном 128x64.")
  elseif k == "p/chip8" then return tr("Крошечные игры для CHIP-8, виртуальной машины 1970-х годов.")
  elseif k == "p/zxspectrum" then return tr("Игры для ZX Spectrum, домашнего компьютера 1982 года.")
  elseif k == "p/gameboy" then return tr("Игры для карманной консоли Game Boy 1989 года.")
  elseif k == "s/Playdate" then return tr("Игры для Playdate, консоли с рукояткой.")
  elseif k == "p/music" then return tr("Музыка из модулей: MOD, XM и S3M.")
  elseif k == "p/nes" then return tr("Игры для NES (Famicom), консоли 1983 года.")
  elseif k == "p/ngp" then return tr("Игры для Neo Geo Pocket, карманной консоли 1998 года.")
  elseif k == "p/megadrive" then return tr("Игры для Mega Drive (Genesis), консоли 1988 года.")
  elseif k == "p/sega" then return tr("Игры для Master System, Game Gear и SG-1000, консолей Sega.")
  end
  return ""
end

local function pane_group(s, x, w)
  local y = 4
  spr(group_icon(s), x + (16 - group_icon(s).w) // 2, y + (16 - group_icon(s).h) // 2)
  font(2)
  print(ellipsize(s.name, w - 21), x + 21, y)
  font(0)
  y = y + 20
  if s.key ~= "add" then print((s.key == "p/music" and tr("Мелодий: %d") or tr("Игр: %d")):format(#s.items), x, y) end
  y = y + FH + 1
  rule(x, y, w); y = y + 5
  local cols = w // L.fw
  local foot = s.key ~= "add" and s.opens and s.opens ~= "" and 2 * (FH + 1) + 5 or 0
  local room = (L.h - 3 - foot - y) // (FH + 1)
  if room > 0 then para(wrap_text(group_desc(s), cols), x, y, room, cols) end
  if foot > 0 then
    local fy = L.h - 3 - foot + 5
    rule(x, fy - 4, w)
    print(ellipsize(tr("Открывает файлы:"), w), x, fy)
    print(ellipsize("." .. s.opens:gsub(" ", " ."), w), x, fy + FH + 1)
  end
end

local function civil_date(t)
  local z = t // 86400 + 719468
  local era = z // 146097
  local doe = z - era * 146097
  local yoe = (doe - doe // 1460 + doe // 36524 - doe // 146096) // 365
  local doy = doe - (365 * yoe + yoe // 4 - yoe // 100)
  local mp = (5 * doy + 2) // 153
  local d, m = doy - (153 * mp + 2) // 5 + 1, mp < 10 and mp + 3 or mp - 9
  return string.format("%04d-%02d-%02d", yoe + era * 400 + (m <= 2 and 1 or 0), m, d)
end

local function has_save(e)
  if not S.saves then
    S.saves = {}
    for i = 0, sys_st_scan() - 1 do
      if sys_st_text(i, ST_SAVES) ~= "" then S.saves[sys_st_text(i, ST_KEY)] = true end
    end
    S.saves_known = next(S.saves) ~= nil or sys_st_volumes() > 0
  end
  return S.saves_known and (S.saves[e.key] or false) or nil
end

local function facts(e)
  local out = { e.builtin and tr("Встроенная, удалить нельзя") or e.mine and tr("Установлена тобой, можно удалить") or tr("Записана вместе с прошивкой, можно удалить") }
  local t = played_at(e.key)
  if t then out[#out + 1] = tr("Играл: ") .. civil_date(t) end
  local s = has_save(e)
  if s ~= nil then out[#out + 1] = s and tr("Есть сохранение") or tr("Сохранения нет") end
  return out
end

local function how_items(how, cols)
  local items = {}
  for ln in (how .. "\n"):gmatch("(.-)\n") do
    ln = ln:match("^%s*(.-)%s*$")
    if ln ~= "" then items[#items + 1] = ln end
  end
  local out = {}
  if #items == 1 and cell_count(items[1]) > 56 then return { wrap_text(items[1], cols) } end
  for _, it in ipairs(items) do
    local lines = wrap_text(it, cols - 2)
    for j, l in ipairs(lines) do lines[j] = (j == 1 and "· " or "  ") .. l end
    out[#out + 1] = lines
  end
  return out
end

local function items_fit(items, maxl)
  local n, whole = 0, 0
  for i, it in ipairs(items) do
    n = n + #it
    if n < maxl then whole = i end
  end
  if n <= maxl then return #items, true end
  return whole, false
end

local function card_text(items, x, y, maxl, cols)
  local count, all = items_fit(items, maxl)
  if not all and maxl < 2 then para(items[1], x, y, maxl, cols) return end
  local ly = y
  if count == 0 and items[1] then para(items[1], x, y, maxl - 1, cols) end
  for i = 1, count do ly = para(items[i], x, ly, #items[i], cols) end
  if not all then print(ellipsize("Ⓧ " .. tr("весь текст"), cols * L.fw), x, y + (maxl - 1) * (FH + 1)) end
end

-- Type 3 is a data cart. A user's data cart does not show the emulator's text.
local function game_how(e)
  return (e.special or (e.type == 3 and e.mine)) and "" or sys_text(e.idx, SYS_HOW)
end

local function special_about(e)
  if e.special == "rx" then return tr("Включи звук игры рядом с микрофоном.") end
  if e.special == "wifi" then return tr("Подключи телефон или компьютер к сети приставки и отправь файл.") end
  return tr("Форматы: ") .. ".t9 .lua" .. (e.opens ~= "" and " ." .. e.opens:gsub(" ", " .") or "")
end

local function pane_game(e, idx, n, x, w)
  local y = 3
  local pos = idx .. "/" .. n
  local room = w - 20 - text_width(pos) - L.fw
  local icon, plat = ICON[SPECIAL_ICON[e.special]], tr("Добавить игру")
  if not e.special then icon, plat = game_platform(e, room) end
  spr(icon, x + (16 - icon.w) // 2, y + (16 - icon.h) // 2)
  print(ellipsize(plat, room), x + 20, y + 3)
  print(pos, x + w - text_width(pos), y + 3)
  y = y + 20
  font(2)
  local lines = name_lines(e.name, w // text_width("0"), 3)
  if #lines > 2 then font(0); lines = name_lines(e.name, w // L.fw, 3) end
  local lh = font() == 2 and 17 or FH + 1
  for _, s in ipairs(lines) do print(s, x, y); y = y + lh end
  font(0)
  rule(x, y + 1, w); y = y + 5
  local foot = L.h - FH - 3
  rule(x, foot - 3, w)
  if e.special then
    para(wrap_text(special_about(e), w // L.fw), x, y, (foot - 5 - y) // (FH + 1), w // L.fw)
  else
    print(kb(e.size), x, foot)
    local cols, how = w // L.fw, game_how(e)
    local items = how ~= "" and how_items(how, cols) or {}
    if how == "" then for _, f in ipairs(facts(e)) do items[#items + 1] = wrap_text(f, cols) end end
    if e.fit then table.insert(items, 1, wrap_text(tr("не подходит: ") .. e.fit, cols)) end
    card_text(items, x, y, (foot - 5 - y) // (FH + 1), cols)
  end
end

local function card_line(e)
  if e.special then return special_about(e) end
  local first = how_items(game_how(e), 200)[1]
  return first and first[1]:gsub("^· ", "") or facts(e)[1]
end
