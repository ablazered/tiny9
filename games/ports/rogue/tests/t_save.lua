local function play_bot(n)
  BOT = {}
  BOT_HOOK = function(ctx) local k = bot_key(ctx); coroutine.yield(); return k end
  for _ = 1, n do
    command()
    if level > 1 and (BOT.stop or 0) == 0 then BOT.stop = 1 end
  end
end
local function digest() return item_state() .. "\n" .. term_text() end
test("save image continues identically", function()
  local sizes = {}
  for _, sd in ipairs({ 3, 7 }) do
    fresh_game(sd)
    new_game_setup_from_fresh()
    pstats.s_hpt = 900; player.t_stats.s_maxhp = 900
    local real_death = death
    death = function(m) error("DEATH", 0) end
    play_bot(300)
    local img = game_state_string()
    sizes[#sizes + 1] = #img
    play_bot(200)
    local a = digest()
    game_state_restore(img)
    play_bot(200)
    local b = digest()
    death = real_death
    expect(a == b, "seed " .. sd .. ": the restored game does not continue like the original")
    expect(#img < 40000, "seed " .. sd .. ": save image " .. #img .. " bytes")
    tick()
  end
  note("save images after 300 commands: " .. table.concat(sizes, ", ") .. " bytes (the save area is 65536, the game starts at 1024)")
end)
test("worst case image", function()
  fresh_game(5)
  new_game_setup_from_fresh()
  for l = 2, 26 do level = l; new_level(); tick() end
  for i = 1, 20 do local o = new_thing(); add_pack(o, true) end
  for i = 1, 6 do local m = new_item(); local c = {}; find_floor(nil, c, false, true); new_monster(m, randmonster(false), c) end
  local img = game_state_string()
  note("worst case image (level 26, full pack, " .. inpack .. " pack letters): " .. #img .. " bytes")
  expect(#img + GAME_OFF + 16 < 65536, "the image fits the save area: " .. #img)
end)
test("save command and restore", function()
  UI_MODE = false
  fresh_game(9)
  new_game_setup_from_fresh()
  pstats.s_hpt = 900; player.t_stats.s_maxhp = 900
  local real_death = death
  death = function(m) error("DEATH", 0) end
  play_bot(60)
  local want = digest():gsub("[^\n]*\n", "", 1)
  local lv, hy, hx, gold = level, hero.y, hero.x, purse
  file_name = "rogue.save"
  local script = { 121, 32 }
  BOT_HOOK = function(ctx) if #script > 0 then return table.remove(script, 1) end return 32 end
  tick()
  local ok, err = pcall(save_game)
  tick()
  expect(not ok and err == EXIT, "save_game ends the program (my_exit), got " .. tostring(err))
  expect(saved_game_exists(), "the save image is in the save area")
  fresh_game(10)
  level, purse = 1, 0
  tick()
  local game = coroutine.create(function() rogue_main() end)
  BOT_HOOK = function(ctx) if ctx == "yn" then return 121 end error("STOP", 0) end
  FIXED_SEED = nil
  local okr, e2 = coroutine.resume(game)
  expect(not okr and e2 == "STOP", "rogue_main asked, restored and went to the command prompt: " .. tostring(e2))
  expect(level == lv and hero.y == hy and hero.x == hx and purse == gold, "restored: level " .. level .. " hero " .. hero.y .. "," .. hero.x)
  expect(not saved_game_exists(), "a restored save is consumed")
  death = real_death
end)
