function do_run(c) running = true; after = false; runch = c end
local function move_stuff(fl)
  mvaddch(hero.y, hero.x, floor_at())
  if (fl & F_PASS) ~= 0 and chat(oldpos.y, oldpos.x) == DOOR then leave_room(nh) end
  setc(hero, nh)
end
function do_move(dy, dx)
  firstmove = false
  if no_move ~= 0 then
    no_move = no_move - 1
    msg("you are still stuck in the bear trap")
    return
  end
  local first = true
  while true do
    if first and on(player, ISHUH) and rnd(5) ~= 0 then
      setc(nh, rndmove(player))
      if ce(nh, hero) then
        after = false
        running = false
        to_death = false
        return
      end
    else
      nh.y = hero.y + dy
      nh.x = hero.x + dx
    end
    first = false
    local c, fl = 0, 0
    local bound = false
    if nh.x < 0 or nh.x >= NUMCOLS or nh.y <= 0 or nh.y >= NUMLINES - 1 then
      bound = true
    else
      if not diag_ok(hero, nh) then
        after = false
        running = false
        return
      end
      if running and ce(hero, nh) then after = false; running = false end
      fl = flat(nh.y, nh.x)
      c = winat(nh.y, nh.x)
      if (fl & F_REAL) == 0 and c == FLOOR then
        if not on(player, ISLEVIT) then
          PCH[pidx(nh.y, nh.x)] = TRAP
          c = TRAP
          PFL[pidx(nh.y, nh.x)] = PFL[pidx(nh.y, nh.x)] | F_REAL
        end
      elseif on(player, ISHELD) and c ~= 70 then         -- 'F'
        msg("you are being held")
        return
      end
    end
    if bound or c == 32 or c == 124 or c == 45 then
      local restart = false
      if passgo and running and (player.t_room.r_flags & ISGONE) ~= 0 and not on(player, ISBLIND) then
        if runch == 104 or runch == 108 then             -- 'h' 'l'
          local b1 = hero.y ~= 1 and turn_ok(hero.y - 1, hero.x)
          local b2 = hero.y ~= NUMLINES - 2 and turn_ok(hero.y + 1, hero.x)
          if b1 ~= b2 then
            if b1 then runch = 107; dy = -1 else runch = 106; dy = 1 end
            dx = 0
            turnref()
            restart = true
          end
        elseif runch == 106 or runch == 107 then         -- 'j' 'k'
          local b1 = hero.x ~= 0 and turn_ok(hero.y, hero.x - 1)
          local b2 = hero.x ~= NUMCOLS - 1 and turn_ok(hero.y, hero.x + 1)
          if b1 ~= b2 then
            if b1 then runch = 104; dx = -1 else runch = 108; dx = 1 end
            dy = 0
            turnref()
            restart = true
          end
        end
      end
      if not restart then
        running = false
        after = false
        return
      end
    else
      if c == DOOR then
        running = false
        if (flat(hero.y, hero.x) & F_PASS) ~= 0 then enter_room(nh) end
        move_stuff(fl)
      elseif c == TRAP then
        c = be_trapped(nh)
        if c == T_DOOR or c == T_TELEP then return end
        move_stuff(fl)
      elseif c == PASSAGE then
        player.t_room = roomin(hero)
        move_stuff(fl)
      elseif c == FLOOR then
        if (fl & F_REAL) == 0 then be_trapped(hero) end
        move_stuff(fl)
      else
        if c == STAIRS then seenstairs = true end
        running = false
        if isupper(c) or moat(nh.y, nh.x) ~= nil then
          fight(nh, cur_weapon, false)
        else
          if c ~= STAIRS then take = c end
          move_stuff(fl)
        end
      end
      return
    end
  end
end
function turn_ok(y, x)
  local pi = pidx(y, x)
  return PCH[pi] == DOOR or (PFL[pi] & (F_REAL | F_PASS)) == (F_REAL | F_PASS)
end
function turnref()
  local pi = pidx(hero.y, hero.x)
  if (PFL[pi] & F_SEEN) == 0 then
    if jump then refresh() end
    PFL[pi] = PFL[pi] | F_SEEN
  end
end
function door_open(rp)
  if (rp.r_flags & ISGONE) == 0 then
    for y = rp.r_pos.y, rp.r_pos.y + rp.r_max.y - 1 do
      for x = rp.r_pos.x, rp.r_pos.x + rp.r_max.x - 1 do
        if isupper(winat(y, x)) then wake_monster(y, x) end
      end
    end
  end
end
function be_trapped(tc)
  if on(player, ISLEVIT) then return T_RUST end
  running = false
  count = 0
  local pi = pidx(tc.y, tc.x)
  PCH[pi] = TRAP
  local tr = PFL[pi] & F_TMASK
  PFL[pi] = PFL[pi] | F_SEEN
  if tr == T_DOOR then
    level = level + 1
    new_level()
    msg("you fell into a trap!")
  elseif tr == T_BEAR then
    no_move = no_move + spread(3)
    msg("you are caught in a bear trap")
  elseif tr == T_MYST then
    local k = rnd(11)
    if k == 0 then msg("you are suddenly in a parallel dimension")
    elseif k == 1 then msg("the light in here suddenly seems %s", rainbow[rnd(NCOLORS)])
    elseif k == 2 then msg("you feel a sting in the side of your neck")
    elseif k == 3 then msg("multi-colored lines swirl around you, then fade")
    elseif k == 4 then msg("a %s light flashes in your eyes", rainbow[rnd(NCOLORS)])
    elseif k == 5 then msg("a spike shoots past your ear!")
    elseif k == 6 then msg("%s sparks dance across your armor", rainbow[rnd(NCOLORS)])
    elseif k == 7 then msg("you suddenly feel very thirsty")
    elseif k == 8 then msg("you feel time speed up suddenly")
    elseif k == 9 then msg("time now seems to be going slower")
    elseif k == 10 then msg("you pack turns %s!", rainbow[rnd(NCOLORS)]) end
  elseif tr == T_SLEEP then
    no_command = no_command + spread(5)
    player.t_flags = player.t_flags & ~ISRUN
    msg("a strange white mist envelops you and you fall asleep")
  elseif tr == T_ARROW then
    if swing(pstats.s_lvl - 1, pstats.s_arm, 1) then
      pstats.s_hpt = pstats.s_hpt - roll(1, 6)
      if pstats.s_hpt <= 0 then
        msg("an arrow killed you")
        death(97)
      else
        msg("oh no! An arrow shot you")
      end
    else
      local arrow = new_item()
      init_weapon(arrow, ARROW)
      arrow.o_count = 1
      arrow.o_pos = copyc(hero)
      fall(arrow, false)
      msg("an arrow shoots past you")
    end
  elseif tr == T_TELEP then
    teleport()
    mvaddch(tc.y, tc.x, TRAP)
  elseif tr == T_DART then
    if not swing(pstats.s_lvl + 1, pstats.s_arm, 1) then
      msg("a small dart whizzes by your ear and vanishes")
    else
      pstats.s_hpt = pstats.s_hpt - roll(1, 4)
      if pstats.s_hpt <= 0 then
        msg("a poisoned dart killed you")
        death(100)
      end
      if not ISWEARING(R_SUSTSTR) and not save(VS_POISON) then chg_str(-1) end
      msg("a small dart just hit you in the shoulder")
    end
  elseif tr == T_RUST then
    msg("a gush of water hits you on the head")
    rust_armor(cur_armor)
  end
  flush_type()
  return tr
end
local ret = { x = 0, y = 0 }
function rndmove(who)
  local y = who.t_pos.y + rnd(3) - 1
  ret.y = y
  local x = who.t_pos.x + rnd(3) - 1
  ret.x = x
  if y == who.t_pos.y and x == who.t_pos.x then return ret end
  local bad = false
  if not diag_ok(who.t_pos, ret) then bad = true
  else
    local c = winat(y, x)
    if not step_ok(c) then bad = true
    elseif c == SCROLL then
      local obj = lvl_obj.h
      while obj ~= nil do
        if y == obj.o_pos.y and x == obj.o_pos.x then break end
        obj = obj.l_next
      end
      if obj ~= nil and obj.o_which == S_SCARE then bad = true end
    end
  end
  if bad then setc(ret, who.t_pos) end
  return ret
end
function rust_armor(arm)
  if arm == nil or arm.o_type ~= ARMOR or arm.o_which == LEATHER or arm.o_arm >= 9 then return end
  if (arm.o_flags & ISPROT) ~= 0 or ISWEARING(R_SUSTARM) then
    if not to_death then msg("the rust vanishes instantly") end
  else
    arm.o_arm = arm.o_arm + 1
    if not terse then msg("your armor appears to be weaker now. Oh my!") else msg("your armor weakens") end
  end
end
