function add_pack(obj, silent)
  local from_floor = false
  if obj == nil then
    obj = find_obj(hero.y, hero.x)
    if obj == nil then return end
    from_floor = true
  end
  if obj.o_type == SCROLL and obj.o_which == S_SCARE and (obj.o_flags & ISFOUND) ~= 0 then
    detach(lvl_obj, obj)
    mvaddch(hero.y, hero.x, floor_ch())
    PCH[pidx(hero.y, hero.x)] = ((player.t_room.r_flags & ISGONE) ~= 0) and PASSAGE or FLOOR
    discard(obj)
    msg("the scroll turns to dust as you pick it up")
    return
  end
  if pack.h == nil then
    pack.h = obj
    obj.o_packch = pack_char()
    inpack = inpack + 1
  else
    local lp = nil
    local op = pack.h
    while op ~= nil do
      if op.o_type ~= obj.o_type then
        lp = op
      else
        while op.o_type == obj.o_type and op.o_which ~= obj.o_which do
          lp = op
          if op.l_next == nil then break else op = op.l_next end
        end
        if op.o_type == obj.o_type and op.o_which == obj.o_which then
          if ISMULT(op.o_type) then
            if not pack_room(from_floor, obj) then return end
            op.o_count = op.o_count + 1
            discard(obj); obj = op; lp = nil
          elseif obj.o_group ~= 0 then
            lp = op
            while op.o_type == obj.o_type and op.o_which == obj.o_which and op.o_group ~= obj.o_group do
              lp = op
              if op.l_next == nil then break else op = op.l_next end
            end
            if op.o_type == obj.o_type and op.o_which == obj.o_which and op.o_group == obj.o_group then
              op.o_count = op.o_count + obj.o_count
              inpack = inpack - 1
              if not pack_room(from_floor, obj) then return end
              discard(obj); obj = op; lp = nil
            end
          else
            lp = op
          end
        end
        break
      end
      op = op.l_next
    end
    if lp ~= nil then
      if not pack_room(from_floor, obj) then return end
      obj.o_packch = pack_char()
      obj.l_next = lp.l_next
      obj.l_prev = lp
      if lp.l_next ~= nil then lp.l_next.l_prev = obj end
      lp.l_next = obj
    end
  end
  obj.o_flags = obj.o_flags | ISFOUND
  local op = mlist.h
  while op ~= nil do
    if op.t_dest == obj.o_pos then op.t_dest = hero end
    op = op.l_next
  end
  if obj.o_type == AMULET then amulet = true end
  if not silent then
    if not terse then addmsg("you now have ") end
    msg("%s (%c)", inv_name(obj, not terse), obj.o_packch)
  end
end
function pack_room(from_floor, obj)
  inpack = inpack + 1
  if inpack > MAXPACK then
    if not terse then addmsg("there's ") end
    addmsg("no room")
    if not terse then addmsg(" in your pack") end
    endmsg()
    if from_floor then move_msg(obj) end
    inpack = MAXPACK
    return false
  end
  if from_floor then
    detach(lvl_obj, obj)
    mvaddch(hero.y, hero.x, floor_ch())
    PCH[pidx(hero.y, hero.x)] = ((player.t_room.r_flags & ISGONE) ~= 0) and PASSAGE or FLOOR
  end
  return true
end
function leave_pack(obj, newobj, all)
  inpack = inpack - 1
  local nobj = obj
  if obj.o_count > 1 and not all then
    last_pick = obj
    obj.o_count = obj.o_count - 1
    if obj.o_group ~= 0 then inpack = inpack + 1 end
    if newobj then
      nobj = new_item()
      for k, v in pairs(obj) do nobj[k] = v end
      nobj.o_pos = copyc(obj.o_pos)
      nobj.l_next = nil
      nobj.l_prev = nil
      nobj.o_count = 1
    end
  else
    last_pick = nil
    pack_used[obj.o_packch - 97] = false
    detach(pack, obj)
  end
  return nobj
end
function pack_char()
  local i = 0
  while pack_used[i] do i = i + 1 end
  pack_used[i] = true
  return i + 97
end
function inventory(list, type)
  n_objs = 0
  while list ~= nil do
    if not (type ~= 0 and type ~= list.o_type and not (type == CALLABLE and list.o_type ~= FOOD and list.o_type ~= AMULET)
            and not (type == R_OR_S and (list.o_type == RING or list.o_type == STICK))) then
      n_objs = n_objs + 1
      local inv_temp = sprintf("%c) %%s", list.o_packch)
      msg_esc = true
      if add_line(inv_temp, inv_name(list, false)) == ESCAPE then
        msg_esc = false
        msg("")
        return true
      end
      msg_esc = false
    end
    list = list.l_next
  end
  if n_objs == 0 then
    if terse then msg(type == 0 and "empty handed" or "nothing appropriate")
    else msg(type == 0 and "you are empty handed" or "you don't have anything appropriate") end
    return false
  end
  end_line()
  return true
end
function pick_up(c)
  if on(player, ISLEVIT) then return end
  local obj = find_obj(hero.y, hero.x)
  if move_on then
    move_msg(obj)
  elseif c == GOLD then
    if obj == nil then return end
    money(obj.o_arm)
    detach(lvl_obj, obj)
    discard(obj)
    player.t_room.r_goldval = 0
  else
    add_pack(nil, false)
  end
end
function move_msg(obj)
  if not terse then addmsg("you ") end
  msg("moved onto %s", inv_name(obj, true))
end
function picky_inven()
  if pack.h == nil then
    msg("you aren't carrying anything")
  elseif pack.h.l_next == nil then
    msg("a) %s", inv_name(pack.h, false))
  else
    msg(terse and "item: " or "which item do you wish to inventory: ")
    mpos = 0
    ui_item_type = 0
    local mch = readchar("item")
    if mch == ESCAPE then msg(""); return end
    local obj = pack.h
    while obj ~= nil do
      if mch == obj.o_packch then msg("%c) %s", mch, inv_name(obj, false)); return end
      obj = obj.l_next
    end
    msg("'%s' not in pack", unctrl(mch))
  end
end
function get_item(purpose, type)
  if pack.h == nil then
    msg("you aren't carrying anything")
  elseif again then
    if last_pick then return last_pick else msg("you ran out") end
  else
    while true do
      if not terse then addmsg("which object do you want to ") end
      addmsg(purpose)
      if terse then addmsg(" what") end
      msg("? (* for list): ")
      ui_item_type = type
      local c = readchar("item")
      mpos = 0
      if c == ESCAPE then
        reset_last()
        after = false
        msg("")
        return nil
      end
      n_objs = 1
      if c == 42 then
        mpos = 0
        if not inventory(pack.h, type) then
          after = false
          return nil
        end
      else
        local obj = pack.h
        while obj ~= nil do
          if obj.o_packch == c then break end
          obj = obj.l_next
        end
        if obj == nil then msg("'%s' is not a valid item", unctrl(c)) else return obj end
      end
    end
  end
  return nil
end
function money(value)
  purse = purse + value
  mvaddch(hero.y, hero.x, floor_ch())
  PCH[pidx(hero.y, hero.x)] = ((player.t_room.r_flags & ISGONE) ~= 0) and PASSAGE or FLOOR
  if value > 0 then
    if not terse then addmsg("you found ") end
    msg("%d gold pieces", value)
  end
end
function floor_ch()
  if (player.t_room.r_flags & ISGONE) ~= 0 then return PASSAGE end
  return show_floor() and FLOOR or 32
end
function floor_at()
  local c = chat(hero.y, hero.x)
  if c == FLOOR then c = floor_ch() end
  return c
end
function reset_last()
  last_comm = l_last_comm
  last_dir = l_last_dir
  last_pick = l_last_pick
end
