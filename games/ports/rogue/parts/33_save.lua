-- The game state is serialized into the 64 KB save image. Shared table references are preserved.
GAME_OFF = 1024
SAVE_MAGIC = "RG544\0"
local VARS = { "seed", "dnum", "level", "max_level", "purse", "amulet", "seenstairs", "food_left", "hungry_state", "inpack", "inv_type", "no_command",
  "no_move", "no_food", "ntraps", "quiet", "vf_hit", "lastscore", "count", "group", "between", "terse", "fight_flush", "jump", "see_floor", "passgo",
  "tombstone", "inv_describe", "whoami", "fruit", "file_name", "noscore", "max_hit", "mpos", "kamikaze", "to_death", "running", "door_stop", "firstmove",
  "last_comm", "last_dir", "l_last_comm", "l_last_dir", "pack_used", "p_colors", "r_stones", "s_names", "ws_made", "ws_type", "max_stats", "stairs", "oldpos",
  "delta", "cur_armor", "cur_ring", "cur_weapon", "last_pick", "l_last_pick", "lvl_obj", "mlist", "player", "rooms", "passages", "d_list", "oldrp",
  "pot_info", "scr_info", "ring_info", "ws_info", "weap_info", "arm_info", "things", "monsters", "huh", "total", "lower_msg", "save_msg", "stat_msg", "msg_esc" }
local FUNCS = { "runners", "doctor", "swander", "rollwand", "stomach", "unconfuse", "unsee", "sight", "nohaste", "come_down", "visuals", "land", "turn_see" }
local function rle(s)
  local out, i, n = {}, 1, #s
  while i <= n do
    local c, j = s:byte(i), i
    while j < n and s:byte(j + 1) == c and j - i < 254 do j = j + 1 end
    out[#out + 1] = string.char(c, j - i + 1)
    i = j + 1
  end
  return table.concat(out)
end
local function unrle(s)
  local out = {}
  for i = 1, #s, 2 do out[#out + 1] = string.rep(string.char(s:byte(i)), s:byte(i + 1)) end
  return table.concat(out)
end
local function ser(root)
  local buf, ids, strs, nid, nstr = {}, {}, {}, 0, 0
  local fname = {}
  for _, n in ipairs(FUNCS) do fname[_G[n]] = n end
  local function vint(n) while n >= 128 or n < 0 do buf[#buf + 1] = string.char((n & 127) | 128); n = n >>> 7 end buf[#buf + 1] = string.char(n) end      -- n is an unsigned 32-bit value held in an int32
  local function str(s)
    if strs[s] then buf[#buf + 1] = "\5"; vint(strs[s]) else strs[s] = nstr; nstr = nstr + 1; buf[#buf + 1] = "\4"; vint(#s); buf[#buf + 1] = s end
  end
  local function put(v)
    local t = type(v)
    if v == nil then buf[#buf + 1] = "\0"
    elseif t == "boolean" then buf[#buf + 1] = v and "\2" or "\1"
    elseif t == "number" then buf[#buf + 1] = "\3"; vint((v << 1) ~ -((v >>> 31) & 1))
    elseif t == "string" then str(v)
    elseif t == "function" then buf[#buf + 1] = "\8"; str(fname[v])
    elseif ids[v] then buf[#buf + 1] = "\7"; vint(ids[v])
    else
      ids[v] = nid; nid = nid + 1
      local n = 0
      for _ in pairs(v) do n = n + 1 end
      buf[#buf + 1] = "\6"; vint(n)
      for k, x in pairs(v) do put(k); put(x) end
    end
  end
  put(root)
  return table.concat(buf)
end
local function deser(s)
  local pos, tabs, strs = 1, {}, {}
  local function vint() local n, sh = 0, 0; while true do local b = s:byte(pos); pos = pos + 1; n = n | ((b & 127) << sh); if b < 128 then return n end sh = sh + 7 end end
  local get
  function get()
    local tag = s:byte(pos); pos = pos + 1
    if tag == 0 then return nil
    elseif tag == 1 then return false
    elseif tag == 2 then return true
    elseif tag == 3 then local n = vint(); return (n >>> 1) ~ -(n & 1)
    elseif tag == 4 then local l = vint(); local v = s:sub(pos, pos + l - 1); pos = pos + l; strs[#strs + 1] = v; return v
    elseif tag == 5 then return strs[vint() + 1]
    elseif tag == 8 then local n = get(); return _G[n]
    elseif tag == 7 then return tabs[vint() + 1]
    else
      local t = {}
      tabs[#tabs + 1] = t
      for _ = 1, vint() do local k = get(); t[k] = get() end
      return t
    end
  end
  return get()
end
function game_state_string()
  local root = {}
  for _, n in ipairs(VARS) do root[n] = _G[n] end
  local pch, pfl, mo = {}, {}, {}
  for i = 0, MAXCOLS * MAXLINES - 1 do pch[#pch + 1] = string.char(PCH[i]); pfl[#pfl + 1] = string.char(PFL[i]); if PMO[i] then mo[i] = PMO[i] end end
  root.PCH = rle(table.concat(pch)); root.PFL = rle(table.concat(pfl)); root.PMO = mo
  return ser(root)
end
function game_state_restore(data)
  local root = deser(data)
  for _, n in ipairs(VARS) do _G[n] = root[n] end
  local pch, pfl = unrle(root.PCH), unrle(root.PFL)
  PCH, PFL, PMO = {}, {}, root.PMO
  for i = 0, MAXCOLS * MAXLINES - 1 do PCH[i] = pch:byte(i + 1); PFL[i] = pfl:byte(i + 1) end
  for i = MAXCOLS * MAXLINES, (MAXCOLS << 5) + 31 do PCH[i] = 32; PFL[i] = 0 end
  bind_player()
end
function saved_game_exists()
  local h = save_get(GAME_OFF, #SAVE_MAGIC)
  return type(h) == "string" and h == SAVE_MAGIC
end
function save_game()
  local c
  mpos = 0
  while true do
    if file_name ~= "" then
      while true do
        msg("save file (%s)? ", file_name)
        c = readchar("yn")
        mpos = 0
        if c == ESCAPE then msg(""); return
        elseif c == 110 or c == 78 or c == 121 or c == 89 then break
        else msg("please answer Y or N") end
      end
      if c == 121 or c == 89 then
        addstr("Yes\n")
        refresh()
        break
      end
    end
    mpos = 0
    msg("file name: ")
    prbuf = ""
    if get_str(stdscr, nil, "File name") == QUIT then msg(""); return end
    mpos = 0
    if prbuf ~= "" then file_name = prbuf end
    break
  end
  save_file()
end
function save_file()
  local data = game_state_string()
  if #data + GAME_OFF + 16 > 65536 then
    msg("the save does not fit (%d bytes)", #data)
    return
  end
  save_put(GAME_OFF, SAVE_MAGIC .. string.pack("<I4", #data) .. data)
  move(LINES - 1, 0)
  addch(10)
  my_exit(0)
end
function restore()
  local hl = #SAVE_MAGIC
  local n = string.unpack("<I4", save_get(GAME_OFF + hl, 4))
  local data = save_get(GAME_OFF + hl + 4, n)
  game_state_restore(data)
  save_put(GAME_OFF, "\0\0\0\0\0\0")                     -- A saved game can be restored only once.
  hw = newwin(LINES, COLS, 0, 0)
  mpos = 0
  clearok(stdscr, true)
  clearok(curscr, true)
  msg("file name: %s", file_name)
  return true
end
