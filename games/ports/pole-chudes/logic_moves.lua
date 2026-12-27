local function quiet_letters(word)
  npcs(); round(word); CP = 0
end
test(function()
  quiet_letters("КОШКА")
  PL[0].score = 10
  local found = run_blocking(function() return open_letter(LIDX["К"], 0, 30) end, press_a)
  expect(found == true, "К is in КОШКА")
  expect(V.word.open[1] and V.word.open[4] and not V.word.open[2] and not V.word.open[5], "both places of К open, the others stay")
  expect(S.remaind == 3, "3 letters remain after К (КОШКА has 5): " .. S.remaind)
  expect(PL[0].score == 30, "points are set to the caller's sum once, not once per place: " .. PL[0].score)
  expect(S.avail[LIDX["К"]] == false and V.strip[LIDX["К"]] == 4, "the letter is crossed out on the strip")
  expect(V.as == nil, "the helper has left the board")
  local again = run_blocking(function() return open_letter(LIDX["Я"], 0, 99) end, press_a)
  expect(again == false and S.remaind == 3 and PL[0].score == 30, "a missing letter changes nothing")
  PL[0].human = true
  S.moves = 0
  run_blocking(function() return open_letter(LIDX["О"], 0, 30) end, press_a)
  run_blocking(function() return open_letter(LIDX["Ю"], 0, 30) end, press_a)
  expect(S.moves == 1, "a human's successful move counts for the boxes, a miss does not: " .. S.moves)
  PL[0].human = false
  S.moves = 0
  run_blocking(function() return open_letter(LIDX["Ш"], 0, 30) end, press_a)
  expect(S.moves == 0, "computer moves do not count for the boxes (DOS-first)")
end)
local real_spin, real_pick, real_plus, real_rand, real_decision, real_talk = spin, pick_letter, pick_plus, rand, decision, yak_talk
local function turn(sector, letter, score, human)
  quiet_letters("КОШКА")
  PL[0].score = score
  local picks = 0
  spin = function() S.sector = sector << 1; return sector end
  pick_letter = function() picks = picks + 1; return LIDX[letter] end
  pick_plus = function() picks = picks + 1; return 2 end
  local r = run_blocking(function() return take_turn() end, press_a)
  spin, pick_letter, pick_plus = real_spin, real_pick, real_plus
  return r, PL[0].score, picks
end
test(function()
  local r, sc = turn(3, "О", 10)
  expect(r == "again" and sc == 30, "20 points + letter present: same player, 10 + 20 = 30: " .. tostring(r) .. " " .. sc)
  r, sc = turn(3, "Я", 10)
  expect(r == "next" and sc == 10, "20 points + letter missing: turn passes, score stays")
  r, sc = turn(0, "О", 10)
  expect(r == "again" and sc == 20, "x2 doubles the score when the letter is present: " .. sc)
  r, sc = turn(2, "О", 10)
  expect(r == "again" and sc == 40, "x4 multiplies by four: " .. sc)
  r, sc = turn(0, "Я", 10)
  expect(r == "next" and sc == 10, "x2 with a missing letter changes nothing")
  local picks
  r, sc, picks = turn(14, "О", 70)
  expect(r == "next" and sc == 0 and picks == 0, "bankrupt: score 0, turn passes, no letter asked")
  for _, z in ipairs({ 4, 10 }) do
    r, sc, picks = turn(z, "О", 70)
    expect(r == "next" and sc == 70 and picks == 0, "sector " .. z .. " is the zero: turn passes, score stays")
  end
  r, sc = turn(12, "О", 70)
  expect(r == "again" and sc == 70 and V.word.open[2], "PLUS opens the letter of the chosen place without points")
  expect(S.remaind == 4, "one letter opened by PLUS: " .. S.remaind)
  local seen = {}
  yak_talk = function(a, b) seen[#seen + 1] = a .. "|" .. b end
  r, sc, picks = turn(1, "О", 0)
  yak_talk = real_talk
  expect(seen[2] == "У вас 5 очков!|Назовите букву!", "the host announces the sector value: " .. tostring(seen[2]))
  r, sc, picks = turn(6, "О", 10)
  expect(r == "again" and PL[0].spr ~= nil and picks == 1, "a computer on PRIZE always plays on (DOS-first), the letter is asked")
end)
test(function()
  local function box_turn(human, answer, moves)
    npcs()
    PL[1] = { spr = human and "player" or "c_ia", name = "Т", score = 0, human = human, vis = true, nshow = true }
    round("КОШКА"); CP = 1; S.moves = moves
    rand = function(n) if n == 20 then return 4 end return real_rand(n) end
    decision = function(l1, l2, p1, p2) if l1 == "" then return answer end return 1 end
    spin = function() S.sector = 8; return 4 end
    local r = run_blocking(function() return take_turn() end, press_a)
    rand, decision, spin = real_rand, real_decision, real_spin
    return r, PL[1].score
  end
  local r, sc = box_turn(true, 0, 3)
  expect(sc == 100 and S.moves == 0, "the right box (left) gives +100, the counter is reset: " .. sc .. " " .. S.moves)
  r, sc = box_turn(true, 1, 3)
  expect(sc == 0, "the wrong box gives nothing: " .. sc)
  r, sc = box_turn(true, 0, 2)
  expect(sc == 0, "two moves are not enough for the boxes")
  r, sc = box_turn(false, 0, 3)
  expect(sc == 0 and V.bx == nil, "a computer is not offered the boxes (DOS-first)")
end)
test(function()
  local function told(word)
    npcs(); round("КОШКА"); CP = 1
    PL[1] = { spr = "player", name = "Т", score = 40, human = true, vis = true, nshow = true }
    BOT.told = word
    return (run_blocking(function() return tell_word() end))
  end
  expect(told("КОШКА") == "won" and PL[1].spr == "player" and PL[1].score == 40, "the right word wins the stage, the player stays")
  expect(told("КОШКУ") == "removed" and PL[1].spr == nil and PL[1].human == false, "a wrong word removes the player from the stage")
  expect(V.typing == nil, "typing mode is left")
  expect(told("КОШ") == "removed", "a short word is wrong")
  expect(told("кошка") == "won", "lower case is the same word")
  expect(told("KOШKA") == "again" and PL[1].spr == "player", "a Latin letter in the word is not judged: the turn is asked again")
  expect(told("КО ШКА") == "won", "a space in the word is ignored")
  BOT.cancel = true
  expect(told("КОШКА") == "again" and PL[1].spr == "player", "a cancel goes back to the choice of the turn and keeps the player")
  BOT.cancel, BOT.told = false, nil
end)
test(function()
  local talks, offers = {}, 0
  yak_talk = function(a, b) talks[#talks + 1] = a .. "|" .. b end
  local function ceremony(answers)
    talks, offers = {}, 0
    npcs(); round("КОШКА"); CP = 1
    PL[1] = { spr = "player", name = "Т", score = 40, human = true, vis = true, nshow = true }
    decision = function() offers = offers + 1; return answers[offers] or 1 end
    V.q = {}
    run_blocking(function() prize_ceremony() end, press_a)
    decision = real_decision
  end
  ceremony({ 0, 0, 0, 0 })
  local want = { "ПРИЗ или|СТО рублей?", "ПРИЗ или|ТЫЩА рублей?", "ПРИЗ или|СТО ТЫЩ рублей?", "ПРИЗ или|МИЛЛИОН рублей?", "Забирайте|свой ПРИЗ!" }
  expect(table.concat(talks, ";") == table.concat(want, ";"), "the host bargains up to МИЛЛИОН and then gives the prize: " .. table.concat(talks, ";"))
  expect(PL[1].spr == nil and V.scr == "stage" and V.keep == false, "the human leaves the stage, the stage screen is back")
  expect(V.etext == nil, "the prize text is gone after the screen")
  ceremony({ 0, 0, 1 })
  expect(talks[#talks] == "Забирайте|свои ДЕНЬГИ!" and #V.q == 100, "money at the third offer rains 100 notes (j = 10000): " .. #V.q)
  ceremony({ 1 })
  expect(talks[2] == "Забирайте|свои ДЕНЬГИ!", "money at the first offer")
  yak_talk = real_talk
end)
