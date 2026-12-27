local function mk_item(type, which)
  local o = new_item()
  o.o_type, o.o_which, o.o_hplus, o.o_dplus, o.o_damage, o.o_hurldmg, o.o_arm, o.o_count, o.o_group, o.o_flags = type, which, 0, 0, "0x0", "0x0", 11, 1, 0, 0
  return o
end
function item_state()
  local t = { sprintf("STATE hp %d/%d str %d/%d lvl %d exp %d arm %d flags %d food %d hunger %d nocmd %d nomove %d purse %d dlevel %d seed %d huh [%s]",
    pstats.s_hpt, max_hp(), pstats.s_str, max_stats.s_str, pstats.s_lvl, pstats.s_exp, pstats.s_arm, s16(player.t_flags), food_left, hungry_state, no_command, no_move, purse, level, seed, huh) }
  local o = pack.h
  while o ~= nil do t[#t + 1] = sprintf("PK %c %d %d %d f%d h%d d%d a%d g%d", o.o_packch, o.o_type, o.o_which, o.o_count, o.o_flags, o.o_hplus, o.o_dplus, o.o_arm, o.o_group); o = o.l_next end
  local k = "KNOW"
  for i = 0, MAXPOTIONS - 1 do k = k .. B(pot_info[i].oi_know) end
  k = k .. " "
  for i = 0, MAXSCROLLS - 1 do k = k .. B(scr_info[i].oi_know) end
  k = k .. " "
  for i = 0, MAXRINGS - 1 do k = k .. B(ring_info[i].oi_know) end
  k = k .. " "
  for i = 0, MAXSTICKS - 1 do k = k .. B(ws_info[i].oi_know) end
  t[#t + 1] = k
  local m = mlist.h
  while m ~= nil do
    local ri = -1
    for i = 0, MAXROOMS - 1 do if m.t_room == rooms[i] then ri = i end end
    if ri < 0 then for i = 0, MAXPASS - 1 do if m.t_room == passages[i] then ri = 100 + i end end end
    t[#t + 1] = sprintf("M %c %d,%d hp %d flags %d room %d dest %d,%d", m.t_type, m.t_pos.y, m.t_pos.x, m.t_stats.s_hpt, s16(m.t_flags), ri, m.t_dest and m.t_dest.y or -1, m.t_dest and m.t_dest.x or -1)
    m = m.l_next
  end
  local pc, pf = {}, {}
  for i = 0, 2559 do pc[#pc + 1] = string.char(PCH[i]); pf[#pf + 1] = string.char(PFL[i]) end
  local hr = -1
  for i = 0, MAXROOMS - 1 do if player.t_room == rooms[i] then hr = i end end
  if hr < 0 then for i = 0, MAXPASS - 1 do if player.t_room == passages[i] then hr = 100 + i end end end
  t[#t + 1] = sprintf("MAP %d %d hero %d,%d room %d", fnv(table.concat(pc)), fnv(table.concat(pf)), hero.y, hero.x, hr)
  return table.concat(t, "\n")
end
function item_case(s, type, which, keys)
  fresh_game(s)
  new_game_setup_from_fresh()
  local script = {}
  for i = 1, #keys do script[#script + 1] = keys:byte(i) end
  for q = 0, MAXPOTIONS - 1 do pot_info[q].oi_guess = "g" end
  for q = 0, MAXSCROLLS - 1 do scr_info[q].oi_guess = "g" end
  for q = 0, MAXRINGS - 1 do ring_info[q].oi_guess = "g" end
  for q = 0, MAXSTICKS - 1 do ws_info[q].oi_guess = "g" end
  local o = mk_item(type, which)
  if type == RING then
    if which == R_ADDSTR or which == R_PROTECT or which == R_ADDHIT or which == R_ADDDAM then o.o_arm = 2
    elseif which == R_AGGR or which == R_TELEPORT then o.o_flags = o.o_flags | ISCURSED end
  end
  if type == STICK then fix_stick(o) end
  add_pack(o, true)
  add_pack(mk_item(POTION, (type == POTION and which == 11) and 10 or 11), true)
  add_pack(mk_item(SCROLL, (type == SCROLL and which == S_SLEEP) and S_SCARE or S_SLEEP), true)
  local r = mk_item(RING, R_ADDSTR); r.o_arm = 1; add_pack(r, true)
  local j = mk_item(STICK, WS_NOP); j.o_arm = 3; j.o_damage = "1x1"; add_pack(j, true)
  for i = 0, MAXROOMS - 1 do
    local rp = rooms[i]
    if (rp.r_flags & ISGONE) == 0 and (rp.r_flags & ISMAZE) == 0 and rp.r_max.x >= 8 and rp.r_max.y >= 4 then
      hero.y = rp.r_pos.y + 1; hero.x = rp.r_pos.x + 1; player.t_room = roomin(hero)
      local m = new_item(); local c = { x = rp.r_pos.x + 4, y = rp.r_pos.y + 1 }
      if moat(c.y, c.x) == nil then new_monster(m, 75, c) end
      break
    end
  end
  delta.y = 0; delta.x = 1
  local calls = 0
  BOT_HOOK = function(ctx)
    calls = calls + 1
    if calls > 300 then error("the game keeps asking for keys (type " .. type .. " which " .. which .. " ctx " .. ctx .. ")") end
    if #script > 0 then return table.remove(script, 1) end
    return 32
  end
  if type == POTION then quaff() elseif type == SCROLL then read_scroll() elseif type == RING then ring_on()
  elseif type == STICK then if get_dir() then do_zap() end end
  waste_time(); waste_time(); waste_time()
  return item_state()
end
local function place_hero()
  for i = 0, MAXROOMS - 1 do
    local rp = rooms[i]
    if (rp.r_flags & ISGONE) == 0 and (rp.r_flags & ISMAZE) == 0 and rp.r_max.x >= 8 and rp.r_max.y >= 4 then
      hero.y = rp.r_pos.y + 1; hero.x = rp.r_pos.x + 1; player.t_room = roomin(hero)
      return true
    end
  end
  return false
end
function mon_case(s, type, lvl, rounds)
  local real_death = death
  death = function(m) error("DEATH " .. string.char(m), 0) end
  local ok, text = pcall(mon_case_run, s, type, lvl, rounds)
  death = real_death
  if not ok then if tostring(text):match("^DEATH") then return text end error(text, 0) end
  return text
end
function mon_case_run(s, type, lvl, rounds)
  fresh_game(s)
  new_game_setup_from_fresh()
  level = lvl
  purse = 100
  for q = 0, MAXPOTIONS - 1 do pot_info[q].oi_guess = "g" end
  add_pack(mk_item(POTION, 11), true)
  add_pack(mk_item(SCROLL, S_SLEEP), true)
  if not place_hero() then return "NOROOM" end
  pstats.s_hpt = 900; player.t_stats.s_maxhp = 900
  local c = { x = hero.x + 1, y = hero.y }
  local m = new_item(); new_monster(m, type, c)
  local calls = 0
  BOT_HOOK = function(ctx) calls = calls + 1; if calls > 300 then error("keys asked for in a fight: " .. ctx) end return 32 end
  for r = 1, rounds do do_move(0, 1); runners() end
  return item_state()
end
function play_case(s, keys)
  local real_death = death
  local out = {}
  death = function(m) error("DEATH " .. string.char(m) .. " seed " .. seed, 0) end
  local ok, err = pcall(function()
    fresh_game(s)
    new_game_setup_from_fresh()
    local kpos = 0
    local EXH = {}
    BOT_HOOK = function(ctx)
      if kpos >= #keys then error(EXH, 0) end
      kpos = kpos + 1
      return keys:byte(kpos)
    end
    local cmds = 0
    local function finish()
      out[#out + 1] = sprintf("COMMANDS %d keys %d", cmds, kpos)
      out[#out + 1] = item_state()
      for y = 0, 23 do
        local r = {}
        for x = 0, 79 do r[#r + 1] = string.char(stdscr.ch[y * 80 + x]) end
        out[#out + 1] = table.concat(r)
      end
    end
    local ok2, e2 = pcall(function()
      while true do
        command()
        cmds = cmds + 1
        if cmds % 50 == 0 then out[#out + 1] = sprintf("T %d keys %d seed %d hero %d,%d hp %d", cmds, kpos, seed, hero.y, hero.x, pstats.s_hpt) end
        if cmds % 25 == 0 then coroutine.yield() end
      end
    end)
    if e2 ~= EXH then error(e2, 0) end
    finish()
  end)
  death = real_death
  if not ok then
    if tostring(err):match("^DEATH") then out[#out + 1] = err; return table.concat(out, "\n") end
    error(err, 0)
  end
  return table.concat(out, "\n")
end
