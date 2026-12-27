-- p_actions[type] = {flags, daemon, time, high, straight}. A nil message means the text in prbuf (potion of see invisible).
local p_actions = {}
function init_p_actions()
  p_actions = { [0] =
    { ISHUH, unconfuse, HUHDURATION, "what a tripy feeling!", "wait, what's going on here. Huh? What? Who?" },
    { ISHALU, come_down, SEEDURATION, "Oh, wow!  Everything seems so cosmic!", "Oh, wow!  Everything seems so cosmic!" },
    { 0 }, { 0 }, { CANSEE, unsee, SEEDURATION }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 },
    { ISBLIND, sight, SEEDURATION, "oh, bummer!  Everything is dark!  Help!", "a cloak of darkness falls around you" },
    { ISLEVIT, land, HEALTIME, "oh, wow!  You're floating in the air!", "you start to float in the air" } }
end
function quaff()
  local obj = get_item("quaff", POTION)
  if obj == nil then return end
  if obj.o_type ~= POTION then
    if not terse then msg("yuk! Why would you want to drink that?") else msg("that's undrinkable") end
    return
  end
  if obj == cur_weapon then cur_weapon = nil end
  local trip = on(player, ISHALU)
  local discardit = (obj.o_count == 1)
  leave_pack(obj, false, false)
  local w = obj.o_which
  if w == P_CONFUSE then
    do_pot(P_CONFUSE, not trip)
  elseif w == P_POISON then
    pot_info[P_POISON].oi_know = true
    if ISWEARING(R_SUSTSTR) then
      msg("you feel momentarily sick")
    else
      chg_str(-(rnd(3) + 1))
      msg("you feel very sick now")
      come_down()
    end
  elseif w == P_HEALING then
    pot_info[P_HEALING].oi_know = true
    pstats.s_hpt = pstats.s_hpt + roll(pstats.s_lvl, 4)
    if pstats.s_hpt > max_hp() then
      player.t_stats.s_maxhp = max_hp() + 1
      pstats.s_hpt = max_hp()
    end
    sight()
    msg("you begin to feel better")
  elseif w == P_STRENGTH then
    pot_info[P_STRENGTH].oi_know = true
    chg_str(1)
    msg("you feel stronger, now.  What bulging muscles!")
  elseif w == P_MFIND then
    player.t_flags = player.t_flags | SEEMONST
    fuse(turn_see, 1, HUHDURATION, AFTER)
    if not turn_see(false) then msg("you have a %s feeling for a moment, then it passes", choose_str("normal", "strange")) end
  elseif w == P_TFIND then
    local show = false
    if lvl_obj.h ~= nil then
      wclear(hw)
      local tp = lvl_obj.h
      while tp ~= nil do
        if is_magic(tp) then
          show = true
          wmove(hw, tp.o_pos.y, tp.o_pos.x)
          waddch(hw, MAGIC)
          pot_info[P_TFIND].oi_know = true
        end
        tp = tp.l_next
      end
      local mp = mlist.h
      while mp ~= nil do
        tp = mp.t_pack.h
        while tp ~= nil do
          if is_magic(tp) then
            show = true
            wmove(hw, mp.t_pos.y, mp.t_pos.x)
            waddch(hw, MAGIC)
          end
          tp = tp.l_next
        end
        mp = mp.l_next
      end
    end
    if show then
      pot_info[P_TFIND].oi_know = true
      show_win("You sense the presence of magic on this level.--More--")
    else
      msg("you have a %s feeling for a moment, then it passes", choose_str("normal", "strange"))
    end
  elseif w == P_LSD then
    if not trip then
      if on(player, SEEMONST) then turn_see(false) end
      start_daemon(visuals, 0, BEFORE)
      seenstairs = seen_stairs()
    end
    do_pot(P_LSD, true)
  elseif w == P_SEEINVIS then
    prbuf = sprintf("this potion tastes like %s juice", fruit)
    local show = on(player, CANSEE)
    do_pot(P_SEEINVIS, false)
    if not show then invis_on() end
    sight()
  elseif w == P_RAISE then
    pot_info[P_RAISE].oi_know = true
    msg("you suddenly feel much more skillful")
    raise_level()
  elseif w == P_XHEAL then
    pot_info[P_XHEAL].oi_know = true
    pstats.s_hpt = pstats.s_hpt + roll(pstats.s_lvl, 8)
    if pstats.s_hpt > max_hp() then
      if pstats.s_hpt > max_hp() + pstats.s_lvl + 1 then player.t_stats.s_maxhp = max_hp() + 1 end
      player.t_stats.s_maxhp = max_hp() + 1
      pstats.s_hpt = max_hp()
    end
    sight()
    come_down()
    msg("you begin to feel much better")
  elseif w == P_HASTE then
    pot_info[P_HASTE].oi_know = true
    after = false
    if add_haste(true) then msg("you feel yourself moving much faster") end
  elseif w == P_RESTORE then
    if ISRING(LEFT, R_ADDSTR) then pstats.s_str = add_str(pstats.s_str, -cur_ring[LEFT].o_arm) end
    if ISRING(RIGHT, R_ADDSTR) then pstats.s_str = add_str(pstats.s_str, -cur_ring[RIGHT].o_arm) end
    if pstats.s_str < max_stats.s_str then pstats.s_str = max_stats.s_str end
    if ISRING(LEFT, R_ADDSTR) then pstats.s_str = add_str(pstats.s_str, cur_ring[LEFT].o_arm) end
    if ISRING(RIGHT, R_ADDSTR) then pstats.s_str = add_str(pstats.s_str, cur_ring[RIGHT].o_arm) end
    msg("hey, this tastes great.  It make you feel warm all over")
  elseif w == P_BLIND then
    do_pot(P_BLIND, true)
  elseif w == P_LEVIT then
    do_pot(P_LEVIT, true)
  end
  status()
  call_it(pot_info[obj.o_which])
  if discardit then discard(obj) end
end
function is_magic(obj)
  local t = obj.o_type
  if t == ARMOR then return (obj.o_flags & ISPROT) ~= 0 or obj.o_arm ~= a_class[obj.o_which]
  elseif t == WEAPON then return obj.o_hplus ~= 0 or obj.o_dplus ~= 0
  elseif t == POTION or t == SCROLL or t == STICK or t == RING or t == AMULET then return true end
  return false
end
function invis_on()
  player.t_flags = player.t_flags | CANSEE
  local mp = mlist.h
  while mp ~= nil do
    if on(mp, ISINVIS) and see_monst(mp) and not on(player, ISHALU) then mvaddch(mp.t_pos.y, mp.t_pos.x, mp.t_disguise) end
    mp = mp.l_next
  end
end
function turn_see(turn_off)
  local add_new = 0
  local mp = mlist.h
  while mp ~= nil do
    move(mp.t_pos.y, mp.t_pos.x)
    local can_see = see_monst(mp)
    if turn_off and turn_off ~= 0 then
      if not can_see then addch(mp.t_oldch) end
    else
      if not can_see then standout() end
      if not on(player, ISHALU) then addch(mp.t_type) else addch(rnd(26) + 65) end
      if not can_see then
        standend()
        add_new = add_new + 1
      end
    end
    mp = mp.l_next
  end
  if turn_off and turn_off ~= 0 then player.t_flags = player.t_flags & ~SEEMONST else player.t_flags = player.t_flags | SEEMONST end
  return add_new ~= 0
end
function seen_stairs()
  move(stairs.y, stairs.x)
  if inch() == STAIRS then return true end
  if ce(hero, stairs) then return true end
  local tp = moat(stairs.y, stairs.x)
  if tp ~= nil then
    if see_monst(tp) and on(tp, ISRUN) then return true end
    if on(player, SEEMONST) and tp.t_oldch == STAIRS then return true end
  end
  return false
end
function raise_level()
  pstats.s_exp = e_levels[pstats.s_lvl - 1] + 1
  check_level()
end
function do_pot(type, knowit)
  local pp = p_actions[type]
  if not pot_info[type].oi_know then pot_info[type].oi_know = knowit end
  local t = spread(pp[3])
  if not on(player, pp[1]) then
    player.t_flags = player.t_flags | pp[1]
    fuse(pp[2], 0, t, AFTER)
    look(false)
  else
    lengthen(pp[2], t)
  end
  local hi, st = pp[4] or prbuf, pp[5] or prbuf
  msg(choose_str(hi, st))
end
