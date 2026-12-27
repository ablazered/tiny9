local function pick_letter()                               -- returns the alphabet index 0..31
  local p = PL[CP]
  local i
  if p.human then
    H.mode, H.min, H.max, H.ofs, H.step, H.on = "strip", 0, 31, 0, 1, true
    V.phase = "pick"
    V.hand = true
    while true do
      i = H.ofs
      if waitkey(0) then
        if not S.avail[i] then sound(1000, 32) else break end
      end
      yield()
    end
    V.hand, H.on = nil, false
  elseif S.remaind * 2 < #S.word and rand(S.stage + 2) > 0 then
    repeat i = LIDX[S.word[rand(#S.word) + 1]] until S.avail[i]
  else
    repeat i = rand(32) until S.avail[i]
  end
  return i
end
local function pick_plus()
  local p = PL[CP]
  if p.human then
    H.mode, H.min, H.max, H.ofs, H.step, H.on = "word", 0, #S.word - 1, 0, 1, true
    V.phase = "plus"
    V.hand = true
    local n
    while true do
      n = H.ofs + 1
      if waitkey(0) then
        if not S.avail[LIDX[S.word[n]]] then sound(1000, 32) else break end
      end
      yield()
    end
    V.hand, H.on = nil, false
    return n
  end
  local n
  repeat n = rand(#S.word) + 1 until S.avail[LIDX[S.word[n]]]
  return n
end
local STEP = { [0] = 3, 10, 0, 12 }
local ASPR = { [0] = "as_m1", "as_m3", "as_m2", "as_m3" }
local function open_letter(i, n, size)
  local p = PL[CP]
  sound(100, 32)
  local ch = ALPHABET[i]
  S.avail[i] = false
  if not p.human then ptalk(CP, n == 0 and ("Буква " .. ch) or (n .. "-я буква")) end
  for f = 0, 3 do
    V.strip[i] = f < 3 and f + 1 or 4
    local segs = {}
    for j = 1, 10 do pw(segs, f * 100 + j * 10 + 50, 1); pw(segs, 0, j // 5 + (f << 2)) end
    playsegs(segs)
  end
  yak_silent()
  local pos, k = {}, 0
  for j = #S.word - 1, 0, -1 do
    if S.word[j + 1] == ch then k = k + 1; pos[k] = j end
  end
  S.remaind = S.remaind - k
  if k == 0 then
    yak_talk("Нет такой буквы!", "Переход хода..")
    return false
  end
  if p.human then S.moves = S.moves + 1 end                -- three successful moves of a human earn the box game
  if n == 0 then
    yak_talk("Есть такая буква!", "Браво!!")
    waitkey(2000)
  end
  local segs = {}
  for f = 20, 100 do pw(segs, f, 1); pw(segs, 0, (100 - f) // 5) end
  playsegs(segs)
  yak_silent()
  V.phase = "assist"
  local ph, x = 0, 40
  repeat
    if k > 0 and x >= S.wx + pos[k] * 16 then
      V.as = { "as_stay", x }
      waitkey(500)
      V.word.open[pos[k] + 1] = true
      k = k - 1
      waitkey(150)
    else
      ph = (ph + 1) & 3
      x = x + STEP[ph]
      V.as = { ASPR[ph], x }
      sound(rand(100) + 1000, 7)
    end
    delay(50)
  until x >= 582
  V.as = nil
  segs = {}
  for f = 100, 20, -1 do pw(segs, f, (100 - f) // 10); pw(segs, 0, 1) end
  playsegs(segs)
  p.score = size
  update_money(CP)
  return true
end
local function tell_word()
  V.phase = "tell"
  V.typing = true
  yield()                                                  -- the empty cells are drawn once before the keyboard covers them
  local told, raw = ask_letters("Слово", #S.word)
  V.typing = nil
  if not told then return "again" end
  if #told ~= (utf8.len((raw:gsub("%s", ""))) or -1) then return "again" end   -- input with a non-Russian character (such as a Latin letter or a digit) is not judged
  if table.concat(told) == table.concat(S.word) then
    yak_talk("Вы совершенно", "правы!!")
    waitkey(2500)
    yak_silent()
    return "won"
  end
  yak_talk("Неправильно! Вы", "покидаете игру!")
  remove_player()
  return "removed"
end
