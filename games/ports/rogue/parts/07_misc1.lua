function on(thing, flag) return (thing.t_flags & flag) ~= 0 end
function ISRING(h, r) return cur_ring[h] ~= nil and cur_ring[h].o_which == r end
function ISWEARING(r) return ISRING(LEFT, r) or ISRING(RIGHT, r) end
function ISMULT(t) return t == POTION or t == SCROLL or t == FOOD end
function GOLDCALC() return rnd(50 + 10 * level) + 2 end

function look(wakeup)
  local passcount = 0
  local rp = player.t_room
  local sumhero, diffhero = 0, 0
  if not ce(oldpos, hero) then
    erase_lamp(oldpos, oldrp)
    setc(oldpos, hero)
    oldrp = rp
  end
  local ey, ex, sx, sy = hero.y + 1, hero.x + 1, hero.x - 1, hero.y - 1
  if door_stop and not firstmove and running then
    sumhero = hero.y + hero.x
    diffhero = hero.y - hero.x
  end
  local hpi = pidx(hero.y, hero.x)
  local pch, pfl = PCH[hpi], PFL[hpi]
  local blind = on(player, ISBLIND)
  for y = sy, ey do
    if y > 0 and y < NUMLINES - 1 then
      for x = sx, ex do
        local skip = false
        if x < 0 or x >= NUMCOLS then skip = true end
        if not skip and not blind and y == hero.y and x == hero.x then skip = true end
        local pi = pidx(y, x)
        local c = PCH[pi]
        if not skip and c == 32 then skip = true end
        local fp = PFL[pi]
        if not skip and pch ~= DOOR and c ~= DOOR and (pfl & F_PASS) ~= (fp & F_PASS) then skip = true end
        if not skip and ((fp & F_PASS) ~= 0 or c == DOOR) and ((pfl & F_PASS) ~= 0 or pch == DOOR) then
          if hero.x ~= x and hero.y ~= y and not step_ok(chat(y, hero.x)) and not step_ok(chat(hero.y, x)) then skip = true end
        end
        local tp
        if not skip then
          tp = PMO[pi]
          if tp == nil then
            c = trip_ch(y, x, c)
          elseif on(player, SEEMONST) and on(tp, ISINVIS) then
            if door_stop and not firstmove then running = false end
            skip = true
          else
            if wakeup then wake_monster(y, x) end
            if see_monst(tp) then
              if on(player, ISHALU) then c = rnd(26) + 65 else c = tp.t_disguise end
            end
          end
        end
        if not skip and blind and (y ~= hero.y or x ~= hero.x) then skip = true end
        if not skip then
          move(y, x)
          if (player.t_room.r_flags & ISDARK) ~= 0 and not see_floor and c == FLOOR then c = 32 end
          if tp ~= nil or c ~= inch() then addch(c) end
          if door_stop and not firstmove and running then
            local cont = false
            if runch == 104 then if x == ex then cont = true end                           -- runch is the ASCII code of a movement key: h, j, k, l, y, u, n or b.
            elseif runch == 106 then if y == sy then cont = true end
            elseif runch == 107 then if y == ey then cont = true end
            elseif runch == 108 then if x == sx then cont = true end
            elseif runch == 121 then if (y + x) - sumhero >= 1 then cont = true end
            elseif runch == 117 then if (y - x) - diffhero >= 1 then cont = true end
            elseif runch == 110 then if (y + x) - sumhero <= -1 then cont = true end
            elseif runch == 98 then if (y - x) - diffhero <= -1 then cont = true end end
            if not cont then
              if c == DOOR then
                if x == hero.x or y == hero.y then running = false end
              elseif c == PASSAGE then
                if x == hero.x or y == hero.y then passcount = passcount + 1 end
              elseif c == FLOOR or c == 124 or c == 45 or c == 32 then
              else running = false end
            end
          end
        end
      end
    end
  end
  if door_stop and not firstmove and passcount > 1 then running = false end
  if not running or not jump then mvaddch(hero.y, hero.x, PLAYER) end
end

function trip_ch(y, x, c)
  if on(player, ISHALU) and after then
    if c == FLOOR or c == 32 or c == PASSAGE or c == 45 or c == 124 or c == DOOR or c == TRAP then
    else
      if y ~= stairs.y or x ~= stairs.x or not seenstairs then c = rnd_thing() end
    end
  end
  return c
end

function erase_lamp(pos, rp)
  if not (see_floor and (rp.r_flags & (ISGONE | ISDARK)) == ISDARK and not on(player, ISBLIND)) then return end
  local ey, ex, sy = pos.y + 1, pos.x + 1, pos.y - 1
  for x = pos.x - 1, ex do
    for y = sy, ey do
      if not (y == hero.y and x == hero.x) then
        move(y, x)
        if inch() == FLOOR then addch(32) end
      end
    end
  end
end

function show_floor()
  if (player.t_room.r_flags & (ISGONE | ISDARK)) == ISDARK and not on(player, ISBLIND) then return see_floor end
  return true
end

function find_obj(y, x)
  local obj = lvl_obj.h
  while obj ~= nil do
    if obj.o_pos.y == y and obj.o_pos.x == x then return obj end
    obj = obj.l_next
  end
  return nil
end

function eat()
  local obj = get_item("eat", FOOD)
  if obj == nil then return end
  if obj.o_type ~= FOOD then
    if not terse then msg("ugh, you would get ill if you ate that") else msg("that's Inedible!") end
    return
  end
  if food_left < 0 then food_left = 0 end
  food_left = food_left + HUNGERTIME - 200 + rnd(400)
  if food_left > STOMACHSIZE then food_left = STOMACHSIZE end
  hungry_state = 0
  if obj == cur_weapon then cur_weapon = nil end
  if obj.o_which == 1 then
    msg("my, that was a yummy %s", fruit)
  elseif rnd(100) > 70 then
    pstats.s_exp = pstats.s_exp + 1
    msg("%s, this food tastes awful", choose_str("bummer", "yuk"))
    check_level()
  else
    msg("%s, that tasted good", choose_str("oh, wow", "yum"))
  end
  leave_pack(obj, false, false)
end

function check_level()
  local i = 0
  while e_levels[i] ~= 0 do
    if e_levels[i] > pstats.s_exp then break end
    i = i + 1
  end
  i = i + 1
  local olevel = pstats.s_lvl
  pstats.s_lvl = i
  if i > olevel then
    local add = roll(i - olevel, 10)
    player.t_stats.s_maxhp = player.t_stats.s_maxhp + add
    pstats.s_hpt = pstats.s_hpt + add
    msg("welcome to level %d", i)
  end
end

function add_str(v, amt)
  v = v + amt
  if v < 3 then v = 3 elseif v > 31 then v = 31 end
  return v
end
function chg_str(amt)
  if amt == 0 then return end
  pstats.s_str = add_str(pstats.s_str, amt)
  local comp = pstats.s_str
  if ISRING(LEFT, R_ADDSTR) then comp = add_str(comp, -cur_ring[LEFT].o_arm) end
  if ISRING(RIGHT, R_ADDSTR) then comp = add_str(comp, -cur_ring[RIGHT].o_arm) end
  if comp > max_stats.s_str then max_stats.s_str = comp end
end
