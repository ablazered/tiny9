function inv_name(obj, drop)
  local which = obj.o_which
  local pb
  local t = obj.o_type
  if t == POTION then pb = nameit(obj, "potion", p_colors[which], pot_info[which], nullstr)
  elseif t == RING then pb = nameit(obj, "ring", r_stones[which], ring_info[which], ring_num)
  elseif t == STICK then pb = nameit(obj, ws_type[which], ws_made[which], ws_info[which], charge_str)
  elseif t == SCROLL then
    if obj.o_count == 1 then pb = "A scroll " else pb = sprintf("%d scrolls ", obj.o_count) end
    local op = scr_info[which]
    if op.oi_know then pb = pb .. sprintf("of %s", op.oi_name)
    elseif op.oi_guess then pb = pb .. sprintf("called %s", op.oi_guess)
    else pb = pb .. sprintf("titled '%s'", s_names[which]) end
  elseif t == FOOD then
    if which == 1 then
      if obj.o_count == 1 then pb = sprintf("A%s %s", vowelstr(fruit), fruit) else pb = sprintf("%d %ss", obj.o_count, fruit) end
    else
      if obj.o_count == 1 then pb = "Some food" else pb = sprintf("%d rations of food", obj.o_count) end
    end
  elseif t == WEAPON then
    local sp = weap_info[which].oi_name
    if obj.o_count > 1 then pb = sprintf("%d ", obj.o_count) else pb = sprintf("A%s ", vowelstr(sp)) end
    if (obj.o_flags & ISKNOW) ~= 0 then pb = pb .. sprintf("%s %s", num(obj.o_hplus, obj.o_dplus, WEAPON), sp) else pb = pb .. sp end
    if obj.o_count > 1 then pb = pb .. "s" end
    if obj.o_label ~= nil then pb = pb .. sprintf(" called %s", obj.o_label) end
  elseif t == ARMOR then
    local sp = arm_info[which].oi_name
    if (obj.o_flags & ISKNOW) ~= 0 then
      pb = sprintf("%s %s [", num(a_class[which] - obj.o_arm, 0, ARMOR), sp)
      if not terse then pb = pb .. "protection " end
      pb = pb .. sprintf("%d]", 10 - obj.o_arm)
    else pb = sp end
    if obj.o_label ~= nil then pb = pb .. sprintf(" called %s", obj.o_label) end
  elseif t == AMULET then pb = "The Amulet of Yendor"
  elseif t == GOLD then pb = sprintf("%d Gold pieces", obj.o_arm) end
  if inv_describe then
    if obj == cur_armor then pb = pb .. " (being worn)" end
    if obj == cur_weapon then pb = pb .. " (weapon in hand)" end
    if obj == cur_ring[LEFT] then pb = pb .. " (on left hand)"
    elseif obj == cur_ring[RIGHT] then pb = pb .. " (on right hand)" end
  end
  local c = pb:byte(1)
  if drop and isupper(c) then pb = string.lower(pb:sub(1, 1)) .. pb:sub(2)
  elseif not drop and islower(c) then pb = string.upper(pb:sub(1, 1)) .. pb:sub(2) end
  prbuf = pb
  return pb
end
function drop()
  local c = chat(hero.y, hero.x)
  if c ~= FLOOR and c ~= PASSAGE then
    after = false
    msg("there is something there already")
    return
  end
  local obj = get_item("drop", 0)
  if obj == nil then return end
  if not dropcheck(obj) then return end
  obj = leave_pack(obj, true, not ISMULT(obj.o_type))
  attach(lvl_obj, obj)
  local pi = pidx(hero.y, hero.x)
  PCH[pi] = obj.o_type
  PFL[pi] = PFL[pi] | F_DROPPED
  obj.o_pos = copyc(hero)
  if obj.o_type == AMULET then amulet = false end
  msg("dropped %s", inv_name(obj, true))
end
function dropcheck(obj)
  if obj == nil then return true end
  if obj ~= cur_armor and obj ~= cur_weapon and obj ~= cur_ring[LEFT] and obj ~= cur_ring[RIGHT] then return true end
  if (obj.o_flags & ISCURSED) ~= 0 then
    msg("you can't.  It appears to be cursed")
    return false
  end
  if obj == cur_weapon then cur_weapon = nil
  elseif obj == cur_armor then
    waste_time()
    cur_armor = nil
  else
    cur_ring[obj == cur_ring[LEFT] and LEFT or RIGHT] = nil
    if obj.o_which == R_ADDSTR then chg_str(-obj.o_arm)
    elseif obj.o_which == R_SEEINVIS then unsee(); extinguish(unsee) end
  end
  return true
end
function new_thing()
  local cur = new_item()
  cur.o_hplus = 0
  cur.o_dplus = 0
  cur.o_damage = "0x0"
  cur.o_hurldmg = "0x0"
  cur.o_arm = 11
  cur.o_count = 1
  cur.o_group = 0
  cur.o_flags = 0
  local k
  if no_food > 3 then k = 2 else k = pick_one(things, NUMTHINGS) end
  if k == 0 then
    cur.o_type = POTION
    cur.o_which = pick_one(pot_info, MAXPOTIONS)
  elseif k == 1 then
    cur.o_type = SCROLL
    cur.o_which = pick_one(scr_info, MAXSCROLLS)
  elseif k == 2 then
    cur.o_type = FOOD
    no_food = 0
    if rnd(10) ~= 0 then cur.o_which = 0 else cur.o_which = 1 end
  elseif k == 3 then
    init_weapon(cur, pick_one(weap_info, MAXWEAPONS))
    local r = rnd(100)
    if r < 10 then
      cur.o_flags = cur.o_flags | ISCURSED
      cur.o_hplus = cur.o_hplus - (rnd(3) + 1)
    elseif r < 15 then
      cur.o_hplus = cur.o_hplus + rnd(3) + 1
    end
  elseif k == 4 then
    cur.o_type = ARMOR
    cur.o_which = pick_one(arm_info, MAXARMORS)
    cur.o_arm = a_class[cur.o_which]
    local r = rnd(100)
    if r < 20 then
      cur.o_flags = cur.o_flags | ISCURSED
      cur.o_arm = cur.o_arm + rnd(3) + 1
    elseif r < 28 then
      cur.o_arm = cur.o_arm - (rnd(3) + 1)
    end
  elseif k == 5 then
    cur.o_type = RING
    cur.o_which = pick_one(ring_info, MAXRINGS)
    local w = cur.o_which
    if w == R_ADDSTR or w == R_PROTECT or w == R_ADDHIT or w == R_ADDDAM then
      cur.o_arm = rnd(3)
      if cur.o_arm == 0 then
        cur.o_arm = -1
        cur.o_flags = cur.o_flags | ISCURSED
      end
    elseif w == R_AGGR or w == R_TELEPORT then
      cur.o_flags = cur.o_flags | ISCURSED
    end
  elseif k == 6 then
    cur.o_type = STICK
    cur.o_which = pick_one(ws_info, MAXSTICKS)
    fix_stick(cur)
  end
  return cur
end
function pick_one(info, nitems)
  local i = rnd(100)
  local k = 0
  while k < nitems do
    if i < info[k].oi_prob then break end
    k = k + 1
  end
  if k == nitems then k = 0 end
  return k
end
