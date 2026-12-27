MAXMSG = NUMCOLS - #"--More--"
msgbuf = ""
newpos = 0
mpos = 0
huh = ""
save_msg, lower_msg, msg_esc, stat_msg, terse = true, false, false, false, false

function msg(fmt, ...)
  if fmt == "" then
    move(0, 0)
    clrtoeol()
    mpos = 0
    return ~ESCAPE
  end
  doadd(fmt, ...)
  return endmsg()
end
function addmsg(fmt, ...) doadd(fmt, ...) end
function endmsg()
  if save_msg then huh = msgbuf end
  if mpos ~= 0 then
    look(false)
    mvaddstr(0, mpos, "--More--")
    refresh()
    if not msg_esc then
      wait_for(32)
    else
      while true do
        local c = readchar("more")
        if c == 32 then break end
        if c == ESCAPE then
          msgbuf = ""
          mpos = 0
          newpos = 0
          return ESCAPE
        end
      end
    end
  end
  if #msgbuf > 0 and islower(msgbuf:byte(1)) and not lower_msg and msgbuf:byte(2) ~= 41 then   -- 41 = ')'
    msgbuf = string.upper(msgbuf:sub(1, 1)) .. msgbuf:sub(2)
  end
  mvaddstr(0, 0, msgbuf)
  clrtoeol()
  mpos = newpos
  newpos = 0
  msgbuf = ""
  refresh()
  return ~ESCAPE
end
function doadd(fmt, ...)
  local buf = fmt
  if select('#', ...) > 0 then buf = sprintf(fmt, ...) end
  if #buf + newpos >= MAXMSG then endmsg() end
  msgbuf = msgbuf .. buf
  newpos = #msgbuf
end
function step_ok(c)
  if c == 32 or c == 124 or c == 45 then return false end
  return not isalpha(c)
end
function readchar(ctx)
  local c = ui_getkey(ctx or "cmd")
  if c == 3 then quit(0); return 27 end
  return c
end
local st = { hpwidth = 0, s_hungry = 0, s_lvl = 0, s_pur = -1, s_hp = 0, s_arm = 0, s_str = 0, s_exp = 0 }
function reset_status_cache() st.hpwidth, st.s_hungry, st.s_lvl, st.s_pur, st.s_hp, st.s_arm, st.s_str, st.s_exp = 0, 0, 0, -1, 0, 0, 0, 0 end
local state_name = { [0] = "", "Hungry", "Weak", "Faint" }
function status()
  local temp = (cur_armor ~= nil) and cur_armor.o_arm or pstats.s_arm
  if st.s_hp == pstats.s_hpt and st.s_exp == pstats.s_exp and st.s_pur == purse and st.s_arm == temp and st.s_str == pstats.s_str
     and st.s_lvl == level and st.s_hungry == hungry_state and not stat_msg then return end
  st.s_arm = temp
  local oy, ox = getyx(stdscr)
  if st.s_hp ~= max_hp() then
    temp = max_hp()
    st.s_hp = max_hp()
    st.hpwidth = 0
    while temp ~= 0 do temp = div(temp, 10); st.hpwidth = st.hpwidth + 1 end
  end
  st.s_lvl = level; st.s_pur = purse; st.s_hp = pstats.s_hpt; st.s_str = pstats.s_str; st.s_exp = pstats.s_exp; st.s_hungry = hungry_state
  local line = sprintf("Level: %d  Gold: %-5d  Hp: %*d(%*d)  Str: %2d(%d)  Arm: %-2d  Exp: %d/%d  %s", level, purse, st.hpwidth, pstats.s_hpt,
      st.hpwidth, max_hp(), pstats.s_str, max_stats.s_str, 10 - st.s_arm, pstats.s_lvl, pstats.s_exp, state_name[hungry_state])
  if stat_msg then
    move(0, 0)
    msg("%s", line)
  else
    move(STATLINE, 0)
    addstr(line)
  end
  clrtoeol()
  move(oy, ox)
end
function max_hp() return player.t_stats.s_maxhp end
function wait_for(c)
  if c == 10 then
    while true do local k = readchar("ret"); if k == 10 or k == 13 then break end end
  else
    while readchar("more") ~= c do end
  end
end
function show_win(message)
  local win = hw
  wmove(win, 0, 0)
  waddstr(win, message)
  touchwin(win)
  wmove(win, hero.y, hero.x)
  wrefresh(win)
  wait_for(32)
  clearok(curscr, true)
  touchwin(stdscr)
end
