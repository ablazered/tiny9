local function reset_top() for i = 1, 8 do TOP[i] = { TOP0[i][1], TOP0[i][2] } end end
test(function()
  local real_take = take_turn
  for _, w in ipairs({ "КОШКА", "СИНТАКСИС", "ОПТИКА" }) do
    npcs(); round(w); S.winner = 3
    local turns, who = 0, {}
    take_turn = function() turns = turns + 1; who[CP] = true; return real_take() end
    local ok = run_blocking(function() return play_stage() end, press_a, 400000)
    take_turn = real_take
    local all_open = true
    for i = 1, #S.word do if not V.word.open[i] then all_open = false end end
    expect(ok == true and S.remaind == 0 and all_open, w .. ": the stage ends when the last letter opens")
    expect(S.winner == CP and S.winner >= 0 and S.winner <= 2, w .. ": the player who opened the last letter wins")
    expect(PL[0].score >= 0 and PL[1].score >= 0 and PL[2].score >= 0, w .. ": no negative score")
    note(w .. ": " .. turns .. " turns")
  end
  npcs(); round("КОШКА"); S.winner = 3
  PL[1].spr = nil
  local who = {}
  take_turn = function() who[CP] = true; return real_take() end
  run_blocking(function() return play_stage() end, press_a, 400000)
  take_turn = real_take
  expect(not who[1] and (who[0] or who[2]), "a player who left the stage is skipped")
  npcs(); round("КОШКА"); S.winner = 3
  take_turn = function() remove_player(); return "removed" end
  local ok = run_blocking(function() return play_stage() end, press_a)
  take_turn = real_take
  expect(ok == false and S.winner == 3, "everybody left: the stage ends without a winner (goto Adware)")
end)
test(function()
  S.stage = 0; S.winner = 3; S.charid = 0; new_chars()
  seats({ { nil, "", 0 }, { nil, "", 0 }, { nil, "", 0 } })
  NH = 0
  run_blocking(function() presentation() end, press_a)
  local names, ok = {}, true
  for k = 0, 2 do
    names[PL[k].name] = true
    ok = ok and PL[k].spr ~= nil and PL[k].human == false and PL[k].vis
  end
  local n = 0
  for _ in pairs(names) do n = n + 1 end
  expect(ok and n == 3, "three computer players get different characters (dpr:Characters)")
  for _, c in ipairs(CHARS0) do for k = 0, 2 do if PL[k].name == c[2] then expect(PL[k].spr == c[1], c[2] .. " has its own picture") end end end
  PL[1].score, PL[1].name, PL[1].spr = 300, "ТЕСТ", "c_owl"
  S.winner = 1
  run_blocking(function() presentation() end, press_a)
  expect(PL[1].score == 300 and PL[1].name == "ТЕСТ" and PL[1].spr == "c_owl", "the winner of the last stage keeps place, name and score")
  expect(PL[0].score == 0 and PL[2].score == 0 and PL[0].name ~= "ТЕСТ", "the others come in with 0 points")
  NH = 1; S.winner = 3
  seats({ { nil, "", 0 }, { nil, "", 0 }, { nil, "", 0 } })
  BOT.name = "Заяц-Ёж 1"
  run_blocking(function() presentation() end, press_a)
  expect(PL[1].name == "ЗАЯЦЕЖ" and PL[1].human and PL[1].spr == "player" and not PL[0].human and not PL[2].human, "the typed name (lower case, Ё, a digit and a dash dropped) makes seat 2 the human player: " .. PL[1].name)
  expect(#typed_letters("абвгдеёжзий", 10) == 10 and table.concat(typed_letters("ЁЖ", 5)) == "ЕЖ", "the name is cut at 10 letters, Ё is Е")
  BOT.name = ""
  seats({ { nil, "", 0 }, { nil, "", 0 }, { nil, "", 0 } })
  run_blocking(function() presentation() end, press_a)
  expect(PL[1].name == "ИГРОК" and PL[1].human, "an empty name keeps the human with a default name")
  BOT.name = "Anna"
  seats({ { nil, "", 0 }, { nil, "", 0 }, { nil, "", 0 } })
  run_blocking(function() presentation() end, press_a)
  expect(PL[1].name == "ИГРОК" and PL[1].human, "a Latin name is not an empty name: the human keeps the default name")
  BOT.cancel = true
  seats({ { nil, "", 0 }, { nil, "", 0 }, { nil, "", 0 } })
  run_blocking(function() presentation() end, press_a)
  expect(PL[1].name == "ИГРОК" and PL[1].human, "a canceled keyboard is an empty name")
  BOT.cancel = false
  NH = 0
end)
test(function()
  local words = {}
  npcs()
  for st = 0, 7 do
    S.stage = st
    run_blocking(function() select_word() end, press_a)
    words[table.concat(S.word)] = true
    expect(S.remaind == #S.word and S.wx == 121 + 12 * 16 - ((#S.word >>> 1) << 4), "board position of the word (dpr:WordPos)")
  end
  local seq, pos = { 9, 9 }, 0
  rand = function(n) if n == #QUESTIONS then pos = pos + 1; return seq[pos] end return real_rand(n) end
  S.stage = 0
  run_blocking(function() select_word() end, press_a)
  local first = table.concat(S.word)
  S.stage = 1
  run_blocking(function() select_word() end, press_a)
  rand = real_rand
  expect(first == QUESTIONS[10][1] and table.concat(S.word) == first and pos == 2, "the same record in two rounds gives the same word (DOS: no repeat rule)")
end)
test(function()
  reset_top()
  npcs()
  S.winner = 3; CP = 1
  PL[1].name, PL[1].score = "ЗАЯЦ", 1500
  run_blocking(function() endgame() end, press_a)
  expect(TOP[1][1] == "ЗАЯЦ" and TOP[1][2] == 1500 and TOP[2][1] == "МАКС" and #TOP == 8 and TOP[8][2] == 70, "1500 points enter at the top, the last one drops out")
  reset_top()
  PL[1].score = 120
  run_blocking(function() endgame() end, press_a)
  expect(TOP[3][2] == 120 and TOP[3][1] == "ЛИСТЬЕВ" and TOP[4][1] == "ЗАЯЦ", "an equal score goes below the old one (strictly smaller is pushed down)")
  reset_top()
  PL[1].score = 50
  run_blocking(function() endgame() end, press_a)
  expect(TOP[8][2] == 60 and TOP[8][1] == "ЛИСТЬЕВ", "a score under the 8th place changes nothing")
  reset_top()
  PL[1].score = 99
  run_blocking(function() endgame() end, press_a)
  local snap = {}
  for i = 1, 8 do snap[i] = TOP[i][1] .. "=" .. TOP[i][2] end
  for i = 1, 8 do TOP[i] = { "?", 0 } end
  top_load()
  local back = {}
  for i = 1, 8 do back[i] = TOP[i][1] .. "=" .. TOP[i][2] end
  expect(table.concat(back, ",") == table.concat(snap, ","), "the table survives a save and a load")
  reset_top(); top_save()
  S.winner = 1; CP = 1
  PL[1].score = 700
  run_blocking(function() endgame() end, press_a)
  expect(V.etext == nil and V.slide == nil and TOP[2][2] == 700, "the final screen and the panel are gone after the table")
end)
test(function()
  new_game(0, 5)
  local stages, phases, last = {}, {}, 0
  for i = 1, 400000 do
    tick()
    if V.stage and V.scr == "stage" then stages[V.stage] = true end
    if V.phase then phases[V.phase] = true end
    if V.phase == "top8" then break end
    if i % 3000 == 0 then
      for k = 0, 2 do expect(PL[k].score >= 0, "negative score in the game") end
    end
    last = i
  end
  local n = 0
  for s = 1, 8 do if stages[s] then n = n + 1 end end
  expect(V.phase == "top8" and n == 8 and S.stage == 8, "the game plays all 8 stages and ends with the table: stage " .. S.stage .. ", " .. n .. " seen")
  expect(phases["after-ad"] and phases["end"], "advertisement pauses between stages and the final screen")
  note("computer game: " .. last .. " frames (" .. string.format("%.1f", last / 60 / 60) .. " min), phases " .. (function() local t = {}; for k in pairs(phases) do t[#t + 1] = k end; table.sort(t); return table.concat(t, ",") end)())
end)
