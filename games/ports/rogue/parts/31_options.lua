local optlist
function init_optlist()
  local function bool(name, get, set) return { name = name, bool = true, get = get, set = set } end
  optlist = {
    { o_name = "terse", o_prompt = "Terse output", kind = "bool", get = function() return terse end, set = function(v) terse = v end },
    { o_name = "flush", o_prompt = "Flush typeahead during battle", kind = "bool", get = function() return fight_flush end, set = function(v) fight_flush = v end },
    { o_name = "jump", o_prompt = "Show position only at end of run", kind = "bool", get = function() return jump end, set = function(v) jump = v end },
    { o_name = "seefloor", o_prompt = "Show the lamp-illuminated floor", kind = "sf", get = function() return see_floor end, set = function(v) see_floor = v end },
    { o_name = "passgo", o_prompt = "Follow turnings in passageways", kind = "bool", get = function() return passgo end, set = function(v) passgo = v end },
    { o_name = "tombstone", o_prompt = "Print out tombstone when killed", kind = "bool", get = function() return tombstone end, set = function(v) tombstone = v end },
    { o_name = "inven", o_prompt = "Inventory style", kind = "inv", get = function() return inv_type end, set = function(v) inv_type = v end },
    { o_name = "name", o_prompt = "Name", kind = "str", get = function() return whoami end, set = function(v) whoami = v end },
    { o_name = "fruit", o_prompt = "Fruit", kind = "str", get = function() return fruit end, set = function(v) fruit = v end },
    { o_name = "file", o_prompt = "Save file", kind = "str", get = function() return file_name end, set = function(v) file_name = v end },
  }
  return optlist
end
local function pr_optname(op) wprintw(hw, "%s (\"%s\"): ", op.o_prompt, op.o_name) end
local function put_value(op)
  local v = op.get()
  if op.kind == "bool" or op.kind == "sf" then waddstr(hw, v and "True" or "False")
  elseif op.kind == "inv" then waddstr(hw, inv_t_name[v])
  else waddstr(hw, v) end
end
function option()
  if optlist == nil then init_optlist() end
  wclear(hw)
  for _, op in ipairs(optlist) do pr_optname(op); put_value(op); waddch(hw, 10) end
  wmove(hw, 0, 0)
  local i = 1
  while i <= #optlist do
    local op = optlist[i]
    pr_optname(op)
    local retval
    if op.kind == "bool" then retval = get_bool(op, hw)
    elseif op.kind == "sf" then retval = get_sf(op, hw)
    elseif op.kind == "inv" then retval = get_inv_t(op, hw)
    else retval = get_str(hw, op) end
    if retval ~= NORM then
      if retval == QUIT then break
      elseif i > 1 then
        wmove(hw, i - 2, 0)
        i = i - 2
      else
        wmove(hw, 0, 0)
        i = i - 1
      end
    end
    i = i + 1
  end
  wmove(hw, LINES - 1, 0)
  waddstr(hw, "--Press A to continue--")
  wrefresh(hw)
  wait_for(32)
  clearok(curscr, true)
  touchwin(stdscr)
  after = false
end
local function choose(op, win, choices, keymap, show)
  local oy, ox = getyx(win)
  waddstr(win, show(op.get()))
  UI.opt_choices = choices
  while true do
    wmove(win, oy, ox)
    wrefresh(win)
    local k = readchar("opt")
    local v = keymap[k]
    if v ~= nil then op.set(v); break
    elseif k == 10 or k == 13 then break
    elseif k == ESCAPE then return QUIT
    elseif k == 45 then return MINUS end
  end
  wmove(win, oy, ox)
  waddstr(win, show(op.get()))
  waddch(win, 10)
  return NORM
end
function get_bool(op, win)
  return choose(op, win, { { "True", 116 }, { "False", 102 } }, { [116] = true, [84] = true, [102] = false, [70] = false }, function(v) return v and "True" or "False" end)
end
function get_sf(op, win)
  local was_sf = see_floor
  local retval = get_bool(op, win)
  if retval == QUIT then return QUIT end
  if was_sf ~= see_floor then
    if not see_floor then
      see_floor = true
      erase_lamp(hero, player.t_room)
      see_floor = false
    else
      look(false)
    end
  end
  return NORM
end
function get_inv_t(op, win)
  return choose(op, win, { { "Overwrite", 111 }, { "Slow", 115 }, { "Clear", 99 } }, { [111] = INV_OVER, [79] = INV_OVER, [115] = INV_SLOW, [83] = INV_SLOW, [99] = INV_CLEAR, [67] = INV_CLEAR },
                function(v) return inv_t_name[v] end)
end
function ask_char(prompt)
  kbd_open(prompt, "", 1)
  local r = kbd()
  while r == nil do coroutine.yield(); r = kbd() end
  if not r or #r ~= 1 then return ESCAPE end
  return r:byte()
end
MAXINP = 50
function get_str(win, op, prompt)
  local oy, ox = getyx(win)
  wrefresh(win)
  local cur = op ~= nil and op.get() or prbuf
  kbd_open(op ~= nil and op.o_prompt or prompt, cur, MAXINP)
  local r = kbd()
  while r == nil do coroutine.yield(); r = kbd() end
  local buf, c = "", ESCAPE
  if r then
    buf, c = r:gsub("[^ -~]", ""), 10
    if win ~= stdscr and buf:sub(1, 1) == "-" then buf, c = "", 45 end
  end
  if #buf > 0 then
    if op ~= nil then op.set(buf) else prbuf = buf end
  end
  cur = op ~= nil and op.get() or prbuf
  if #buf > 0 then wmove(win, oy, ox); wclrtoeol(win) end
  mvwprintw(win, oy, ox, "%s\n", cur)
  wrefresh(win)
  if win == stdscr then mpos = mpos + #buf end
  if c == 45 then return MINUS elseif c == ESCAPE then return QUIT end
  return NORM
end
