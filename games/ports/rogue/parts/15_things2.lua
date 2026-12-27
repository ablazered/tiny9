function discovered()
  local c
  local disc_list
  repeat
    disc_list = false
    if not terse then addmsg("for ") end
    addmsg("what type")
    if not terse then addmsg(" of object do you want a list") end
    msg("? (* for all)")
    c = readchar("disc")
    if c == ESCAPE then
      msg("")
      return
    elseif c == POTION or c == SCROLL or c == RING or c == STICK or c == 42 then
      disc_list = true
    else
      if terse then msg("Not a type") else msg("Please type one of %c%c%c%c (ESCAPE to quit)", POTION, SCROLL, RING, STICK) end
    end
  until disc_list
  if c == 42 then
    print_disc(POTION); add_line("", nil)
    print_disc(SCROLL); add_line("", nil)
    print_disc(RING); add_line("", nil)
    print_disc(STICK)
    end_line()
  else
    print_disc(c)
    end_line()
  end
end
function print_disc(type)
  local info, maxnum = nil, 0
  if type == SCROLL then maxnum = MAXSCROLLS; info = scr_info
  elseif type == POTION then maxnum = MAXPOTIONS; info = pot_info
  elseif type == RING then maxnum = MAXRINGS; info = ring_info
  elseif type == STICK then maxnum = MAXSTICKS; info = ws_info end
  local order = {}
  set_order(order, maxnum)
  local obj = new_item()
  obj.o_count = 1
  obj.o_flags = 0
  local num_found = 0
  for i = 0, maxnum - 1 do
    if info[order[i]].oi_know or info[order[i]].oi_guess then
      obj.o_type = type
      obj.o_which = order[i]
      add_line("%s", inv_name(obj, false))
      num_found = num_found + 1
    end
  end
  if num_found == 0 then add_line(nothing(type), nil) end
end
function set_order(order, numthings)
  for i = 0, numthings - 1 do order[i] = i end
  for i = numthings, 1, -1 do
    local r = rnd(i)
    local t = order[i - 1]
    order[i - 1] = order[r]
    order[r] = t
  end
end
local line_cnt, newpage, lastfmt, lastarg, maxlen = 0, false, nil, nil, -1
function add_line(fmt, arg)                              -- A nil fmt ends the list.
  local prompt = "--Press A to continue--"
  if line_cnt == 0 then
    wclear(hw)
    if inv_type == INV_SLOW then mpos = 0 end
  end
  if inv_type == INV_SLOW then
    if fmt ~= "" then
      if msg(fmt, arg) == ESCAPE then return ESCAPE end
    end
    line_cnt = line_cnt + 1
  else
    if maxlen < 0 then maxlen = #prompt end
    if line_cnt >= LINES - 1 or fmt == nil then
      if inv_type == INV_OVER and fmt == nil and not newpage then
        msg("")
        refresh()
        local tw = newwin(line_cnt + 1, maxlen + 2, 0, COLS - maxlen - 3)
        for y = 0, line_cnt do
          wmove(tw, y, 1)
          for x = 0, maxlen do waddch(tw, mvwinch(hw, y, x)) end
        end
        wmove(tw, line_cnt, 1)
        waddstr(tw, prompt)
        touchwin(tw)
        wrefresh(tw)
        wait_for(32)
        delwin(tw)
        touchwin(stdscr)
      else
        wmove(hw, LINES - 1, 0)
        waddstr(hw, prompt)
        wrefresh(hw)
        wait_for(32)
        clearok(curscr, true)
        wclear(hw)
        touchwin(stdscr)
      end
      newpage = true
      line_cnt = 0
      maxlen = #prompt
    end
    if fmt ~= nil and not (line_cnt == 0 and fmt == "") then
      mvwprintw(hw, line_cnt, 0, fmt, arg)
      line_cnt = line_cnt + 1
      local _, x = getyx(hw)
      if maxlen < x then maxlen = x end
      lastfmt = fmt
      lastarg = arg
    end
  end
  return ~ESCAPE
end
function end_line()
  if inv_type ~= INV_SLOW then
    if line_cnt == 1 and not newpage then
      mpos = 0
      msg(lastfmt, lastarg)
    else
      add_line(nil, nil)
    end
  end
  line_cnt = 0
  newpage = false
end
function nothing(type)
  local s
  if terse then s = "Nothing" else s = "Haven't discovered anything" end
  if type ~= 42 then
    local tystr
    if type == POTION then tystr = "potion" elseif type == SCROLL then tystr = "scroll" elseif type == RING then tystr = "ring" elseif type == STICK then tystr = "stick" end
    s = s .. sprintf(" about any %ss", tystr)
  end
  prbuf = s
  return s
end
function nameit(obj, type, which, op, prfunc)
  if op.oi_know or op.oi_guess then
    local s
    if obj.o_count == 1 then s = sprintf("A %s ", type) else s = sprintf("%d %ss ", obj.o_count, type) end
    if op.oi_know then s = s .. sprintf("of %s%s(%s)", op.oi_name, prfunc(obj), which)
    elseif op.oi_guess then s = s .. sprintf("called %s%s(%s)", op.oi_guess, prfunc(obj), which) end
    return s
  elseif obj.o_count == 1 then
    return sprintf("A%s %s %s", vowelstr(which), which, type)
  end
  return sprintf("%d %s %ss", obj.o_count, which, type)
end
function nullstr(ignored) return "" end
