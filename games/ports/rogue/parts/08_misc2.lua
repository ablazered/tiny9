function add_haste(potion)
  if on(player, ISHASTE) then
    no_command = no_command + rnd(8)
    player.t_flags = player.t_flags & ~(ISRUN | ISHASTE)
    extinguish(nohaste)
    msg("you faint from exhaustion")
    return false
  else
    player.t_flags = player.t_flags | ISHASTE
    if potion then fuse(nohaste, 0, rnd(4) + 4, AFTER) end
    return true
  end
end
function aggravate()
  local mp = mlist.h
  while mp ~= nil do runto(mp.t_pos); mp = mp.l_next end
end
function vowelstr(str)
  local c = str:sub(1, 1)
  if c == "a" or c == "A" or c == "e" or c == "E" or c == "i" or c == "I" or c == "o" or c == "O" or c == "u" or c == "U" then return "n" end
  return ""
end
function is_current(obj)
  if obj == nil then return false end
  if obj == cur_armor or obj == cur_weapon or obj == cur_ring[LEFT] or obj == cur_ring[RIGHT] then
    if not terse then addmsg("That's already ") end
    msg("in use")
    return true
  end
  return false
end
local last_delt = { x = 0, y = 0 }
function reset_dir_statics() last_delt.x, last_delt.y = 0, 0 end
local DIRS = { [104] = { 0, -1 }, [106] = { 1, 0 }, [107] = { -1, 0 }, [108] = { 0, 1 }, [121] = { -1, -1 }, [117] = { -1, 1 }, [98] = { 1, -1 }, [110] = { 1, 1 } }
function get_dir()
  local prompt
  if again and last_dir ~= 0 then
    delta.y = last_delt.y; delta.x = last_delt.x
    dir_ch = last_dir
  else
    if not terse then prompt = "which direction? "; msg(prompt) else prompt = "direction: " end
    while true do
      dir_ch = readchar("dir")
      local d = DIRS[tolower(dir_ch)]
      if d ~= nil then
        delta.y = d[1]; delta.x = d[2]
        break
      elseif dir_ch == ESCAPE then
        last_dir = 0
        reset_last()
        return false
      else
        mpos = 0
        msg(prompt)
      end
    end
    if isupper(dir_ch) then dir_ch = tolower(dir_ch) end
    last_dir = dir_ch
    last_delt.y = delta.y; last_delt.x = delta.x
  end
  if on(player, ISHUH) and rnd(5) == 0 then
    repeat
      delta.y = rnd(3) - 1
      delta.x = rnd(3) - 1
    until not (delta.y == 0 and delta.x == 0)
  end
  mpos = 0
  return true
end
function sign(nm) if nm < 0 then return -1 end return B(nm > 0) end
function spread(nm) return nm - div(nm, 20) + rnd(div(nm, 10)) end
function call_it(info)
  if info.oi_know then
    if info.oi_guess then info.oi_guess = nil end
  elseif not info.oi_guess then
    msg(terse and "call it: " or "what do you want to call it? ")
    prbuf = ""
    if get_str(stdscr, nil, "Call it") == NORM then info.oi_guess = prbuf end
  end
end
local thing_list = { POTION, SCROLL, RING, STICK, FOOD, WEAPON, ARMOR, STAIRS, GOLD, AMULET }
function rnd_thing()
  local i
  if level >= AMULETLEVEL then i = rnd(#thing_list) else i = rnd(#thing_list - 1) end
  return thing_list[i + 1]
end
function choose_str(ts, ns) if on(player, ISHALU) then return ts end return ns end
