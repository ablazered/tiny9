DRAGONSHOT = 5
local ch_ret = { x = 0, y = 0 }
local this_c = { x = 0, y = 0 }
function runners()
  local tp = mlist.h
  local orig_pos = { x = 0, y = 0 }
  while tp ~= nil do
    local nxt = tp.l_next
    if not on(tp, ISHELD) and on(tp, ISRUN) then
      setc(orig_pos, tp.t_pos)
      local wastarget = on(tp, ISTARGET)
      if move_monst(tp) ~= -1 then
        if on(tp, ISFLY) and dist_cp(hero, tp.t_pos) >= 3 then move_monst(tp) end
        if wastarget and not ce(orig_pos, tp.t_pos) then
          tp.t_flags = tp.t_flags & ~ISTARGET
          to_death = false
        end
      end
    end
    tp = nxt
  end
  if has_hit then
    endmsg()
    has_hit = false
  end
end
function move_monst(tp)
  if not on(tp, ISSLOW) or tp.t_turn then
    if do_chase(tp) == -1 then return -1 end
  end
  if on(tp, ISHASTE) then
    if do_chase(tp) == -1 then return -1 end
  end
  tp.t_turn = not tp.t_turn
  return 0
end
function relocate(th, new_loc)
  if not ce(new_loc, th.t_pos) then
    mvaddch(th.t_pos.y, th.t_pos.x, th.t_oldch)
    th.t_room = roomin(new_loc)
    set_oldch(th, new_loc)
    local oroom = th.t_room
    PMO[pidx(th.t_pos.y, th.t_pos.x)] = nil
    if oroom ~= th.t_room then th.t_dest = find_dest(th) end
    th.t_pos = copyc(new_loc)
    PMO[pidx(new_loc.y, new_loc.x)] = th
  end
  move(new_loc.y, new_loc.x)
  if see_monst(th) then
    addch(th.t_disguise)
  elseif on(player, SEEMONST) then
    standout()
    addch(th.t_type)
    standend()
  end
end
function do_chase(th)
  local mindist, stoprun = 32767, false
  local rer = th.t_room
  if on(th, ISGREED) and rer.r_goldval == 0 then th.t_dest = hero end
  local ree
  if th.t_dest == hero then ree = player.t_room else ree = roomin(th.t_dest) end
  local door = (chat(th.t_pos.y, th.t_pos.x) == DOOR)
  while true do
    if rer ~= ree then
      for k = 0, rer.r_nexits - 1 do
        local cp = rer.r_exit[k]
        local curdist = dist_cp(th.t_dest, cp)
        if curdist < mindist then
          setc(this_c, cp)
          mindist = curdist
        end
      end
      if door then
        rer = passages[flat(th.t_pos.y, th.t_pos.x) & F_PNUM]
        door = false
      else break end
    else
      setc(this_c, th.t_dest)
      if th.t_type == 68 and (th.t_pos.y == hero.y or th.t_pos.x == hero.x or abs(th.t_pos.y - hero.y) == abs(th.t_pos.x - hero.x))
         and dist_cp(th.t_pos, hero) <= BOLT_LENGTH * BOLT_LENGTH and not on(th, ISCANC) and rnd(DRAGONSHOT) == 0 then
        delta.y = sign(hero.y - th.t_pos.y)
        delta.x = sign(hero.x - th.t_pos.x)
        if has_hit then endmsg() end
        fire_bolt(th.t_pos, delta, "flame")
        running = false
        count = 0
        quiet = 0
        if to_death and not on(th, ISTARGET) then
          to_death = false
          kamikaze = false
        end
        return 0
      end
      break
    end
  end
  if not chase(th, this_c) then
    if ce(this_c, hero) then
      return attack(th)
    elseif ce(this_c, th.t_dest) then
      local obj = lvl_obj.h
      while obj ~= nil do
        if th.t_dest == obj.o_pos then
          detach(lvl_obj, obj)
          attach(th.t_pack, obj)
          PCH[pidx(obj.o_pos.y, obj.o_pos.x)] = ((th.t_room.r_flags & ISGONE) ~= 0) and PASSAGE or FLOOR
          th.t_dest = find_dest(th)
          break
        end
        obj = obj.l_next
      end
      if th.t_type ~= 70 then stoprun = true end        -- 'F'
    end
  else
    if th.t_type == 70 then return 0 end
  end
  relocate(th, ch_ret)
  if stoprun and ce(th.t_pos, th.t_dest) then th.t_flags = th.t_flags & ~ISRUN end
  return 0
end
function set_oldch(tp, cp)
  if ce(tp.t_pos, cp) then return end
  local sch = tp.t_oldch
  tp.t_oldch = mvinch(cp.y, cp.x)
  if not on(player, ISBLIND) then
    if (sch == FLOOR or tp.t_oldch == FLOOR) and (tp.t_room.r_flags & ISDARK) ~= 0 then tp.t_oldch = 32
    elseif dist_cp(cp, hero) <= LAMPDIST and see_floor then tp.t_oldch = chat(cp.y, cp.x) end
  end
end
function see_monst(mp)
  if on(player, ISBLIND) then return false end
  if on(mp, ISINVIS) and not on(player, CANSEE) then return false end
  local y, x = mp.t_pos.y, mp.t_pos.x
  if dist(y, x, hero.y, hero.x) < LAMPDIST then
    if y ~= hero.y and x ~= hero.x and not step_ok(chat(y, hero.x)) and not step_ok(chat(hero.y, x)) then return false end
    return true
  end
  if mp.t_room ~= player.t_room then return false end
  return (mp.t_room.r_flags & ISDARK) == 0
end
function runto(runner)
  local tp = moat(runner.y, runner.x)
  tp.t_flags = tp.t_flags | ISRUN
  tp.t_flags = tp.t_flags & ~ISHELD
  tp.t_dest = find_dest(tp)
end
function chase(tp, ee)
  local er = tp.t_pos
  local plcnt = 1
  local curdist
  if (on(tp, ISHUH) and rnd(5) ~= 0) or (tp.t_type == 80 and rnd(5) == 0) or (tp.t_type == 66 and rnd(2) == 0) then      -- 'P' 'B'
    setc(ch_ret, rndmove(tp))
    curdist = dist_cp(ch_ret, ee)
    if rnd(20) == 0 then tp.t_flags = tp.t_flags & ~ISHUH end
  else
    curdist = dist_cp(er, ee)
    setc(ch_ret, er)
    local ey = er.y + 1
    if ey >= NUMLINES - 1 then ey = NUMLINES - 2 end
    local ex = er.x + 1
    if ex >= NUMCOLS then ex = NUMCOLS - 1 end
    local tryp = { x = 0, y = 0 }
    for x = er.x - 1, ex do
      if x >= 0 then
        tryp.x = x
        for y = er.y - 1, ey do
          tryp.y = y
          if diag_ok(er, tryp) then
            local c = winat(y, x)
            if step_ok(c) then
              local skip = false
              if c == SCROLL then
                local obj = lvl_obj.h
                while obj ~= nil do
                  if y == obj.o_pos.y and x == obj.o_pos.x then break end
                  obj = obj.l_next
                end
                if obj ~= nil and obj.o_which == S_SCARE then skip = true end
              end
              if not skip then
                local o2 = moat(y, x)
                if o2 ~= nil and o2.t_type == 88 then skip = true end      -- 'X'
              end
              if not skip then
                local thisdist = dist(y, x, ee.y, ee.x)
                if thisdist < curdist then
                  plcnt = 1
                  setc(ch_ret, tryp)
                  curdist = thisdist
                elseif thisdist == curdist then
                  plcnt = plcnt + 1
                  if rnd(plcnt) == 0 then
                    setc(ch_ret, tryp)
                    curdist = thisdist
                  end
                end
              end
            end
          end
        end
      end
    end
  end
  return curdist ~= 0 and not ce(ch_ret, hero)
end
