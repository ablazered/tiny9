local countch, direction, newcount = 0, 0, false
function reset_command_statics() countch, direction, newcount = 0, 0, false end
local COUNTOK = {}
for _, c in ipairs({ 2, 8, 10, 11, 12, 14, 21, 25, 46, 97, 98, 104, 106, 107, 108, 109, 110, 113, 114, 115, 116, 117, 121, 122, 66, 67, 72, 73, 74, 75, 76, 78, 85, 89 }) do COUNTOK[c] = true end
local function run_cmd(c)                                -- Returns a key to dispatch again, or nil.
  if c == 44 then
    local obj = lvl_obj.h
    while obj ~= nil do
      if obj.o_pos.y == hero.y and obj.o_pos.x == hero.x then break end
      obj = obj.l_next
    end
    if obj ~= nil then
      if not levit_check() then pick_up(obj.o_type) end
    else
      if not terse then addmsg("there is ") end
      addmsg("nothing here")
      if not terse then addmsg(" to pick up") end
      endmsg()
    end
  elseif c == 33 then shell()
  elseif c == 104 then do_move(0, -1)
  elseif c == 106 then do_move(1, 0)
  elseif c == 107 then do_move(-1, 0)
  elseif c == 108 then do_move(0, 1)
  elseif c == 121 then do_move(-1, -1)
  elseif c == 117 then do_move(-1, 1)
  elseif c == 98 then do_move(1, -1)
  elseif c == 110 then do_move(1, 1)
  elseif c == 72 then do_run(104)
  elseif c == 74 then do_run(106)
  elseif c == 75 then do_run(107)
  elseif c == 76 then do_run(108)
  elseif c == 89 then do_run(121)
  elseif c == 85 then do_run(117)
  elseif c == 66 then do_run(98)
  elseif c == 78 then do_run(110)
  elseif c == 8 or c == 10 or c == 11 or c == 12 or c == 25 or c == 21 or c == 2 or c == 14 then      -- Ctrl with a direction key
    if not on(player, ISBLIND) then
      door_stop = true
      firstmove = true
    end
    if count ~= 0 and not newcount then
      c = direction
    else
      c = c + (65 - 1)
      direction = c
    end
    return c
  elseif c == 70 or c == 102 then
    if c == 70 then kamikaze = true end
    if not get_dir() then
      after = false
    else
      delta.y = delta.y + hero.y
      delta.x = delta.x + hero.x
      local mp = moat(delta.y, delta.x)
      if mp == nil or (not see_monst(mp) and not on(player, SEEMONST)) then
        if not terse then addmsg("I see ") end
        msg("no monster there")
        after = false
      elseif diag_ok(hero, delta) then
        to_death = true
        max_hit = 0
        mp.t_flags = mp.t_flags | ISTARGET
        runch = dir_ch
        return dir_ch
      end
    end
  elseif c == 116 then
    if not get_dir() then after = false else missile(delta.y, delta.x) end
  elseif c == 97 then
    if last_comm == 0 then
      msg("you haven't typed a command yet")
      after = false
    else
      again = true
      return last_comm
    end
  elseif c == 113 then quaff()
  elseif c == 81 then
    after = false
    q_comm = true
    quit(0)
    q_comm = false
  elseif c == 105 then after = false; inventory(pack.h, 0)
  elseif c == 73 then after = false; picky_inven()
  elseif c == 100 then drop()
  elseif c == 114 then read_scroll()
  elseif c == 101 then eat()
  elseif c == 119 then wield()
  elseif c == 87 then wear()
  elseif c == 84 then take_off()
  elseif c == 80 then ring_on()
  elseif c == 82 then ring_off()
  elseif c == 111 then option(); after = false
  elseif c == 99 then call(); after = false
  elseif c == 62 then after = false; d_level()
  elseif c == 60 then after = false; u_level()
  elseif c == 63 then after = false; help()
  elseif c == 47 then after = false; identify()
  elseif c == 115 then search()
  elseif c == 122 then
    if get_dir() then do_zap() else after = false end
  elseif c == 68 then after = false; discovered()
  elseif c == 16 then after = false; msg("%s", huh)          -- ^P
  elseif c == 18 then                                    -- ^R
    after = false
    clearok(curscr, true)
    wrefresh(curscr)
  elseif c == 118 then
    after = false
    msg("version %s. (mctesq was here)", release)
  elseif c == 83 then
    after = false
    save_game()
  elseif c == 46 then                                    -- '.': rest
  elseif c == 32 then after = false
  elseif c == 94 then
    after = false
    if get_dir() then
      delta.y = delta.y + hero.y
      delta.x = delta.x + hero.x
      local pi = pidx(delta.y, delta.x)
      if not terse then addmsg("You have found ") end
      if PCH[pi] ~= TRAP then msg("no trap there")
      elseif on(player, ISHALU) then msg(tr_name[rnd(NTRAPS)])
      else
        msg(tr_name[PFL[pi] & F_TMASK])
        PFL[pi] = PFL[pi] | F_SEEN
      end
    end
  elseif c == ESCAPE then
    door_stop = false
    count = 0
    after = false
    again = false
  elseif c == 109 then
    move_on = true
    if not get_dir() then
      after = false
    else
      countch = dir_ch
      return dir_ch
    end
  elseif c == 41 then current(cur_weapon, "wielding", nil)
  elseif c == 93 then current(cur_armor, "wearing", nil)
  elseif c == 61 then
    current(cur_ring[LEFT], "wearing", terse and "(L)" or "on left hand")
    current(cur_ring[RIGHT], "wearing", terse and "(R)" or "on right hand")
  elseif c == 64 then
    stat_msg = true
    status()
    stat_msg = false
    after = false
  else
    after = false
    illcom(c)
  end
  return nil
end
function command()
  local c
  local ntimes = 1
  if on(player, ISHASTE) then ntimes = ntimes + 1 end
  do_daemons(BEFORE)
  do_fuses(BEFORE)
  while ntimes > 0 do
    ntimes = ntimes - 1
    again = false
    if has_hit then
      endmsg()
      has_hit = false
    end
    look(true)
    if not running then door_stop = false end
    status()
    lastscore = purse
    move(hero.y, hero.x)
    if not ((running or count ~= 0) and jump) then refresh() end
    take = 0
    after = true
    if no_command == 0 then
      if running or to_death then c = runch
      elseif count ~= 0 then c = countch
      else
        c = readchar("cmd")
        move_on = false
        if mpos ~= 0 then msg("") end
      end
    else
      c = 46
    end
    if no_command ~= 0 then
      no_command = no_command - 1
      if no_command == 0 then
        player.t_flags = player.t_flags | ISRUN
        msg("you can move again")
      end
    else
      newcount = false
      if isdigit(c) then
        count = 0
        newcount = true
        while isdigit(c) do
          count = count * 10 + (c - 48)
          if count > 255 then count = 255 end
          c = readchar("cmd")
        end
        countch = c
        if not COUNTOK[c] then count = 0 end
      end
      if count ~= 0 and not running then count = count - 1 end
      if c ~= 97 and c ~= ESCAPE and not (running or count ~= 0 or to_death) then
        l_last_comm = last_comm
        l_last_dir = last_dir
        l_last_pick = last_pick
        last_comm = c
        last_dir = 0
        last_pick = nil
      end
      while c ~= nil do c = run_cmd(c) end
      if not running then door_stop = false end
    end
    if take ~= 0 then pick_up(take) end
    if not running then door_stop = false end
    if not after then ntimes = ntimes + 1 end
  end
  do_daemons(AFTER)
  do_fuses(AFTER)
  if ISRING(LEFT, R_SEARCH) then search()
  elseif ISRING(LEFT, R_TELEPORT) and rnd(50) == 0 then teleport() end
  if ISRING(RIGHT, R_SEARCH) then search()
  elseif ISRING(RIGHT, R_TELEPORT) and rnd(50) == 0 then teleport() end
end
