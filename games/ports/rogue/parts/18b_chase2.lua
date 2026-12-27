function roomin(cp)
  local fp = flat(cp.y, cp.x)
  if (fp & F_PASS) ~= 0 then return passages[fp & F_PNUM] end
  for i = 0, MAXROOMS - 1 do
    local rp = rooms[i]
    if cp.x <= rp.r_pos.x + rp.r_max.x and rp.r_pos.x <= cp.x and cp.y <= rp.r_pos.y + rp.r_max.y and rp.r_pos.y <= cp.y then return rp end
  end
  msg("in some bizarre place (%d, %d)", cp.y, cp.x)
  return nil
end
function diag_ok(sp, ep)
  if ep.x < 0 or ep.x >= NUMCOLS or ep.y <= 0 or ep.y >= NUMLINES - 1 then return false end
  if ep.x == sp.x or ep.y == sp.y then return true end
  return step_ok(chat(ep.y, sp.x)) and step_ok(chat(sp.y, ep.x))
end
local tpc = { x = 0, y = 0 }
function cansee(y, x)
  if on(player, ISBLIND) then return false end
  if dist(y, x, hero.y, hero.x) < LAMPDIST then
    if (flat(y, x) & F_PASS) ~= 0 then
      if y ~= hero.y and x ~= hero.x and not step_ok(chat(y, hero.x)) and not step_ok(chat(hero.y, x)) then return false end
    end
    return true
  end
  tpc.y = y
  tpc.x = x
  local rer = roomin(tpc)
  return rer == player.t_room and (rer.r_flags & ISDARK) == 0
end
function find_dest(tp)
  local prob = monsters[tp.t_type - 65].m_carry
  if prob <= 0 or tp.t_room == player.t_room or see_monst(tp) then return hero end
  local obj = lvl_obj.h
  while obj ~= nil do
    if not (obj.o_type == SCROLL and obj.o_which == S_SCARE) then
      if roomin(obj.o_pos) == tp.t_room and rnd(100) < prob then
        tp = mlist.h
        while tp ~= nil do
          if tp.t_dest == obj.o_pos then break end
          tp = tp.l_next
        end
        if tp == nil then return obj.o_pos end
      end
    end
    obj = obj.l_next
  end
  return hero
end
