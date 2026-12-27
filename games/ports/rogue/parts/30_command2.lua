function illcom(c)
  save_msg = false
  count = 0
  msg("illegal command '%s'", unctrl(c))
  save_msg = true
end
function search()
  local ey, ex = hero.y + 1, hero.x + 1
  local probinc = on(player, ISHALU) and 3 or 0
  probinc = probinc + (on(player, ISBLIND) and 2 or 0)
  local found = false
  for y = hero.y - 1, ey do
    for x = hero.x - 1, ex do
      if not (y == hero.y and x == hero.x) then
        local pi = pidx(y, x)
        if (PFL[pi] & F_REAL) == 0 then
          local c = PCH[pi]
          local foundone = false
          if c == 124 or c == 45 then
            if rnd(5 + probinc) == 0 then
              PCH[pi] = DOOR
              msg("a secret door")
              foundone = true
            end
          elseif c == FLOOR then
            if rnd(2 + probinc) == 0 then
              PCH[pi] = TRAP
              if not terse then addmsg("you found ") end
              if on(player, ISHALU) then
                msg(tr_name[rnd(NTRAPS)])
              else
                msg(tr_name[PFL[pi] & F_TMASK])
                PFL[pi] = PFL[pi] | F_SEEN
              end
              foundone = true
            end
          elseif c == 32 then
            if rnd(3 + probinc) == 0 then
              PCH[pi] = PASSAGE
              foundone = true
            end
          end
          if foundone then
            found = true
            PFL[pi] = PFL[pi] | F_REAL
            count = 0
            running = false
          end
        end
      end
    end
  end
  if found then look(false) end
end
function help()
  msg("character you want help for (* for all): ")
  local helpch = ask_char("Help for key")
  mpos = 0
  if helpch ~= 42 then
    move(0, 0)
    for i = 0, #helpstr do
      local strp = helpstr[i]
      if strp.h_ch == helpch then
        lower_msg = true
        msg("%s%s", unctrl(strp.h_ch), strp.h_desc)
        lower_msg = false
        return
      end
    end
    msg("unknown character '%s'", unctrl(helpch))
    return
  end
  local numprint = 0
  for i = 0, #helpstr do if helpstr[i].h_print then numprint = numprint + 1 end end
  if (numprint & 1) ~= 0 then numprint = numprint + 1 end
  numprint = div(numprint, 2)
  if numprint > LINES - 1 then numprint = LINES - 1 end
  wclear(hw)
  local cnt = 0
  for i = 0, #helpstr do
    local strp = helpstr[i]
    if strp.h_print then
      wmove(hw, cnt % numprint, cnt >= numprint and div(COLS, 2) or 0)
      if strp.h_ch ~= 0 then waddstr(hw, unctrl(strp.h_ch)) end
      waddstr(hw, (strp.h_desc:gsub("\t", " ")))
      cnt = cnt + 1
      if cnt >= numprint * 2 then break end
    end
  end
  wmove(hw, LINES - 1, 0)
  waddstr(hw, "--Press A to continue--")
  wrefresh(hw)
  wait_for(32)
  clearok(stdscr, true)
  msg("")
  touchwin(stdscr)
  wrefresh(stdscr)
end
local ident_list = { [124] = "wall of a room", [45] = "wall of a room", [GOLD] = "gold", [STAIRS] = "a staircase", [DOOR] = "door", [FLOOR] = "room floor",
                     [PLAYER] = "you", [PASSAGE] = "passage", [TRAP] = "trap", [POTION] = "potion", [SCROLL] = "scroll", [FOOD] = "food",
                     [WEAPON] = "weapon", [32] = "solid rock", [ARMOR] = "armor", [AMULET] = "the Amulet of Yendor", [RING] = "ring", [STICK] = "wand or staff" }
function identify()
  msg("what do you want identified? ")
  local c = ask_char("Identify")
  mpos = 0
  if c == ESCAPE then
    msg("")
    return
  end
  local str
  if isupper(c) then str = monsters[c - 65].m_name else str = ident_list[c] or "unknown character" end
  msg("'%s': %s", unctrl(c), str)
end
function d_level()
  if levit_check() then return end
  if chat(hero.y, hero.x) ~= STAIRS then
    msg("I see no way down")
  else
    level = level + 1
    seenstairs = false
    new_level()
  end
end
function u_level()
  if levit_check() then return end
  if chat(hero.y, hero.x) == STAIRS then
    if amulet then
      level = level - 1
      if level == 0 then total_winner() end
      new_level()
      msg("you feel a wrenching sensation in your gut")
    else
      msg("your way is magically blocked")
    end
  else
    msg("I see no way up")
  end
end
function levit_check()
  if not on(player, ISLEVIT) then return false end
  msg("You can't.  You're floating off the ground!")
  return true
end
function call()
  local obj = get_item("call", CALLABLE)
  if obj == nil then return end
  local op, elsewise, know
  local t = obj.o_type
  local holder, key
  if t == RING then op = ring_info[obj.o_which]; elsewise = r_stones[obj.o_which]
  elseif t == POTION then op = pot_info[obj.o_which]; elsewise = p_colors[obj.o_which]
  elseif t == SCROLL then op = scr_info[obj.o_which]; elsewise = s_names[obj.o_which]
  elseif t == STICK then op = ws_info[obj.o_which]; elsewise = ws_made[obj.o_which]
  elseif t == FOOD then
    msg("you can't call that anything")
    return
  end
  if op ~= nil then
    holder, key, know = op, "oi_guess", op.oi_know
    if op.oi_guess ~= nil then elsewise = op.oi_guess end
  else
    holder, key, know = obj, "o_label", nil
    elsewise = obj.o_label
  end
  if know then
    msg("that has already been identified")
    return
  end
  if elsewise ~= nil and elsewise == holder[key] then
    if not terse then addmsg("Was ") end
    msg("called \"%s\"", elsewise)
  end
  if terse then msg("call it: ") else msg("what do you want to call it? ") end
  prbuf = elsewise or ""
  if get_str(stdscr, nil, "Call it") == NORM then holder[key] = prbuf end
end
function current(cur, how, where)
  after = false
  if cur ~= nil then
    if not terse then addmsg("you are %s (", how) end
    inv_describe = false
    addmsg("%c) %s", cur.o_packch, inv_name(cur, true))
    inv_describe = true
    if where then addmsg(" %s", where) end
    endmsg()
  else
    if not terse then addmsg("you are ") end
    addmsg("%s nothing", how)
    if where then addmsg(" %s", where) end
    endmsg()
  end
end
