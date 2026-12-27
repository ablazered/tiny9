local rip = {
"                       __________",
"                      /          \\",
"                     /    REST    \\",
"                    /      IN      \\",
"                   /     PEACE      \\",
"                  /                  \\",
"                  |                  |",
"                  |                  |",
"                  |   killed by a    |",
"                  |                  |",
"                  |       1980       |",
"                 *|     *  *  *      | *",
"         ________)/\\\\_//(\\/(/\\)/\\//\\/|_)_______" }
local reason = { [0] = "killed", "quit", "A total winner", "killed with Amulet" }
numscores, Numname, allscore = 10, "Ten", false
SCORE_OFF = 512
function rd_score()
  local top = {}
  local raw = save_get(SCORE_OFF, 48 * numscores)
  for i = 0, numscores - 1 do
    local e = { sc_name = "", sc_score = 0, sc_flags = 0, sc_level = 0, sc_monster = 0, sc_uid = 0 }
    if raw and #raw >= 48 * (i + 1) then
      local name, score, flags, level, monster = string.unpack("<c32i4BBB", raw, i * 48 + 1)
      e.sc_name = name:match("^[^%z]*"); e.sc_score = score; e.sc_flags = flags; e.sc_level = level; e.sc_monster = monster
    end
    top[i] = e
  end
  return top
end
function wr_score(top)
  local t = {}
  for i = 0, numscores - 1 do
    local e = top[i]
    t[#t + 1] = string.pack("<c32i4BBBB", e.sc_name:sub(1, 31), e.sc_score, e.sc_flags, e.sc_level, e.sc_monster, 0) .. "\0\0\0\0\0\0\0\0"
  end
  save_put(SCORE_OFF, table.concat(t))
end
function score(amount, flags, monst)
  if flags >= 0 then
    mvaddstr(LINES - 1, 0, "[Press A to continue]")
    refresh()
    wait_for(10)
  end
  local top_ten = rd_score()
  local sc2 = nil
  if noscore == 0 then
    local uid = 0
    local scp = 0
    while scp < numscores do
      if amount > top_ten[scp].sc_score then break
      elseif not allscore and flags ~= 2 and top_ten[scp].sc_uid == uid and top_ten[scp].sc_flags ~= 2 then scp = numscores
      else scp = scp + 1 end
    end
    if scp < numscores then
      if flags ~= 2 and not allscore then
        sc2 = scp
        while sc2 < numscores do
          if top_ten[sc2].sc_uid == uid and top_ten[sc2].sc_flags ~= 2 then break end
          sc2 = sc2 + 1
        end
        if sc2 >= numscores then sc2 = numscores - 1 end
      else
        sc2 = numscores - 1
      end
      while sc2 > scp do
        top_ten[sc2] = top_ten[sc2 - 1]
        sc2 = sc2 - 1
      end
      top_ten[scp] = { sc_score = amount, sc_name = whoami, sc_flags = flags, sc_level = (flags == 2) and max_level or level, sc_monster = monst, sc_uid = uid }
      sc2 = scp
    end
  end
  clear()
  move(0, 0)
  addstr(sprintf("Top %s %s:\n", Numname, allscore and "Scores" or "Rogueists"))
  addstr("   Score Name\n")
  for i = 0, numscores - 1 do
    local e = top_ten[i]
    if e.sc_score ~= 0 then
      if sc2 == i then standout() end
      local s = sprintf("%2d %5d %s: %s on level %d", i + 1, e.sc_score, e.sc_name, reason[e.sc_flags], e.sc_level)
      if e.sc_flags == 0 or e.sc_flags == 3 then s = s .. sprintf(" by %s", killname(e.sc_monster, true)) end
      addstr(s .. ".")
      if sc2 == i then standend() end
      addch(10)
    else
      break
    end
  end
  mvaddstr(LINES - 1, 0, "[Press A to continue]")
  refresh()
  if sc2 ~= nil then wr_score(top_ten) end
  wait_for(10)
end
function death(monst)
  purse = purse - div(purse, 10)
  clear()
  local killer = killname(monst, false)
  if not tombstone then
    mvprintw(LINES - 2, 0, "Killed by ")
    killer = killname(monst, false)
    if monst ~= 115 and monst ~= 104 then printw("a%s ", vowelstr(killer)) end
    printw("%s with %d gold", killer, purse)
  else
    move(8, 0)
    for i = 1, #rip do addstr(rip[i] .. "\n") end
    mvaddstr(17, center(killer), killer)
    if monst == 115 or monst == 104 then mvaddch(16, 32, 32) else mvaddstr(16, 33, vowelstr(killer)) end
    mvaddstr(14, center(whoami), whoami)
    local s = sprintf("%d Au", purse)
    move(15, center(s))
    addstr(s)
  end
  move(LINES - 1, 0)
  refresh()
  score(purse, amulet and 3 or 0, monst)
  my_exit(0)
end
function center(str) return 28 - div(#str + 1, 2) end
function total_winner()
  local worth = 0
  clear()
  standout()
  addstr("                                                               \n")
  addstr("  @   @               @   @           @          @@@  @     @  \n")
  addstr("  @   @               @@ @@           @           @   @     @  \n")
  addstr("  @   @  @@@  @   @   @ @ @  @@@   @@@@  @@@      @  @@@    @  \n")
  addstr("   @@@@ @   @ @   @   @   @     @ @   @ @   @     @   @     @  \n")
  addstr("      @ @   @ @   @   @   @  @@@@ @   @ @@@@@     @   @     @  \n")
  addstr("  @   @ @   @ @  @@   @   @ @   @ @   @ @         @   @  @     \n")
  addstr("   @@@   @@@   @@ @   @   @  @@@@  @@@@  @@@     @@@   @@   @  \n")
  addstr("                                                               \n")
  addstr("     Congratulations, you have made it to the light of day!    \n")
  standend()
  addstr("\nYou have joined the elite ranks of those who have escaped the\n")
  addstr("Dungeons of Doom alive.  You journey home and sell all your loot at\n")
  addstr("a great profit and are admitted to the Fighters' Guild.\n")
  mvaddstr(LINES - 1, 0, "--Press A to continue--")
  refresh()
  wait_for(32)
  clear()
  mvaddstr(0, 0, "   Worth  Item\n")
  local oldpurse = purse
  local obj = pack.h
  while obj ~= nil do
    local t = obj.o_type
    if t == FOOD then worth = 2 * obj.o_count
    elseif t == WEAPON then
      worth = weap_info[obj.o_which].oi_worth
      worth = worth * (3 * (obj.o_hplus + obj.o_dplus) + obj.o_count)
      obj.o_flags = obj.o_flags | ISKNOW
    elseif t == ARMOR then
      worth = arm_info[obj.o_which].oi_worth
      worth = worth + (9 - obj.o_arm) * 100
      worth = worth + (10 * (a_class[obj.o_which] - obj.o_arm))
      obj.o_flags = obj.o_flags | ISKNOW
    elseif t == SCROLL then
      worth = scr_info[obj.o_which].oi_worth
      worth = worth * obj.o_count
      local op = scr_info[obj.o_which]
      if not op.oi_know then worth = div(worth, 2) end
      op.oi_know = true
    elseif t == POTION then
      worth = pot_info[obj.o_which].oi_worth
      worth = worth * obj.o_count
      local op = pot_info[obj.o_which]
      if not op.oi_know then worth = div(worth, 2) end
      op.oi_know = true
    elseif t == RING then
      local op = ring_info[obj.o_which]
      worth = op.oi_worth
      if obj.o_which == R_ADDSTR or obj.o_which == R_ADDDAM or obj.o_which == R_PROTECT or obj.o_which == R_ADDHIT then
        if obj.o_arm > 0 then worth = worth + obj.o_arm * 100 else worth = 10 end
      end
      if (obj.o_flags & ISKNOW) == 0 then worth = div(worth, 2) end
      obj.o_flags = obj.o_flags | ISKNOW
      op.oi_know = true
    elseif t == STICK then
      local op = ws_info[obj.o_which]
      worth = op.oi_worth
      worth = worth + 20 * obj.o_arm
      if (obj.o_flags & ISKNOW) == 0 then worth = div(worth, 2) end
      obj.o_flags = obj.o_flags | ISKNOW
      op.oi_know = true
    elseif t == AMULET then worth = 1000 end
    if worth < 0 then worth = 0 end
    printw("%c) %5d  %s\n", obj.o_packch, worth, inv_name(obj, false))
    purse = purse + worth
    obj = obj.l_next
  end
  printw("   %5d  Gold Pieces          ", oldpurse)
  refresh()
  score(purse, 2, 32)
  my_exit(0)
end
local nlist = { [97] = { "arrow", true }, [98] = { "bolt", true }, [100] = { "dart", true }, [104] = { "hypothermia", false }, [115] = { "starvation", false } }
function killname(monst, doart)
  local sp, article
  if isupper(monst) then
    sp = monsters[monst - 65].m_name
    article = true
  else
    sp = "Wally the Wonder Badger"
    article = false
    if nlist[monst] then sp, article = nlist[monst][1], nlist[monst][2] end
  end
  if doart and article then prbuf = sprintf("a%s ", vowelstr(sp)) else prbuf = "" end
  prbuf = prbuf .. sp
  return prbuf
end
