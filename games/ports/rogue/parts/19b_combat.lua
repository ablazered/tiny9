function swing(at_lvl, op_arm, wplus)
  local res = rnd(20)
  local need = (20 - at_lvl) - op_arm
  return res + wplus >= need
end
function roll_em(thatt, thdef, weap, hurl)
  local att, def = thatt.t_stats, thdef.t_stats
  local cp, dplus, hplus
  local did_hit = false
  if weap == nil then
    cp = att.s_dmg
    dplus = 0
    hplus = 0
  else
    hplus = weap.o_hplus
    dplus = weap.o_dplus
    if weap == cur_weapon then
      if ISRING(LEFT, R_ADDDAM) then dplus = dplus + cur_ring[LEFT].o_arm
      elseif ISRING(LEFT, R_ADDHIT) then hplus = hplus + cur_ring[LEFT].o_arm end
      if ISRING(RIGHT, R_ADDDAM) then dplus = dplus + cur_ring[RIGHT].o_arm
      elseif ISRING(RIGHT, R_ADDHIT) then hplus = hplus + cur_ring[RIGHT].o_arm end
    end
    cp = weap.o_damage
    if hurl then
      if (weap.o_flags & ISMISL) ~= 0 and cur_weapon ~= nil and cur_weapon.o_which == weap.o_launch then
        cp = weap.o_hurldmg
        hplus = hplus + cur_weapon.o_hplus
        dplus = dplus + cur_weapon.o_dplus
      elseif weap.o_launch < 0 then
        cp = weap.o_hurldmg
      end
    end
  end
  if not on(thdef, ISRUN) then hplus = hplus + 4 end
  local def_arm = def.s_arm
  if thdef == player then
    if cur_armor ~= nil then def_arm = cur_armor.o_arm end
    if ISRING(LEFT, R_PROTECT) then def_arm = def_arm - cur_ring[LEFT].o_arm end
    if ISRING(RIGHT, R_PROTECT) then def_arm = def_arm - cur_ring[RIGHT].o_arm end
  end
  local p = 1
  while cp ~= nil and p <= #cp do
    local ndice = atoi(cp:sub(p))
    local xi = cp:find("x", p, true)
    if xi == nil then break end
    p = xi + 1
    local nsides = atoi(cp:sub(p))
    if swing(att.s_lvl, def_arm, hplus + str_plus[att.s_str]) then
      local proll = roll(ndice, nsides)
      local damage = dplus + proll + add_dam[att.s_str]
      def.s_hpt = def.s_hpt - max(0, damage)
      did_hit = true
    end
    local si = cp:find("/", p, true)
    if si == nil then break end
    p = si + 1
  end
  return did_hit
end
local function prname(mname, upper)
  local t = mname == nil and "you" or mname
  if upper then t = string.upper(t:sub(1, 1)) .. t:sub(2) end
  return t
end
function thunk(weap, mname, noend)
  if to_death then return end
  if weap.o_type == WEAPON then addmsg("the %s hits ", weap_info[weap.o_which].oi_name) else addmsg("you hit ") end
  addmsg("%s", mname)
  if not noend then endmsg() end
end
function hit(er, ee, noend)
  if to_death then return end
  addmsg("%s", prname(er, true))
  local s
  if terse then s = " hit"
  else
    local i = rnd(4)
    if er ~= nil then i = i + 4 end
    s = h_names[i]
  end
  addmsg("%s", s)
  if not terse then addmsg("%s", prname(ee, false)) end
  if not noend then endmsg() end
end
function miss(er, ee, noend)
  if to_death then return end
  addmsg("%s", prname(er, true))
  local i
  if terse then i = 0 else i = rnd(4) end
  if er ~= nil then i = i + 4 end
  addmsg("%s", m_names[i])
  if not terse then addmsg(" %s", prname(ee, false)) end
  if not noend then endmsg() end
end
function bounce(weap, mname, noend)
  if to_death then return end
  if weap.o_type == WEAPON then addmsg("the %s misses ", weap_info[weap.o_which].oi_name) else addmsg("you missed ") end
  addmsg("%s", mname)
  if not noend then endmsg() end
end
function remove_mon(mp, tp, waskill)
  local obj = tp.t_pack.h
  while obj ~= nil do
    local nexti = obj.l_next
    obj.o_pos = copyc(tp.t_pos)
    detach(tp.t_pack, obj)
    if waskill then fall(obj, false) else discard(obj) end
    obj = nexti
  end
  PMO[pidx(mp.y, mp.x)] = nil
  mvaddch(mp.y, mp.x, tp.t_oldch)
  detach(mlist, tp)
  if on(tp, ISTARGET) then
    kamikaze = false
    to_death = false
    if fight_flush then flush_type() end
  end
  discard(tp)
end
function killed(tp, pr)
  pstats.s_exp = pstats.s_exp + tp.t_stats.s_exp
  if tp.t_type == 70 then                                -- 'F'
    player.t_flags = player.t_flags & ~ISHELD
    vf_hit = 0
    monsters[5].m_stats.s_dmg = "000x0"
  elseif tp.t_type == 76 then                            -- 'L'
    if fallpos(tp.t_pos, tp.t_room.r_gold) and level >= max_level then
      local gold = new_item()
      gold.o_type = GOLD
      gold.o_arm = GOLDCALC()
      if save(VS_MAGIC) then gold.o_arm = gold.o_arm + GOLDCALC() + GOLDCALC() + GOLDCALC() + GOLDCALC() end
      attach(tp.t_pack, gold)
    end
  end
  local mname = set_mname(tp)
  remove_mon(tp.t_pos, tp, true)
  if pr then
    if has_hit then
      addmsg(".  Defeated ")
      has_hit = false
    else
      if not terse then addmsg("you have ") end
      addmsg("defeated ")
    end
    msg(mname)
  end
  check_level()
  if fight_flush then flush_type() end
end
