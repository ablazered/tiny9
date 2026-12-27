local id_type = { [5] = POTION, [6] = SCROLL, [7] = WEAPON, [8] = ARMOR, [9] = R_OR_S }
local mp_scr = { x = 0, y = 0 }
local function map_pass(pi)
  if (PFL[pi] & F_REAL) == 0 then PCH[pi] = PASSAGE end
  PFL[pi] = PFL[pi] | F_SEEN | F_REAL
  return PASSAGE
end
local function map_def(pi)
  if (PFL[pi] & F_PASS) ~= 0 then return map_pass(pi) end
  return 32
end
function read_scroll()
  local obj = get_item("read", SCROLL)
  if obj == nil then return end
  if obj.o_type ~= SCROLL then
    if not terse then msg("there is nothing on it to read") else msg("nothing to read") end
    return
  end
  if obj == cur_weapon then cur_weapon = nil end
  local discardit = (obj.o_count == 1)
  leave_pack(obj, false, false)
  local orig_obj = obj
  local w = obj.o_which
  if w == S_CONFUSE then
    player.t_flags = player.t_flags | CANHUH
    msg("your hands begin to glow %s", pick_color("red"))
  elseif w == S_ARMOR then
    if cur_armor ~= nil then
      cur_armor.o_arm = cur_armor.o_arm - 1
      cur_armor.o_flags = cur_armor.o_flags & ~ISCURSED
      msg("your armor glows %s for a moment", pick_color("silver"))
    end
  elseif w == S_HOLD then
    local n = 0
    for x = hero.x - 2, hero.x + 2 do
      if x >= 0 and x < NUMCOLS then
        for y = hero.y - 2, hero.y + 2 do
          if y >= 0 and y <= NUMLINES - 1 then
            obj = moat(y, x)
            if obj ~= nil and on(obj, ISRUN) then
              obj.t_flags = obj.t_flags & ~ISRUN
              obj.t_flags = obj.t_flags | ISHELD
              n = n + 1
            end
          end
        end
      end
    end
    if n ~= 0 then
      addmsg("the monster")
      if n > 1 then addmsg("s around you") end
      addmsg(" freeze")
      if n == 1 then addmsg("s") end
      endmsg()
      scr_info[S_HOLD].oi_know = true
    else
      msg("you feel a strange sense of loss")
    end
  elseif w == S_SLEEP then
    scr_info[S_SLEEP].oi_know = true
    no_command = no_command + rnd(spread(5)) + 4
    player.t_flags = player.t_flags & ~ISRUN
    msg("you fall asleep")
  elseif w == S_CREATE then
    local i = 0
    for y = hero.y - 1, hero.y + 1 do
      for x = hero.x - 1, hero.x + 1 do
        if not (y == hero.y and x == hero.x) then
          local c = winat(y, x)
          if step_ok(c) then
            if c == SCROLL and find_obj(y, x).o_which == S_SCARE then
            else
              i = i + 1
              if rnd(i) == 0 then mp_scr.y = y; mp_scr.x = x end
            end
          end
        end
      end
    end
    if i == 0 then
      msg("you hear a faint cry of anguish in the distance")
    else
      obj = new_item()
      new_monster(obj, randmonster(false), mp_scr)
    end
  elseif w == S_ID_POTION or w == S_ID_SCROLL or w == S_ID_WEAPON or w == S_ID_ARMOR or w == S_ID_R_OR_S then
    scr_info[obj.o_which].oi_know = true
    msg("this scroll is an %s scroll", scr_info[obj.o_which].oi_name)
    whatis(true, id_type[obj.o_which])
  elseif w == S_MAP then
    scr_info[S_MAP].oi_know = true
    msg("oh, now this scroll has a map on it")
    for y = 1, NUMLINES - 2 do
      for x = 0, NUMCOLS - 1 do
        local pi = pidx(y, x)
        local c = PCH[pi]
        if c == DOOR or c == STAIRS then
        elseif c == 45 or c == 124 then
          if (PFL[pi] & F_REAL) == 0 then
            c = DOOR
            PCH[pi] = DOOR
            PFL[pi] = PFL[pi] | F_REAL
          end
        elseif c == 32 then
          if (PFL[pi] & F_REAL) ~= 0 then
            c = map_def(pi)
          else
            PFL[pi] = PFL[pi] | F_REAL
            PCH[pi] = PASSAGE
            c = map_pass(pi)
          end
        elseif c == PASSAGE then
          c = map_pass(pi)
        elseif c == FLOOR then
          if (PFL[pi] & F_REAL) ~= 0 then
            c = 32
          else
            c = TRAP
            PCH[pi] = TRAP
            PFL[pi] = PFL[pi] | F_SEEN | F_REAL
          end
        else
          c = map_def(pi)
        end
        if c ~= 32 then
          obj = PMO[pi]
          if obj ~= nil then obj.t_oldch = c end
          if obj == nil or not on(player, SEEMONST) then mvaddch(y, x, c) end
        end
      end
    end
  elseif w == S_FDET then
    local found = false
    wclear(hw)
    obj = lvl_obj.h
    while obj ~= nil do
      if obj.o_type == FOOD then
        found = true
        wmove(hw, obj.o_pos.y, obj.o_pos.x)
        waddch(hw, FOOD)
      end
      obj = obj.l_next
    end
    if found then
      scr_info[S_FDET].oi_know = true
      show_win("Your nose tingles and you smell food.--More--")
    else
      msg("your nose tingles")
    end
  elseif w == S_TELEP then
    local cur_room = player.t_room
    teleport()
    if cur_room ~= player.t_room then scr_info[S_TELEP].oi_know = true end
  elseif w == S_ENCH then
    if cur_weapon == nil or cur_weapon.o_type ~= WEAPON then
      msg("you feel a strange sense of loss")
    else
      cur_weapon.o_flags = cur_weapon.o_flags & ~ISCURSED
      if rnd(2) == 0 then cur_weapon.o_hplus = cur_weapon.o_hplus + 1 else cur_weapon.o_dplus = cur_weapon.o_dplus + 1 end
      msg("your %s glows %s for a moment", weap_info[cur_weapon.o_which].oi_name, pick_color("blue"))
    end
  elseif w == S_SCARE then
    msg("you hear maniacal laughter in the distance")
  elseif w == S_REMOVE then
    uncurse(cur_armor)
    uncurse(cur_weapon)
    uncurse(cur_ring[LEFT])
    uncurse(cur_ring[RIGHT])
    msg(choose_str("you feel in touch with the Universal Onenes", "you feel as if somebody is watching over you"))
  elseif w == S_AGGR then
    aggravate()
    msg("you hear a high pitched humming noise")
  elseif w == S_PROTECT then
    if cur_armor ~= nil then
      cur_armor.o_flags = cur_armor.o_flags | ISPROT
      msg("your armor is covered by a shimmering %s shield", pick_color("gold"))
    else
      msg("you feel a strange sense of loss")
    end
  end
  obj = orig_obj
  look(true)
  status()
  call_it(scr_info[obj.o_which])
  if discardit then discard(obj) end
end
function uncurse(obj)
  if obj ~= nil then obj.o_flags = obj.o_flags & ~ISCURSED end
end
