local info = { cart = nil, back = "shelf", step = 0, result = "", ver = 1, pg = 0 }   -- step: 0 view, 1 asked to delete, 2 result, 3 asked to roll back. ver: the selected row of cart.versions.

function open_info(cart, back)
  info = { cart = cart, back = back, step = 0, result = "", ver = cart.versions and 2 or 1, pg = 0 }
  go("info")
end

local function version_line(c)
  local out = {}
  for i, v in ipairs(c.versions) do out[#out + 1] = i == info.ver and ("[" .. v.version .. "]") or tostring(v.version) end
  return table.concat(out, " ")
end

-- Remove the newer versions, newest first. After each removal, the store makes the next older version current.
local function roll_back(c)
  local want = c.versions[info.ver].version
  for _, v in ipairs(c.versions) do
    if v.version > want and sys_delete(v.key) < 0 then return false end
  end
  return true
end

local function reselect(shelf_key, item_key)
  rescan()
  local s, i = shelf_by_key(shelf_key)
  if not s then S.si = math.min(S.si, #S.shelves); return end
  S.si = i
  S.col[s.key] = item_index(s, item_key) or math.min(S.col[s.key] or 1, #s.items)
end

local function leave_info()
  reselect(cur_shelf().key, info.cart.key)
  go("shelf")
end

screens.info = {
  update = function()
    local c = info.cart
    if info.step == 2 then
      if confirm() or btnp(BTN_B, -1) then leave_info() end
      keys({ a = tr("дальше") })
    elseif info.step == 3 then
      if btnp(BTN_B, -1) then info.step = 0 end
      if confirm() then
        local want = c.versions[info.ver].version
        info.result = roll_back(c) and tr("Откат к версии %d сделан"):format(want) or tr("Не удалось откатить")
        rescan()
        info.cart, info.ver = S.by_key[c.key] or c, 1
        info.step = 2
      end
      keys({ a = tr("откатить"), b = tr("отмена") })
    elseif info.step == 1 then
      if btnp(BTN_B, -1) then info.step = 0 end
      if confirm() then
        local r = sys_delete(c.key)
        info.result = r < 0 and tr("Не удалось удалить") or r > 0 and tr("Удалено. Данных без игры: %d"):format(r) or tr("Удалено")
        info.step = 2
      end
      keys({ a = tr("удалить"), b = tr("отмена") })
    else
      page_keys(info)
      if btnp(BTN_B, -1) then go(info.back) end
      if confirm() then if c.builtin then info.result, info.step = tr("Встроенную игру не удалить"), 2 else info.step = 1 end end
      if c.versions then
        if btnp(BTN_RIGHT, -1) then info.ver = math.min(info.ver + 1, #c.versions) end
        if btnp(BTN_LEFT, -1) then info.ver = math.max(info.ver - 1, 1) end
        if btnp(BTN_X, -1) and info.ver > 1 then info.step = 3 end
      end
      keys({ a = not c.builtin and tr("удалить") or nil, b = tr("назад"), lr = c.versions and tr("версия") or nil, x = c.versions and tr("откат") or nil })
    end
  end,
  draw = function()
    local c = info.cart
    cls(0); color(7)
    title_bar(c.name, page_mark(info))
    local rows = {
      tr("Размер: ") .. kb(c.size),
      c.builtin and tr("Встроенная, удалить нельзя") or c.mine and tr("Установлена тобой, можно удалить") or tr("Записана вместе с прошивкой, можно удалить"),
    }
    if c.platform then table.insert(rows, 1, tr("Эмулятор: ") .. c.platform.name) end
    if c.versions then rows[#rows + 1] = tr("Версии: ") .. version_line(c) end
    if c.fit then rows[#rows + 1] = tr("Не подходит: ") .. c.fit end
    local bottom = L.h
    if info.step == 2 then bottom = question(info.result)
    elseif info.step == 3 then bottom = question(tr("Версии новее %d будут удалены"):format(c.versions[info.ver].version), tr("A ещё раз: откатить"))
    elseif info.step == 1 then
      bottom = question(c.dependents > 0 and tr("Данные (%d) останутся без игры"):format(c.dependents) or tr("Игра будет удалена"), tr("A ещё раз: удалить"))
    end
    body(lines_of(rows), info, L.body_y, bottom)
  end,
}

local console = { pg = 0 }

screens.console = {
  update = function()
    page_keys(console)
    if btnp(BTN_B, -1) or confirm() then go("shelf") end
    keys({ b = tr("назад") })
  end,
  draw = function()
    cls(0); color(7)
    title_bar(tr("О приставке"), page_mark(console))
    local own = shelf_by_key("own")
    local w, h = sys_display()
    local rows = {
      tr("Версия Tiny9: ") .. sys_engine(),
      tr("Экран: ") .. w .. "×" .. h,
      tr("Свободно для игр: ") .. kb(sys_free()),
      tr("Своих игр: ") .. (own and #own.items or 0),
    }
    body(lines_of(rows), console, L.body_y, L.h)
  end,
}

local short = { scroll = 0, max = 0 }
function open_shortcuts() short.scroll = 0; go("shortcuts") end

screens.shortcuts = {
  update = function()
    short.scroll = mid(0, short.scroll + (btnp(BTN_DOWN, 12, 4) and 1 or 0) - (btnp(BTN_UP, 12, 4) and 1 or 0), short.max)
    if btnp(BTN_B, -1) or confirm() then go("shelf") end
    keys({ b = tr("назад") })
  end,
  draw = function() short.max = sys_shortcuts(short.scroll) end,
}
