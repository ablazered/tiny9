local function ov_put(y, x, s, at) for k = 1, #s do if x + k - 1 < COLS then ovl_set(y * COLS + x + k - 1, s:byte(k), at or false) end end end
local function ov_box(y0, x0, h, w)
  for y = y0, y0 + h - 1 do for x = x0, x0 + w - 1 do ovl_set(y * COLS + x, 32, false) end end
  ov_put(y0, x0, "+" .. string.rep("-", w - 2) .. "+"); ov_put(y0 + h - 1, x0, "+" .. string.rep("-", w - 2) .. "+")
  for y = y0 + 1, y0 + h - 2 do ovl_set(y * COLS + x0, 124, false); ovl_set(y * COLS + x0 + w - 1, 124, false) end
end
function ui_wait_event()
  while true do
    coroutine.yield()
    local ev = UI.ev
    if ev.dir or ev.a or ev.b or ev.x or ev.y or ev.start or ev.sel_release then return ev end
    if BOT_HOOK then local k = BOT_HOOK("menu"); if k then return { bot = k } end end
  end
end
UI_MENU = {
  { { "s", "Search", 115 }, { ".", "Rest", 46 }, { ",", "Pick up", 44 }, { ">", "Go down", 62 }, { "<", "Go up", 60 }, { "i", "Inventory", 105 },
    { "I", "Inv. one item", 73 }, { "d", "Drop", 100 }, { "q", "Quaff potion", 113 }, { "r", "Read scroll", 114 }, { "e", "Eat", 101 },
    { "w", "Wield weapon", 119 }, { "W", "Wear armor", 87 }, { "T", "Take armor off", 84 }, { "P", "Put on ring", 80 }, { "R", "Remove ring", 82 } },
  { { "t", "Throw", 116 }, { "z", "Zap stick", 122 }, { "f", "Fight", 102 }, { "F", "Fight to death", 70 }, { "m", "Move, no pickup", 109 },
    { "^", "Identify trap", 94 }, { "a", "Again", 97 }, { "c", "Call item", 99 }, { ")", "Weapon in hand", 41 }, { "]", "Armor worn", 93 },
    { "=", "Rings worn", 61 }, { "@", "Status", 64 }, { "D", "Discoveries", 68 }, { "/", "Identify symbol", 47 }, { "?", "Help", 63 } },
  { { "o", "Options", 111 }, { "v", "Version", 118 }, { "^R", "Redraw", 18 }, { "^P", "Last message", 16 }, { "S", "Save game", 83 }, { "Q", "Quit", 81 },
    { "!", "Shell", 33 }, { "Esc", "Cancel", 27 }, { "#", "Count...", -1 }, { "H", "Run (Shift)", -2 }, { "^H", "Run to adjacent", -3 } },
}
function ui_command_menu()                               -- Returns the key to send to the game, or nil when the menu is closed.
  local W = 25
  ov_box(0, 1, 18, 3 * W + 2)
  local shown_c, shown_r
  local function entry(c, r)
    local e = UI_MENU[c][r]
    ov_put(r, 2 + (c - 1) * W, string.format("%-3s%-21s", e[1], e[2]), c == UI.mcol and r == UI.mrow)
  end
  local function paint()
    if shown_c then
      entry(shown_c, shown_r)
    else
      for c = 1, 3 do for r = 1, #UI_MENU[c] do entry(c, r) end end
      ov_put(17, 3, "A: do   B: close   arrows: choose")
    end
    entry(UI.mcol, UI.mrow)
    shown_c, shown_r = UI.mcol, UI.mrow
  end
  local result
  while true do
    paint()
    local ev = ui_wait_event()
    if ev.dir then
      local dm = ev.dir
      if dm & 1 ~= 0 then UI.mcol = UI.mcol - 1 elseif dm & 2 ~= 0 then UI.mcol = UI.mcol + 1 end
      if dm & 4 ~= 0 then UI.mrow = UI.mrow - 1 elseif dm & 8 ~= 0 then UI.mrow = UI.mrow + 1 end
      if UI.mcol < 1 then UI.mcol = 3 elseif UI.mcol > 3 then UI.mcol = 1 end
      if UI.mrow < 1 then UI.mrow = #UI_MENU[UI.mcol] elseif UI.mrow > #UI_MENU[UI.mcol] then UI.mrow = 1 end
      if UI.mrow > #UI_MENU[UI.mcol] then UI.mrow = #UI_MENU[UI.mcol] end
    elseif ev.a then
      local k = UI_MENU[UI.mcol][UI.mrow][3]
      if k == -1 then ovl_clear(); result = ui_count_chooser(); break
      elseif k == -2 then UI.runmode = 1; break
      elseif k == -3 then UI.runmode = 2; break
      else result = k; break end
    elseif ev.b or ev.start then break end
  end
  ovl_clear()
  return result
end
function ui_count_chooser()
  local n = 1
  ov_box(10, 17, 5, 46)
  while true do
    ov_put(11, 19, string.format("Repeat count: %-3d", n))
    ov_put(12, 19, "up/down: 1   left/right: 10")
    ov_put(13, 19, "A: set, then press the command   B: no")
    local ev = ui_wait_event()
    if ev.dir then
      local dm = ev.dir
      if dm & 4 ~= 0 then n = n + 1 elseif dm & 8 ~= 0 then n = n - 1 end
      if dm & 2 ~= 0 then n = n + 10 elseif dm & 1 ~= 0 then n = n - 10 end
      if n < 1 then n = 1 elseif n > 255 then n = 255 end
    elseif ev.a then
      ovl_clear()
      local s = tostring(n)
      for k = 2, #s do KQ[#KQ + 1] = s:byte(k) end
      return s:byte(1)
    elseif ev.b or ev.start then ovl_clear(); return nil end
  end
end
function ui_pick_item(type, ev0)
  local list = {}
  local function match(o) return not (type ~= 0 and type ~= o.o_type and not (type == CALLABLE and o.o_type ~= FOOD and o.o_type ~= AMULET)
                                       and not (type == R_OR_S and (o.o_type == RING or o.o_type == STICK))) end
  local o = pack.h
  while o ~= nil do if match(o) then list[#list + 1] = o end o = o.l_next end
  if #list == 0 then o = pack.h; while o ~= nil do list[#list + 1] = o; o = o.l_next end end
  local names, w = {}, 12
  for i, ob in ipairs(list) do names[i] = string.format("%c) %s", ob.o_packch, inv_name(ob, false)); if #names[i] + 3 > w then w = #names[i] + 3 end end
  if w > 62 then w = 62 end
  local x0 = COLS - w - 1
  ov_box(1, x0, #list + 2, w + 1)
  local cur = UI.icur or 1
  if cur > #list then cur = 1 end
  local ev = ev0
  while true do
    for i = 1, #list do ov_put(1 + i, x0 + 1, string.format("%-" .. (w - 1) .. "s", names[i]:sub(1, w - 1)), i == cur) end
    if ev == nil then ev = ui_wait_event() end
    if ev.bot then ovl_clear(); return ev.bot end
    local res
    if ev.dir then
      if ev.dir & 4 ~= 0 then cur = cur - 1 elseif ev.dir & 8 ~= 0 then cur = cur + 1 end
      if cur < 1 then cur = #list elseif cur > #list then cur = 1 end
    elseif ev.a then res = list[cur].o_packch
    elseif ev.b or ev.start then res = ESC end
    ev = nil
    if res then UI.icur = cur; ovl_clear(); return res end
  end
end
local DISC = { { "Potions", 33 }, { "Scrolls", 63 }, { "Rings", 61 }, { "Sticks", 47 }, { "All", 42 } }
function ui_pick_disc(ev0)
  local cur, ev = 1, ev0
  ov_box(1, 30, 7, 20)
  while true do
    for i, e in ipairs(DISC) do ov_put(1 + i, 32, string.format("%-16s", e[1]), i == cur) end
    if ev == nil then ev = ui_wait_event() end
    local res
    if ev.dir then
      if ev.dir & 4 ~= 0 then cur = cur - 1 elseif ev.dir & 8 ~= 0 then cur = cur + 1 end
      if cur < 1 then cur = #DISC elseif cur > #DISC then cur = 1 end
    elseif ev.a then res = DISC[cur][2]
    elseif ev.b or ev.start then res = ESC end
    ev = nil
    if res then ovl_clear(); return res end
  end
end
function ui_opt_key(ev0)
  local choices = UI.opt_choices or {}
  local cur, ev = 1, ev0
  local y0 = 19 - #choices
  ov_box(y0, 50, #choices + 3, 28)
  while true do
    for i, e in ipairs(choices) do ov_put(y0 + i, 52, string.format("%-22s", e[1]), i == cur) end
    ov_put(y0 + 1 + #choices, 52, "A: set  <: back  B: end")
    if ev == nil then ev = ui_wait_event() end
    local res
    if ev.dir then
      if ev.dir & 4 ~= 0 then cur = cur - 1 elseif ev.dir & 8 ~= 0 then cur = cur + 1 elseif ev.dir & 1 ~= 0 then res = 45 end
      if cur < 1 then cur = #choices elseif cur > #choices then cur = 1 end
    elseif ev.a then res = choices[cur][2]
    elseif ev.b then res = ESC
    elseif ev.start then res = 10 end
    ev = nil
    if res then ovl_clear(); return res end
  end
end
