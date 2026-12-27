local function C(s) local t = {}; for i = 1, #s do t[i - 1] = s:byte(i) end return t end
local lvl_mons = C("KEBSHIROZLCQANYFTWPXUMVGJD")
local wand_mons = C("KEBSH\0ROZ\0CQA\0Y\0TWP\0UMVGJ\0")
function randmonster(wander)
  local mons = wander and wand_mons or lvl_mons
  local d
  repeat
    d = level + (rnd(10) - 6)
    if d < 0 then d = rnd(5) end
    if d > 25 then d = rnd(5) + 21 end
  until mons[d] ~= 0
  return mons[d]
end
function new_monster(tp, type, cp)
  local lev_add = level - AMULETLEVEL
  if lev_add < 0 then lev_add = 0 end
  attach(mlist, tp)
  tp.t_type = type
  tp.t_disguise = type
  tp.t_pos = copyc(cp)
  move(cp.y, cp.x)
  tp.t_oldch = inch()
  tp.t_room = roomin(cp)
  PMO[pidx(cp.y, cp.x)] = tp
  local mp = monsters[tp.t_type - 65]
  tp.t_stats = { s_str = mp.m_stats.s_str, s_exp = 0, s_lvl = mp.m_stats.s_lvl + lev_add, s_arm = mp.m_stats.s_arm - lev_add,
                 s_hpt = 0, s_dmg = mp.m_stats.s_dmg, s_maxhp = 0 }
  tp.t_stats.s_hpt = roll(tp.t_stats.s_lvl, 8)
  tp.t_stats.s_maxhp = tp.t_stats.s_hpt
  tp.t_stats.s_exp = mp.m_stats.s_exp + lev_add * 10 + exp_add(tp)
  tp.t_flags = mp.m_flags
  if level > 29 then tp.t_flags = tp.t_flags | ISHASTE end
  tp.t_turn = true
  tp.t_pack = new_list()
  if ISWEARING(R_AGGR) then runto(cp) end
  if type == 88 then tp.t_disguise = rnd_thing() end
end
function exp_add(tp)
  local mod
  if tp.t_stats.s_lvl == 1 then mod = div(tp.t_stats.s_maxhp, 8) else mod = div(tp.t_stats.s_maxhp, 6) end
  if tp.t_stats.s_lvl > 9 then mod = mod * 20 elseif tp.t_stats.s_lvl > 6 then mod = mod * 4 end
  return mod
end
local wcp = { x = 0, y = 0 }
function wanderer()
  local tp = new_item()
  repeat find_floor(nil, wcp, false, true) until roomin(wcp) ~= player.t_room
  new_monster(tp, randmonster(true), wcp)
  if on(player, SEEMONST) then
    standout()
    if not on(player, ISHALU) then addch(tp.t_type) else addch(rnd(26) + 65) end
    standend()
  end
  runto(tp.t_pos)
end
function wake_monster(y, x)
  local tp = PMO[pidx(y, x)]
  local c = tp.t_type
  if not on(tp, ISRUN) and rnd(3) ~= 0 and on(tp, ISMEAN) and not on(tp, ISHELD) and not ISWEARING(R_STEALTH) and not on(player, ISLEVIT) then
    tp.t_dest = hero
    tp.t_flags = tp.t_flags | ISRUN
  end
  if c == 77 and not on(player, ISBLIND) and not on(player, ISHALU) and not on(tp, ISFOUND) and not on(tp, ISCANC) and on(tp, ISRUN) then   -- 'M' medusa
    local rp = player.t_room
    if (rp ~= nil and (rp.r_flags & ISDARK) == 0) or dist(y, x, hero.y, hero.x) < LAMPDIST then
      tp.t_flags = tp.t_flags | ISFOUND
      if not save(VS_MAGIC) then
        if on(player, ISHUH) then lengthen(unconfuse, spread(HUHDURATION)) else fuse(unconfuse, 0, spread(HUHDURATION), AFTER) end
        player.t_flags = player.t_flags | ISHUH
        local mname = set_mname(tp)
        addmsg("%s", mname)
        if mname ~= "it" then addmsg("'") end
        msg("s gaze has confused you")
      end
    end
  end
  if on(tp, ISGREED) and not on(tp, ISRUN) then
    tp.t_flags = tp.t_flags | ISRUN
    if player.t_room.r_goldval ~= 0 then tp.t_dest = player.t_room.r_gold else tp.t_dest = hero end
  end
  return tp
end
function give_pack(tp)
  if level >= max_level and rnd(100) < monsters[tp.t_type - 65].m_carry then attach(tp.t_pack, new_thing()) end
end
function save_throw(which, tp)
  local need = 14 + which - div(tp.t_stats.s_lvl, 2)
  return roll(1, 20) >= need
end
function save(which)
  if which == VS_MAGIC then
    if ISRING(LEFT, R_PROTECT) then which = which - cur_ring[LEFT].o_arm end
    if ISRING(RIGHT, R_PROTECT) then which = which - cur_ring[RIGHT].o_arm end
  end
  return save_throw(which, player)
end
