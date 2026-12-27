-- A benchmark for tools/measure.sh that always passes. Each main operation runs in its own frame.
local marks = {}
local function mark(name) marks[#marks + 1] = { name, frame() + 1 } end
local function alone(name, fn) tick(); mark(name); fn(); tick() end
test("costs", function()
  fresh_game(100)
  new_game_setup_from_fresh()
  pstats.s_hpt = 900; player.t_stats.s_maxhp = 900
  alone("new_level 1", function() level = 2; new_level() end)
  for l = 3, 10 do level = l; tick(); new_level() end
  alone("new_level 11", function() level = 11; new_level() end)
  alone("new_level 20", function() level = 20; new_level() end)
  alone("new_level 26 (amulet)", function() level = 26; new_level() end)
  alone("look", function() for _ = 1, 10 do look(true) end end)
  alone("refresh", function() for _ = 1, 10 do refresh() end end)
  alone("term_draw full screen", function() for i = 0, 1919 do curscr.ch[i] = 65 + i % 26; mark_all = true end; for i = 0, 1919 do curscr.chg[#curscr.chg + 1] = i end; term_draw() end)
  alone("status", function() pstats.s_hpt = 5; status() end)
  alone("serialize game", function() GAMEIMG = game_state_string() end)
  alone("restore game", function() game_state_restore(GAMEIMG) end)
  alone("do_daemons+fuses", function() for _ = 1, 10 do do_daemons(AFTER); do_fuses(AFTER) end end)
  alone("runners (monsters move)", function() for _ = 1, 10 do runners() end end)
  collectgarbage("collect")
  note("HEAP " .. math.floor(collectgarbage("count")))
  note("MARKS " .. (function() local t = {} for _, m in ipairs(marks) do t[#t + 1] = m[1] .. "=" .. m[2] end return table.concat(t, ";") end)())
end)
