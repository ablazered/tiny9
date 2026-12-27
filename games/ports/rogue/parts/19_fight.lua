local h_names = { [0] = " scored an excellent hit on ", " hit ", " have injured ", " swing and hit ", " scored an excellent hit on ", " hit ", " has injured ", " swings and hits " }
local m_names = { [0] = " miss", " swing and miss", " barely miss", " don't hit", " misses", " swings and misses", " barely misses", " doesn't hit" }
str_plus = { [0] = -7, -6, -5, -4, -3, -2, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3 }     -- adjustments to hit due to strength
add_dam = { [0] = -7, -6, -5, -4, -3, -2, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 3, 3, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6 }

function fight(mp, weap, thrown)
  local tp = moat(mp.y, mp.x)
  count = 0
  quiet = 0
  runto(mp)
  if tp.t_type == 88 and tp.t_disguise ~= 88 and not on(player, ISBLIND) then
    tp.t_disguise = 88
    if on(player, ISHALU) then mvaddch(tp.t_pos.y, tp.t_pos.x, rnd(26) + 65) end
    msg(choose_str("heavy!  That's a nasty critter!", "wait!  That's a xeroc!"))
    if not thrown then return false end
  end
  local mname = set_mname(tp)
  local did_hit = false
  has_hit = terse and not to_death
  if roll_em(player, tp, weap, thrown) then
    did_hit = false
    if thrown then thunk(weap, mname, terse) else hit(nil, mname, terse) end
    if on(player, CANHUH) then
      did_hit = true
      tp.t_flags = tp.t_flags | ISHUH
      player.t_flags = player.t_flags & ~CANHUH
      endmsg()
      has_hit = false
      msg("your hands stop glowing %s", pick_color("red"))
    end
    if tp.t_stats.s_hpt <= 0 then killed(tp, true)
    elseif did_hit and not on(player, ISBLIND) then msg("%s appears confused", mname) end
    did_hit = true
  else
    if thrown then bounce(weap, mname, terse) else miss(nil, mname, terse) end
  end
  return did_hit
end
function attack(mp)
  running = false
  count = 0
  quiet = 0
  if to_death and not on(mp, ISTARGET) then
    to_death = false
    kamikaze = false
  end
  if mp.t_type == 88 and mp.t_disguise ~= 88 and not on(player, ISBLIND) then
    mp.t_disguise = 88
    if on(player, ISHALU) then mvaddch(mp.t_pos.y, mp.t_pos.x, rnd(26) + 65) end
  end
  local mname = set_mname(mp)
  local oldhp = pstats.s_hpt
  local gone = false
  if roll_em(mp, player, nil, false) then
    if mp.t_type ~= 73 then
      if has_hit then addmsg(".  ") end
      hit(mname, nil, false)
    elseif has_hit then endmsg() end
    has_hit = false
    if pstats.s_hpt <= 0 then
      death(mp.t_type)
    elseif not kamikaze then
      oldhp = oldhp - pstats.s_hpt
      if oldhp > max_hit then max_hit = oldhp end
      if pstats.s_hpt <= max_hit then to_death = false end
    end
    if not on(mp, ISCANC) then
      local t = mp.t_type
      if t == 65 then                                    -- 'A'
        rust_armor(cur_armor)
      elseif t == 73 then
        player.t_flags = player.t_flags & ~ISRUN
        if no_command == 0 then
          addmsg("you are frozen")
          if not terse then addmsg(" by the %s", mname) end
          endmsg()
        end
        no_command = no_command + rnd(2) + 2
        if no_command > BORE_LEVEL then death(104) end   -- 'h'
      elseif t == 82 then                                -- 'R'
        if not save(VS_POISON) then
          if not ISWEARING(R_SUSTSTR) then
            chg_str(-1)
            if not terse then msg("you feel a bite in your leg and now feel weaker") else msg("a bite has weakened you") end
          elseif not to_death then
            if not terse then msg("a bite momentarily weakens you") else msg("bite has no effect") end
          end
        end
      elseif t == 87 or t == 86 then                     -- 'W' 'V'
        if rnd(100) < ((t == 87) and 15 or 30) then
          local fewer
          if t == 87 then
            if pstats.s_exp == 0 then death(87) end
            pstats.s_lvl = pstats.s_lvl - 1
            if pstats.s_lvl == 0 then
              pstats.s_exp = 0
              pstats.s_lvl = 1
            else
              pstats.s_exp = e_levels[pstats.s_lvl - 1] + 1
            end
            fewer = roll(1, 10)
          else
            fewer = roll(1, 3)
          end
          pstats.s_hpt = pstats.s_hpt - fewer
          player.t_stats.s_maxhp = player.t_stats.s_maxhp - fewer
          if pstats.s_hpt <= 0 then pstats.s_hpt = 1 end
          if max_hp() <= 0 then death(t) end
          msg("you suddenly feel weaker")
        end
      elseif t == 70 then                                -- 'F'
        player.t_flags = player.t_flags | ISHELD
        vf_hit = vf_hit + 1
        monsters[5].m_stats.s_dmg = sprintf("%dx1", vf_hit)
        pstats.s_hpt = pstats.s_hpt - 1
        if pstats.s_hpt <= 0 then death(70) end
      elseif t == 76 then                                -- 'L'
        local lastpurse = purse
        purse = purse - GOLDCALC()
        if not save(VS_MAGIC) then purse = purse - (GOLDCALC() + GOLDCALC() + GOLDCALC() + GOLDCALC()) end
        if purse < 0 then purse = 0 end
        remove_mon(mp.t_pos, mp, false)
        gone = true
        if purse ~= lastpurse then msg("your purse feels lighter") end
      elseif t == 78 then                                -- 'N'
        local steal = nil
        local nobj = 0
        local obj = pack.h
        while obj ~= nil do
          if obj ~= cur_armor and obj ~= cur_weapon and obj ~= cur_ring[LEFT] and obj ~= cur_ring[RIGHT] and is_magic(obj) then
            nobj = nobj + 1
            if rnd(nobj) == 0 then steal = obj end
          end
          obj = obj.l_next
        end
        if steal ~= nil then
          remove_mon(mp.t_pos, moat(mp.t_pos.y, mp.t_pos.x), false)
          gone = true
          leave_pack(steal, false, false)
          msg("she stole %s!", inv_name(steal, true))
          discard(steal)
        end
      end
    end
  elseif mp.t_type ~= 73 then
    if has_hit then
      addmsg(".  ")
      has_hit = false
    end
    if mp.t_type == 70 then
      pstats.s_hpt = pstats.s_hpt - vf_hit
      if pstats.s_hpt <= 0 then death(mp.t_type) end
    end
    miss(mname, nil, false)
  end
  if fight_flush and not to_death then flush_type() end
  count = 0
  status()
  if gone then return -1 end
  return 0
end
local tbuf = "the "
function set_mname(tp)
  local mname
  if not see_monst(tp) and not on(player, SEEMONST) then
    return terse and "it" or "something"
  elseif on(player, ISHALU) then
    move(tp.t_pos.y, tp.t_pos.x)
    local c = inch()
    if not isupper(c) then c = rnd(26) else c = c - 65 end
    mname = monsters[c].m_name
  else
    mname = monsters[tp.t_type - 65].m_name
  end
  return "the " .. mname
end
