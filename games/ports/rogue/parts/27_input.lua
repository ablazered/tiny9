-- Input layer. The game runs as a coroutine that blocks in readchar(). Button presses become Rogue key characters.
ESC = 27
KQ = {}
UI = { ev = {}, dm = 0, wait = 0, hold = 0, fired = false, sel_used = false, runmode = 0, mcol = 1, mrow = 1, held_prev = 0 }
local DIRCH = { [1] = 104, [2] = 108, [4] = 107, [8] = 106, [5] = 121, [6] = 117, [9] = 98, [10] = 110 }   -- Directions L R U D and their diagonal pairs map to the keys h l k j y u b n.
CHORD_FRAMES, REPEAT_DELAY, REPEAT_RATE = 2, 10, 3
function ui_frame()
  local ev = { dir = nil, a = btnp(BTN_A, -1), b = btnp(BTN_B, -1), x = btnp(BTN_X, -1), y = btnp(BTN_Y, -1), start = btnp(BTN_START, -1), sel = btnp(BTN_SELECT, -1),
               ymod = btn(BTN_Y), selmod = btn(BTN_SELECT) }
  local d = 0
  if btn(BTN_LEFT) then d = d | 1 end
  if btn(BTN_RIGHT) then d = d | 2 end
  if btn(BTN_UP) then d = d | 4 end
  if btn(BTN_DOWN) then d = d | 8 end
  if d == 0 then
    UI.dm, UI.wait, UI.hold, UI.fired = 0, 0, 0, false
  elseif not UI.fired then
    if UI.dm == 0 then UI.wait = CHORD_FRAMES end        -- After the first arrow press, wait for a second arrow that makes a diagonal.
    UI.dm = UI.dm | d
    UI.wait = UI.wait - 1
    if UI.wait <= 0 then ev.dir = UI.dm; UI.fired = true; UI.hold = 0 end
  else
    UI.hold = UI.hold + 1
    if UI.hold >= REPEAT_DELAY and (UI.hold - REPEAT_DELAY) % REPEAT_RATE == 0 then ev.dir = d end
  end
  if ev.dir ~= nil and DIRCH[ev.dir] == nil then ev.dir = nil end
  if ev.dir and ev.selmod then UI.sel_used = true end
  if ev.sel then UI.sel_used = false end
  ev.sel_release = btnr(BTN_SELECT) and not UI.sel_used
  UI.ev = ev
end
function ui_dirch(ev) return DIRCH[ev.dir] end
local function any_button(ev) return ev.a or ev.b or ev.x or ev.y or ev.start or ev.sel end

local function ctx_cmd(ev)
  if ev.dir then
    local c = DIRCH[ev.dir]
    if UI.runmode == 1 or ev.ymod then UI.runmode = 0; return toupper(c) end
    if UI.runmode == 2 or ev.selmod then UI.runmode = 0; return c & 31 end               -- Ctrl+direction: run until adjacent.
    return c
  end
  if ev.a then
    local pi = pidx(hero.y, hero.x)
    if PCH[pi] == STAIRS then return amulet and 60 or 62
    elseif find_obj(hero.y, hero.x) ~= nil then return 44
    else return 115 end
  end
  if ev.x then return 105 end
  if ev.sel_release then return 16 end
  if ev.start then local k = ui_count_chooser(); if k then return k end end
  if ev.b then
    local k = ui_command_menu()
    if k then return k end
  end
  return nil
end
local function ctx_dir(ev)
  if ev.dir then return DIRCH[ev.dir] end
  if ev.b then return ESC end
end
local function ctx_more(ev)
  if ev.a or ev.start or ev.x then return 32 end
  if ev.b then return msg_esc and ESC or 32 end
end
local function ctx_ret(ev) if any_button(ev) then return 10 end end
local function ctx_yn(ev)
  if ev.a then return 121 elseif ev.b then return 110 elseif ev.sel or ev.start then return ESC end
end
local function ctx_hand(ev)
  if ev.dir == 1 then return 108 elseif ev.dir == 2 then return 114 elseif ev.b then return ESC end
end
function ui_getkey(ctx)
  while true do
    if #KQ > 0 then return table.remove(KQ, 1) end
    if BOT_HOOK then
      local k = BOT_HOOK(ctx)
      if k then return k end
    end
    coroutine.yield()
    local ev, k = UI.ev, nil
    if ctx == "cmd" then k = ctx_cmd(ev)
    elseif ctx == "dir" then k = ctx_dir(ev)
    elseif ctx == "more" then k = ctx_more(ev)
    elseif ctx == "ret" then k = ctx_ret(ev)
    elseif ctx == "yn" then k = ctx_yn(ev)
    elseif ctx == "hand" then k = ctx_hand(ev)
    elseif ctx == "item" then k = ui_pick_item(ui_item_type or 0, ev)
    elseif ctx == "disc" then k = ui_pick_disc(ev)
    elseif ctx == "opt" then k = ui_opt_key(ev) end
    if k then return k end
  end
end
function delay(n) for _ = 1, n do coroutine.yield() end end
function flush_type() KQ = {} end
