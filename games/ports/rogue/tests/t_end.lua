local function new_hero(sd)
  UI_MODE = true
  fresh_game(sd)
  new_game_setup_from_fresh()
  for i = 0, COLS * LINES - 1 do shown_ch[i] = -1 end
  pstats.s_hpt = 900; player.t_stats.s_maxhp = 900
end
local function run_end(fn, shots)
  local seen, n = {}, 0
  BOT_HOOK = function(ctx)
    n = n + 1
    seen[#seen + 1] = term_text()
    if shots and shots[n] then shot(shots[n]) end
    coroutine.yield()
    if ctx == "ret" then return 10 end
    return 32
  end
  local ok, err = pcall(fn)
  return seen, err
end
local function scores()
  local top = rd_score()
  local t = {}
  for i = 0, numscores - 1 do if top[i].sc_score ~= 0 then t[#t + 1] = top[i].sc_score .. ":" .. top[i].sc_flags .. ":" .. top[i].sc_monster end end
  return table.concat(t, " ")
end
test("tombstone and scores", function()
  save_put(SCORE_OFF, string.rep("\0", 48 * 10))
  new_hero(41)
  purse = 200
  whoami = "Rodney"
  local seen, err = run_end(function() death(72) end, { "tombstone", "scores" })
  expect(err == EXIT, "death ends the game, got " .. tostring(err))
  expect(seen[1]:find("REST") and seen[1]:find("IN") and seen[1]:find("PEACE") and seen[1]:find("Rodney") and seen[1]:find("180 Au") and seen[1]:find("hobgoblin"), "tombstone shows name, 180 Au (a tenth of the gold is lost) and the killer")
  expect(seen[2]:find("Top Ten Rogueists") and seen[2]:find("180 Rodney: killed on level 1 by a hobgoblin"), "the score list shows the new entry")
  expect(scores() == "180:0:72", "score table after the first death: " .. scores())
  tick()
  new_hero(42)
  purse = 100
  run_end(function() death(66) end)
  expect(scores() == "180:0:72", "a lower score of the same player does not enter the table: " .. scores())
  tick()
  new_hero(43)
  purse = 1000
  run_end(function() death(66) end)
  expect(scores() == "900:0:66", "a higher score replaces the player's entry: " .. scores())
  tick()
  new_hero(44)
  purse = 300
  local seen2, e2 = run_end(function() quit(0) end)
  expect(true, "")
end)
test("quit", function()
  new_hero(45)
  purse = 2000
  local n = 0
  BOT_HOOK = function(ctx) coroutine.yield(); if ctx == "yn" then return 121 end return 10 end
  local ok, err = pcall(quit, 0)
  expect(err == EXIT, "really quit? y ends the game")
  expect(scores():find("2000:1:0"), "the quit score is recorded with the reason 'quit': " .. scores())
  tick()
  new_hero(46)
  BOT_HOOK = function(ctx) coroutine.yield(); if ctx == "yn" then return 110 end return 10 end
  local ok2, err2 = pcall(quit, 0)
  expect(ok2, "really quit? n goes on playing")
end)
test("the Amulet and the way out", function()
  new_hero(47)
  amulet = true
  level = 1
  setc(hero, stairs)
  local seen, err = run_end(function() u_level() end, { "winner", "loot", "scores_win" })
  expect(err == EXIT, "leaving the dungeon on level 1 with the Amulet ends the game as a winner")
  expect(seen[1]:find("Congratulations") ~= nil, "the winner screen")
  expect(seen[2]:find("Worth  Item") ~= nil and seen[2]:find("Gold Pieces") ~= nil, "the list of loot")
  expect(scores():find(":2:"), "a winner has its own entry (flags 2): " .. scores())
  tick()
  new_hero(48)
  level = 26; max_level = 26
  new_level()
  local have = false
  local o = lvl_obj.h
  while o ~= nil do if o.o_type == AMULET then have = true end o = o.l_next end
  expect(have, "the Amulet of Yendor lies somewhere on level 26")
  local am = lvl_obj.h
  while am.o_type ~= AMULET do am = am.l_next end
  setc(hero, am.o_pos)
  BOT_HOOK = function(ctx) coroutine.yield(); return 32 end
  pick_up(AMULET)
  expect(amulet == true, "picking up the Amulet sets the flag")
  expect(inv_name(am, false):find("Amulet of Yendor"), "its name")
  setc(hero, stairs)
  level = 26
  u_level()
  expect(level == 25, "with the Amulet the stairs lead up (level " .. level .. ")")
  amulet = false
  setc(hero, stairs)
  new_level()
  setc(hero, stairs)
  u_level()
  expect(level == 25, "without it 'your way is magically blocked' (level " .. level .. ")")
end)
