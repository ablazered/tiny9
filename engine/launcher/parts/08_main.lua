-- A language change also rebuilds the catalog, because fit reasons and group names are generated in that language.
local lang_seen
local function menu_rows()
  local function guarded(f) return function() if S.mode ~= "open" and S.mode ~= "open_ask" then f() end end end
  if sys_shortcuts(-1) == 1 then menuitem(1 | 0x300, tr("Быстрые клавиши"), guarded(open_shortcuts)) end
  menuitem(2 | 0x300, tr("Память"), guarded(open_space))
  menuitem(3 | 0x300, tr("О приставке"), guarded(function() go("console") end))
end

local function follow_language()
  if lang_seen == sys_lang() then return false end
  lang_seen = sys_lang()
  sys_how(tr("Вправо: к играм полки, влево: к полкам") .. "\n" .. tr("Новые игры: полка «Добавить игру»") .. "\n" .. tr("Громкость, язык и память: в меню"))
  controls(tr("dpad=выбор A=играть B=назад X=подробно"))
  menu_rows()
  return true
end

function _init()
  local k = math.max(1, math.min(width() // 400, height() // 228))    -- 228 is 240 minus the hint zone.
  if k > 1 then screen(width() // k, height() // k) end
  geom()
  follow_language()
  load_state()
  rescan()
  restore()
  local played = note_played()      -- A game started directly by the web page goes into Recent. The groups are rebuilt to show it.
  take_arrivals(played)
  if played then rescan(); restore() end
  find_focus()
  if sys_rx_wanted() == 1 then open_rx() else sys_rx_end() end
end

function _update()
  geom()
  if follow_language() then local e = cur_item(); reselect(cur_shelf().key, e and e.key) end      -- Groups sort by their names, which change with the language: reselect the same group by key
  if sys_rx_wanted() == 1 then open_rx() end
  local f = sys_file()
  if f and ((S.mode ~= "open" and S.mode ~= "open_ask") or f ~= open_name()) then open_file(f) end
  wait_focus()
  if S.mode == "shelf" and #S.arrived > 0 then show_arrivals() end
  screens[S.mode].update()
end

function _draw()
  geom()
  loads = 0
  screens[S.mode].draw()
end
