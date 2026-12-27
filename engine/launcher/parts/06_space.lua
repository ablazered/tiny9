local space = { rows = {}, sel = 1, first = 1, ask = false, result = nil }
local function kind_name(k)
  return k == "builtin" and tr("Встроенная") or k == "cart" and tr("игра") or k == "data" and tr("данные") or k == "file" and tr("файл")
    or k == "saves" and tr("сохранения") or k == "snapshot" and tr("снимок гибернации") or k
end

local function vol_name(n)                          -- the device's volume names, as given by firmware/t9/main/storage.c
  return n == "user files" and tr("Занято") or n == "carts of the device" and tr("Встроенное") or n == "saves" and tr("Сохранения") or n
end

local function space_rows()
  local rows, vols = {}, {}
  local n = sys_st_scan()
  if n > 0 then
    for i = 0, n - 1 do
      local k = sys_st_text(i, ST_KIND)
      local name, what = sys_st_text(i, ST_NAME), kind_name(k)
      if k == "saves" then name = name .. " · " .. what end
      rows[#rows + 1] = { key = sys_st_text(i, ST_KEY), name = name, size = sys_st_num(i, ST_BYTES), st = true,
        del = sys_st_num(i, ST_DELETABLE) == 1, saves = sys_st_text(i, ST_SAVES) ~= "", what = what }
    end
    for v = 0, sys_st_volumes() - 1 do
      local total, used = sys_st_vol_num(v, ST_TOTAL), sys_st_vol_num(v, ST_USED)
      vols[#vols + 1] = { name = vol_name(sys_st_vol_name(v)), label = kb(used) .. " / " .. kb(total), short = kb(used) }
    end
  else
    local used = 0
    for i = 0, sys_count() - 1 do                      -- Read field by field: a second whole catalog does not fit in the smallest launcher heap.
      if sys_num(i, SYS_BUILTIN) ~= 1 then
        local key, name, size, t = sys_text(i, SYS_KEY), sys_text(i, SYS_NAME), sys_num(i, SYS_SIZE), sys_num(i, SYS_TYPE)
        local old = string.sub(key, 1, 2) == "h/"
        rows[#rows + 1] = { key = key, size = size, name = old and (name .. " v" .. sys_num(i, SYS_VERSION)) or name, del = true,
          what = old and tr("старая версия") or t == 3 and (tr("данные для ") .. sys_text(i, SYS_TARGET)) or (tr("игра ") .. kind(t)) }
        used = used + size
      end
    end
    vols[1] = { name = tr("Занято"), label = kb(used) .. " / " .. kb(used + sys_free()), short = kb(used) }
  end
  table.sort(rows, function(a, b) if a.size ~= b.size then return a.size > b.size end return a.key < b.key end)
  for i = #vols, 1, -1 do table.insert(rows, 1, vols[i]) end
  return rows
end

local function refill() space.rows = space_rows(); space.sel = math.max(1, math.min(space.sel, #space.rows)) end
function open_space() space = { sel = 1, first = 1, ask = false }; refill(); go("space") end

local function delete_row(r, with_saves)
  local res
  if r.st then
    res = sys_st_delete(r.key, with_saves and 1 or 0) < 0 and tr("Не удалось удалить") or tr("Удалено")
  else
    local d = sys_delete(r.key)
    res = d < 0 and tr("Не удалось удалить") or d > 0 and tr("Удалено. Данных без игры: %d"):format(d) or tr("Удалено")
  end
  space.result, space.ask = res, false
  refill()
  rescan()
end

screens.space = {
  update = function()
    local n, r = #space.rows, space.rows[space.sel]
    if space.result then
      if confirm() or btnp(BTN_B, -1) then space.result = nil end
      return keys({ a = tr("дальше"), b = tr("дальше") })
    end
    if space.ask then
      if btnp(BTN_B, -1) then space.ask = false end
      if confirm() then delete_row(r, false) end
      if r.saves and btnp(BTN_X, -1) then delete_row(r, true) end
      return keys({ a = tr("удалить"), x = r.saves and tr("и сохранения") or nil, b = tr("отмена") })
    end
    if btnp(BTN_DOWN, 12, 3) and space.sel < n then space.sel = space.sel + 1 end
    if btnp(BTN_UP, 12, 3) and space.sel > 1 then space.sel = space.sel - 1 end
    if confirm() and r and r.del then space.ask = true end
    if btnp(BTN_B, -1) then go("shelf") end
    keys({ a = r and r.del and tr("удалить") or nil, b = tr("назад") })
  end,
  draw = function()
    cls(0); color(7)
    title_bar(tr("Память"), #space.rows > 0 and (space.sel .. "/" .. #space.rows) or nil)
    local bottom = L.h
    if space.result then bottom = question(space.result)
    elseif space.ask then local r = space.rows[space.sel]; bottom = question(r.name .. ": " .. r.what, tr("A ещё раз: удалить")) end
    local y = L.body_y
    if #space.rows == 0 or y + L.rh > bottom then return end
    local per = (bottom - y) // L.rh
    local nothing = not space.rows[#space.rows].key
    if nothing then per = math.max(per - 1, 1) end
    if space.sel < space.first then space.first = space.sel end
    if space.sel > space.first + per - 1 then space.first = space.sel - per + 1 end
    for i = space.first, math.min(#space.rows, space.first + per - 1) do
      local r = space.rows[i]
      local size = r.label or r.del and kb(r.size) or tr("Встроенная")
      if r.label and text_width(size) > L.w - 2 * L.pad - 5 * L.fw then size = r.short end
      if i == space.sel then bar(y - 1, L.rh); color(0) end
      print(ellipsize(r.name, L.w - 2 * L.pad - text_width(size) - L.fw), L.pad, y)
      print(size, L.w - L.pad - text_width(size), y)
      color(7)
      y = y + L.rh
    end
    if not nothing then return end
    for _, ln in ipairs(lines_of({ tr("Своих игр нет: встроенные память не занимают") })) do
      if y + FH <= L.h then print(ln, L.pad, y); y = y + L.rh end
    end
  end,
}
