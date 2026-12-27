TREAS_ROOM, MAXTREAS, MINTREAS, MAXTRIES = 20, 10, 2, 10
function new_level()
  player.t_flags = player.t_flags & ~ISHELD
  if level > max_level then max_level = level end
  for i = 0, MAXCOLS * MAXLINES - 1 do PCH[i] = 32; PFL[i] = F_REAL; PMO[i] = nil end
  clear()
  local tp = mlist.h
  while tp ~= nil do free_list(tp.t_pack); tp = tp.l_next end
  free_list(mlist)
  free_list(lvl_obj)
  do_rooms()
  do_passages()
  no_food = no_food + 1
  put_things()
  if rnd(10) < level then
    ntraps = rnd(div(level, 4)) + 1
    if ntraps > MAXTRAPS then ntraps = MAXTRAPS end
    local i = ntraps
    while i > 0 do
      i = i - 1
      repeat find_floor(nil, stairs, false, false) until chat(stairs.y, stairs.x) == FLOOR
      local pi = pidx(stairs.y, stairs.x)
      PFL[pi] = (PFL[pi] & ~F_REAL) | rnd(NTRAPS)
    end
  end
  find_floor(nil, stairs, false, false)
  PCH[pidx(stairs.y, stairs.x)] = STAIRS
  seenstairs = false
  tp = mlist.h
  while tp ~= nil do tp.t_room = roomin(tp.t_pos); tp = tp.l_next end
  find_floor(nil, hero, false, true)
  enter_room(hero)
  mvaddch(hero.y, hero.x, PLAYER)
  if on(player, SEEMONST) then turn_see(false) end
  if on(player, ISHALU) then visuals() end
end
function rnd_room()
  local rm
  repeat rm = rnd(MAXROOMS) until (rooms[rm].r_flags & ISGONE) == 0
  return rm
end
function put_things()
  if amulet and level < max_level then return end
  if rnd(TREAS_ROOM) == 0 then treas_room() end
  for i = 0, MAXOBJ - 1 do
    if rnd(100) < 36 then
      local obj = new_thing()
      attach(lvl_obj, obj)
      find_floor(nil, obj.o_pos, false, false)
      PCH[pidx(obj.o_pos.y, obj.o_pos.x)] = obj.o_type
    end
  end
  if level >= AMULETLEVEL and not amulet then
    local obj = new_item()
    attach(lvl_obj, obj)
    obj.o_hplus = 0
    obj.o_dplus = 0
    obj.o_damage = "0x0"
    obj.o_hurldmg = "0x0"
    obj.o_arm = 11
    obj.o_type = AMULET
    find_floor(nil, obj.o_pos, false, false)
    PCH[pidx(obj.o_pos.y, obj.o_pos.x)] = AMULET
  end
end
local tmp = { x = 0, y = 0 }
function treas_room()
  local rp = rooms[rnd_room()]
  local spots = (rp.r_max.y - 2) * (rp.r_max.x - 2) - MINTREAS
  if spots > (MAXTREAS - MINTREAS) then spots = MAXTREAS - MINTREAS end
  local nm = rnd(spots) + MINTREAS
  local num_monst = nm
  while nm > 0 do
    nm = nm - 1
    find_floor(rp, tmp, 2 * MAXTRIES, false)
    local tp = new_thing()
    tp.o_pos = copyc(tmp)
    attach(lvl_obj, tp)
    PCH[pidx(tmp.y, tmp.x)] = tp.o_type
  end
  nm = rnd(spots) + MINTREAS
  if nm < num_monst + 2 then nm = num_monst + 2 end
  spots = (rp.r_max.y - 2) * (rp.r_max.x - 2)
  if nm > spots then nm = spots end
  level = level + 1
  while nm > 0 do
    nm = nm - 1
    spots = 0
    if find_floor(rp, tmp, MAXTRIES, true) then
      local tp = new_item()
      new_monster(tp, randmonster(false), tmp)
      tp.t_flags = tp.t_flags | ISMEAN
      give_pack(tp)
    end
  end
  level = level - 1
end
