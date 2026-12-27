-- Test library. It runs after main.lua and before each tests/t_*.lua.
GAME_UPDATE, GAME_INIT = _update, _init
-- A GC pause of 150 % keeps the heap under 2 MB. The default pause exceeds the 2424 KB Lua heap of an ESP32-S3 ("not enough memory").
collectgarbage("incremental", 150)
local fails, notes, tests = {}, {}, {}
REPORT_AT, SHOT_AT = 44000, 43000
function expect(c, m) if not c then fails[#fails + 1] = m end return c end
function note(s) notes[#notes + 1] = s end
function test(name, fn) tests[#tests + 1] = { name = name, co = coroutine.create(fn) } end
function shot(name) save_put(SHOT_AT, "SHOT " .. (SHOTN or 0) .. " " .. name .. "\0\0\0\0"); SHOTN = (SHOTN or 0) + 1; coroutine.yield() end
function tick() coroutine.yield() end
function fnv(s)
  local h = 0x811c9dc5
  for i = 1, #s do h = (h ~ s:byte(i)) * 16777619 end
  return h
end
local cur = 1
KBD = {}
kbd_open = function(prompt, def, max) KBD.asked = { prompt, def, max }; return true end
local OPTION_PROMPTS = { Name = true, Fruit = true, ["Save file"] = true }
kbd = function()
  local r = KBD.result; KBD.result = nil
  if r ~= nil or UI_MODE then return r end
  local one = KBD.asked[3] == 1
  local buf = ""
  while true do
    local c = ui_getkey(one and "char" or "str")
    if c == ESC then return false end
    if one then return string.char(c) end
    if c == 10 or c == 13 then return buf end
    if c == 8 then buf = buf:sub(1, -2)
    elseif #buf == 0 and c == 45 and OPTION_PROMPTS[KBD.asked[1]] then return "-"
    elseif #buf < KBD.asked[3] and c >= 32 and c < 127 then buf = buf .. string.char(c) end
  end
end
_init = function() set_fps(60); term_layout() end
_draw = function() if UI_MODE then term_draw() else cls(0); print("LOGIC TEST " .. cur .. "/" .. #tests, 0, 0) end end
_update = function()
  local t = tests[cur]
  if t == nil then return end
  local ok, err = coroutine.resume(t.co)
  if not ok then fails[#fails + 1] = t.name .. " raised: " .. tostring(err); cur = cur + 1
  elseif coroutine.status(t.co) == "dead" then cur = cur + 1 end
  if tests[cur] == nil then
    save_put(REPORT_AT, (#fails == 0 and "OK" or "FAIL") .. "\n" .. table.concat(notes, "\n") .. "\n" .. table.concat(fails, "\n") .. "\nDONE")
  end
end
function fresh_game(sd)
  FIXED_SEED = sd
  seed = sd; dnum = sd
  KQ = {}
  BOT_HOOK = function(ctx) if ctx == "more" then return 32 elseif ctx == "ret" then return 10 elseif ctx == "yn" then return 110 end return 27 end
  hw = newwin(LINES, COLS, 0, 0)
  clear(); wclear(hw)
  level, max_level, purse, no_food, amulet, no_command, no_move, ntraps = 1, 0, 0, 0, false, 0, 0, 0
  free_list(mlist); free_list(lvl_obj)
  for i = 0, MAXDAEMONS - 1 do d_list[i].d_type = 0 end
  for i = 0, 25 do pack_used[i] = false end
  player.t_pack = new_list(); player.t_flags = 0; player.t_room = nil; player.t_dest = nil; bind_player()
  inpack = 0; cur_armor, cur_weapon, cur_ring = nil, nil, { [0] = nil, nil }
  group = 2
  reset_status_cache(); reset_command_statics(); reset_dir_statics()
  for i = 0, MAXROOMS - 1 do local r = rooms[i]; r.r_pos.x, r.r_pos.y, r.r_max.x, r.r_max.y, r.r_gold.x, r.r_gold.y, r.r_goldval, r.r_flags, r.r_nexits = 0, 0, 0, 0, 0, 0, 0, 0, 0 end
  for i = 0, MAXPASS - 1 do passages[i].r_nexits = 0 end
  ntraps, between, vf_hit, quiet = 0, 0, 0, 0
  huh, msgbuf, newpos, mpos = "", "", 0, 0
  count, running, to_death, kamikaze, door_stop, firstmove, has_hit, after, seenstairs, hungry_state = 0, false, false, false, false, false, false, false, false, 0
  last_comm, last_dir, l_last_comm, l_last_dir, last_pick, l_last_pick, max_hit, vf_hit, lastscore = 0, 0, 0, 0, nil, nil, 0, 0, -1
  inv_type, fruit, whoami, file_name, prbuf = 0, "slime-mold", "", "", ""
  max_stats = { s_str = 16, s_exp = 0, s_lvl = 1, s_arm = 10, s_hpt = 12, s_dmg = "1x4", s_maxhp = 12 }
  terse, jump, see_floor, fight_flush, passgo, tombstone, inv_describe, save_msg, lower_msg, msg_esc, stat_msg = false, false, true, false, false, true, true, true, false, false, false
  for i = 0, MAXSTICKS - 1 do ws_info[i].oi_know = false; ws_info[i].oi_guess = nil end
  reload_info()
  init_probs(); init_player(); init_names(); init_colors(); init_stones(); init_materials(); init_p_actions()
end
