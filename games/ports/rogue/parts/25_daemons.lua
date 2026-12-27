EMPTY, DAEMON = 0, -1
for i = 0, MAXDAEMONS - 1 do d_list[i] = { d_type = EMPTY, d_func = nil, d_arg = 0, d_time = 0 } end
local function d_slot()
  for i = 0, MAXDAEMONS - 1 do if d_list[i].d_type == EMPTY then return d_list[i] end end
  return nil
end
local function find_slot(func)
  for i = 0, MAXDAEMONS - 1 do
    local dev = d_list[i]
    if dev.d_type ~= EMPTY and func == dev.d_func then return dev end
  end
  return nil
end
function start_daemon(func, arg, type)
  local dev = d_slot()
  dev.d_type = type
  dev.d_func = func
  dev.d_arg = arg
  dev.d_time = DAEMON
end
function kill_daemon(func)
  local dev = find_slot(func)
  if dev == nil then return end
  dev.d_type = EMPTY
end
function do_daemons(flag)
  for i = 0, MAXDAEMONS - 1 do
    local dev = d_list[i]
    if dev.d_type == flag and dev.d_time == DAEMON then dev.d_func(dev.d_arg) end
  end
end
function fuse(func, arg, time, type)
  local wire = d_slot()
  wire.d_type = type
  wire.d_func = func
  wire.d_arg = arg
  wire.d_time = time
end
function lengthen(func, xtime)
  local wire = find_slot(func)
  if wire == nil then return end
  wire.d_time = wire.d_time + xtime
end
function extinguish(func)
  local wire = find_slot(func)
  if wire == nil then return end
  wire.d_type = EMPTY
end
function do_fuses(flag)
  for i = 0, MAXDAEMONS - 1 do
    local wire = d_list[i]
    if flag == wire.d_type and wire.d_time > 0 then
      wire.d_time = wire.d_time - 1
      if wire.d_time == 0 then
        wire.d_type = EMPTY
        wire.d_func(wire.d_arg)
      end
    end
  end
end

function doctor()
  local lv, ohp = pstats.s_lvl, pstats.s_hpt
  quiet = quiet + 1
  if lv < 8 then
    if quiet + (lv << 1) > 20 then pstats.s_hpt = pstats.s_hpt + 1 end
  elseif quiet >= 3 then
    pstats.s_hpt = pstats.s_hpt + rnd(lv - 7) + 1
  end
  if ISRING(LEFT, R_REGEN) then pstats.s_hpt = pstats.s_hpt + 1 end
  if ISRING(RIGHT, R_REGEN) then pstats.s_hpt = pstats.s_hpt + 1 end
  if ohp ~= pstats.s_hpt then
    if pstats.s_hpt > max_hp() then pstats.s_hpt = max_hp() end
    quiet = 0
  end
end
function swander() start_daemon(rollwand, 0, BEFORE) end
function rollwand()
  between = between + 1
  if between >= 4 then
    if roll(1, 6) == 4 then
      wanderer()
      kill_daemon(rollwand)
      fuse(swander, 0, spread(70), BEFORE)
    end
    between = 0
  end
end
function unconfuse()
  player.t_flags = player.t_flags & ~ISHUH
  msg("you feel less %s now", choose_str("trippy", "confused"))
end
function unsee()
  local th = mlist.h
  while th ~= nil do
    if on(th, ISINVIS) and see_monst(th) then mvaddch(th.t_pos.y, th.t_pos.x, th.t_oldch) end
    th = th.l_next
  end
  player.t_flags = player.t_flags & ~CANSEE
end
function sight()
  if on(player, ISBLIND) then
    extinguish(sight)
    player.t_flags = player.t_flags & ~ISBLIND
    if (player.t_room.r_flags & ISGONE) == 0 then enter_room(hero) end
    msg(choose_str("far out!  Everything is all cosmic again", "the veil of darkness lifts"))
  end
end
function nohaste()
  player.t_flags = player.t_flags & ~ISHASTE
  msg("you feel yourself slowing down")
end
function stomach()
  local orig_hungry = hungry_state
  if food_left <= 0 then
    local f = food_left
    food_left = food_left - 1
    if f < -STARVETIME then death(115) end               -- 's': death by starvation
    if no_command ~= 0 or rnd(5) ~= 0 then return end
    no_command = no_command + rnd(8) + 4
    hungry_state = 3
    if not terse then addmsg(choose_str("the munchies overpower your motor capabilities.  ", "you feel too weak from lack of food.  ")) end
    msg(choose_str("You freak out", "You faint"))
  else
    local oldfood = food_left
    food_left = food_left - (ring_eat(LEFT) + ring_eat(RIGHT) + 1 - B(amulet))
    if food_left < MORETIME and oldfood >= MORETIME then
      hungry_state = 2
      msg(choose_str("the munchies are interfering with your motor capabilites", "you are starting to feel weak"))
    elseif food_left < 2 * MORETIME and oldfood >= 2 * MORETIME then
      hungry_state = 1
      if terse then msg(choose_str("getting the munchies", "getting hungry"))
      else msg(choose_str("you are getting the munchies", "you are starting to get hungry")) end
    end
  end
  if hungry_state ~= orig_hungry then
    player.t_flags = player.t_flags & ~ISRUN
    running = false
    to_death = false
    count = 0
  end
end
function come_down()
  if not on(player, ISHALU) then return end
  kill_daemon(visuals)
  player.t_flags = player.t_flags & ~ISHALU
  if on(player, ISBLIND) then return end
  local tp = lvl_obj.h
  while tp ~= nil do
    if cansee(tp.o_pos.y, tp.o_pos.x) then mvaddch(tp.o_pos.y, tp.o_pos.x, tp.o_type) end
    tp = tp.l_next
  end
  local seemonst = on(player, SEEMONST)
  tp = mlist.h
  while tp ~= nil do
    move(tp.t_pos.y, tp.t_pos.x)
    if cansee(tp.t_pos.y, tp.t_pos.x) then
      if not on(tp, ISINVIS) or on(player, CANSEE) then addch(tp.t_disguise) else addch(chat(tp.t_pos.y, tp.t_pos.x)) end
    elseif seemonst then
      standout()
      addch(tp.t_type)
      standend()
    end
    tp = tp.l_next
  end
  msg("Everything looks SO boring now.")
end
function visuals()
  if not after or (running and jump) then return end
  local tp = lvl_obj.h
  while tp ~= nil do
    if cansee(tp.o_pos.y, tp.o_pos.x) then mvaddch(tp.o_pos.y, tp.o_pos.x, rnd_thing()) end
    tp = tp.l_next
  end
  if not seenstairs and cansee(stairs.y, stairs.x) then mvaddch(stairs.y, stairs.x, rnd_thing()) end
  local seemonst = on(player, SEEMONST)
  tp = mlist.h
  while tp ~= nil do
    move(tp.t_pos.y, tp.t_pos.x)
    if see_monst(tp) then
      if tp.t_type == 88 and tp.t_disguise ~= 88 then addch(rnd_thing()) else addch(rnd(26) + 65) end
    elseif seemonst then
      standout()
      addch(rnd(26) + 65)
      standend()
    end
    tp = tp.l_next
  end
end
function land()
  player.t_flags = player.t_flags & ~ISLEVIT
  msg(choose_str("bummer!  You've hit the ground", "you float gently to the ground"))
end
