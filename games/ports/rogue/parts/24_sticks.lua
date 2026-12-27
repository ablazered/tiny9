function fix_stick(cur)
  if ws_type[cur.o_which] == "staff" then cur.o_damage = "2x3" else cur.o_damage = "1x1" end
  cur.o_hurldmg = "1x1"
  if cur.o_which == WS_LIGHT then cur.o_arm = rnd(10) + 10 else cur.o_arm = rnd(5) + 3 end      -- o_arm holds the number of charges.
end
local zbolt = { o_type = 0, o_pos = { x = 0, y = 0 }, o_launch = 0, o_damage = "", o_hurldmg = "", o_hplus = 0, o_dplus = 0, o_flags = 0, o_which = 0, o_count = 0 }
function do_zap()
  local obj = get_item("zap with", STICK)
  if obj == nil then return end
  if obj.o_type ~= STICK then
    after = false
    msg("you can't zap with that!")
    return
  end
  if obj.o_arm == 0 then
    msg("nothing happens")
    return
  end
  local w = obj.o_which
  if w == WS_LIGHT then
    ws_info[WS_LIGHT].oi_know = true
    if (player.t_room.r_flags & ISGONE) ~= 0 then
      msg("the corridor glows and then fades")
    else
      player.t_room.r_flags = player.t_room.r_flags & ~ISDARK
      enter_room(hero)
      addmsg("the room is lit")
      if not terse then addmsg(" by a shimmering %s light", pick_color("blue")) end
      endmsg()
    end
  elseif w == WS_DRAIN then
    if pstats.s_hpt < 2 then
      msg("you are too weak to use it")
      return
    else
      drain()
    end
  elseif w == WS_INVIS or w == WS_POLYMORPH or w == WS_TELAWAY or w == WS_TELTO or w == WS_CANCEL then
    local y, x = hero.y, hero.x
    while step_ok(winat(y, x)) do
      y = y + delta.y
      x = x + delta.x
    end
    local tp = moat(y, x)
    if tp ~= nil then
      local monster = tp.t_type
      if monster == 70 then player.t_flags = player.t_flags & ~ISHELD end
      if w == WS_INVIS then
        tp.t_flags = tp.t_flags | ISINVIS
        if cansee(y, x) then mvaddch(y, x, tp.t_oldch) end
      elseif w == WS_POLYMORPH then
        local pp = tp.t_pack
        detach(mlist, tp)
        if see_monst(tp) then mvaddch(y, x, chat(y, x)) end
        local oldch = tp.t_oldch
        delta.y = y
        delta.x = x
        monster = rnd(26) + 65
        new_monster(tp, monster, delta)
        if see_monst(tp) then mvaddch(y, x, monster) end
        tp.t_oldch = oldch
        tp.t_pack = pp
        ws_info[WS_POLYMORPH].oi_know = ws_info[WS_POLYMORPH].oi_know or see_monst(tp)
      elseif w == WS_CANCEL then
        tp.t_flags = tp.t_flags | ISCANC
        tp.t_flags = tp.t_flags & ~(ISINVIS | CANHUH)
        tp.t_disguise = tp.t_type
        if see_monst(tp) then mvaddch(y, x, tp.t_disguise) end
      else
        local new_pos = { x = 0, y = 0 }
        if w == WS_TELAWAY then
          repeat find_floor(nil, new_pos, false, true) until not ce(new_pos, hero)
        else
          new_pos.y = hero.y + delta.y
          new_pos.x = hero.x + delta.x
        end
        tp.t_dest = hero
        tp.t_flags = tp.t_flags | ISRUN
        relocate(tp, new_pos)
      end
    end
  elseif w == WS_MISSILE then
    ws_info[WS_MISSILE].oi_know = true
    zbolt.o_type = 42
    zbolt.o_hurldmg = "1x4"
    zbolt.o_hplus = 100
    zbolt.o_dplus = 1
    zbolt.o_flags = ISMISL
    if cur_weapon ~= nil then zbolt.o_launch = cur_weapon.o_which end
    do_motion(zbolt, delta.y, delta.x)
    local tp = moat(zbolt.o_pos.y, zbolt.o_pos.x)
    if tp ~= nil and not save_throw(VS_MAGIC, tp) then
      hit_monster(zbolt.o_pos.y, zbolt.o_pos.x, zbolt)
    elseif terse then
      msg("missle vanishes")
    else
      msg("the missle vanishes with a puff of smoke")
    end
  elseif w == WS_HASTE_M or w == WS_SLOW_M then
    local y, x = hero.y, hero.x
    while step_ok(winat(y, x)) do
      y = y + delta.y
      x = x + delta.x
    end
    local tp = moat(y, x)
    if tp ~= nil then
      if w == WS_HASTE_M then
        if on(tp, ISSLOW) then tp.t_flags = tp.t_flags & ~ISSLOW else tp.t_flags = tp.t_flags | ISHASTE end
      else
        if on(tp, ISHASTE) then tp.t_flags = tp.t_flags & ~ISHASTE else tp.t_flags = tp.t_flags | ISSLOW end
        tp.t_turn = true
      end
      delta.y = y
      delta.x = x
      runto(delta)
    end
  elseif w == WS_ELECT or w == WS_FIRE or w == WS_COLD then
    local name
    if w == WS_ELECT then name = "bolt" elseif w == WS_FIRE then name = "flame" else name = "ice" end
    fire_bolt(hero, delta, name)
    ws_info[w].oi_know = true
  end
  obj.o_arm = obj.o_arm - 1
end
function drain()
  local corp
  if chat(hero.y, hero.x) == DOOR then corp = passages[flat(hero.y, hero.x) & F_PNUM] end
  local inpass = (player.t_room.r_flags & ISGONE) ~= 0
  local drainee = {}
  local mp = mlist.h
  while mp ~= nil do
    if mp.t_room == player.t_room or mp.t_room == corp or
       (inpass and chat(mp.t_pos.y, mp.t_pos.x) == DOOR and passages[flat(mp.t_pos.y, mp.t_pos.x) & F_PNUM] == player.t_room) then
      drainee[#drainee + 1] = mp
    end
    mp = mp.l_next
  end
  local cnt = #drainee
  if cnt == 0 then
    msg("you have a tingling feeling")
    return
  end
  pstats.s_hpt = div(pstats.s_hpt, 2)
  cnt = div(pstats.s_hpt, cnt)
  for _, m in ipairs(drainee) do
    m.t_stats.s_hpt = m.t_stats.s_hpt - cnt
    if m.t_stats.s_hpt <= 0 then killed(m, see_monst(m)) else runto(m.t_pos) end
  end
end
function fire_bolt(start, dir, name)
  local bolt = { o_type = WEAPON, o_which = FLAME, o_hurldmg = "6x6", o_hplus = 100, o_dplus = 0, o_damage = "", o_launch = NO_WEAPON, o_flags = 0,
                 o_pos = { x = 0, y = 0 }, o_count = 0 }
  weap_info[FLAME].oi_name = name
  local dirch = 0
  local s = dir.y + dir.x
  if s == 0 then dirch = 47
  elseif s == 1 or s == -1 then dirch = (dir.y == 0) and 45 or 124
  elseif s == 2 or s == -2 then dirch = 92 end
  local pos = copyc(start)
  local hit_hero = (start ~= hero)
  local used, changed = false, false
  local spotpos = {}
  local ci = 0
  while ci <= BOLT_LENGTH - 1 and not used do
    pos.y = pos.y + dir.y
    pos.x = pos.x + dir.x
    spotpos[ci] = copyc(pos)
    local c = winat(pos.y, pos.x)
    local isdef = false
    if c == DOOR and ce(hero, pos) then isdef = true end
    if not isdef and (c == DOOR or c == 124 or c == 45 or c == 32) then
      if not changed then hit_hero = not hit_hero end
      changed = false
      dir.y = -dir.y
      dir.x = -dir.x
      ci = ci - 1
      msg("the %s bounces", name)
    else
      local tp = moat(pos.y, pos.x)
      if not hit_hero and tp ~= nil then
        hit_hero = true
        changed = not changed
        tp.t_oldch = chat(pos.y, pos.x)
        if not save_throw(VS_MAGIC, tp) then
          bolt.o_pos = copyc(pos)
          used = true
          if tp.t_type == 68 and name == "flame" then
            addmsg("the flame bounces")
            if not terse then addmsg(" off the dragon") end
            endmsg()
          else
            hit_monster(pos.y, pos.x, bolt)
          end
        elseif c ~= 77 or tp.t_disguise == 77 then
          if start == hero then runto(pos) end
          if terse then msg("%s misses", name) else msg("the %s whizzes past %s", name, set_mname(tp)) end
        end
      elseif hit_hero and ce(pos, hero) then
        hit_hero = false
        changed = not changed
        if not save(VS_MAGIC) then
          pstats.s_hpt = pstats.s_hpt - roll(6, 6)
          if pstats.s_hpt <= 0 then
            if start == hero then death(98) else death(moat(start.y, start.x).t_type) end
          end
          used = true
          if terse then msg("the %s hits", name) else msg("you are hit by the %s", name) end
        else
          msg("the %s whizzes by you", name)
        end
      end
      mvaddch(pos.y, pos.x, dirch)
      refresh()
      delay(1)
    end
    ci = ci + 1
  end
  for k = 0, ci - 1 do mvaddch(spotpos[k].y, spotpos[k].x, chat(spotpos[k].y, spotpos[k].x)) end
end
function charge_str(obj)
  if (obj.o_flags & ISKNOW) == 0 then return ""
  elseif terse then return sprintf(" [%d]", obj.o_arm) end
  return sprintf(" [%d charges]", obj.o_arm)
end
