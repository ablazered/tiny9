local S = { stage = 0, winner = 3, charid = 0, sector = 0, avail = {}, moves = 0, remaind = 0, word = {}, wx = 0 }
local LIDX = {}
for i = 0, 31 do LIDX[ALPHABET[i]] = i end
local function ask_letters(prompt, max)                    -- Returns the list of letters and the typed text, or nil after a cancel.
  kbd_open(prompt, "", max, KBD_UPPER)
  local r = kbd()
  while r == nil do yield(); r = kbd() end
  if r then return typed_letters(r, max), r end
end
local function new_chars()
  S.chars = {}
  for i, c in ipairs(CHARS0) do S.chars[i] = c end
  for _ = 100, 0, -1 do
    local j, k = rand(#S.chars) + 1, rand(#S.chars) + 1
    S.chars[j], S.chars[k] = S.chars[k], S.chars[j]
  end
end
local function stage_setup()
  V.scr, V.stage, V.word, V.typing, V.bub, V.pb = "stage", S.stage + 1, nil, nil, nil, nil
  V.strip, V.wheel, V.yb = {}, 0, "pas"
  eyes("open", 209)
  for i = 0, 31 do S.avail[i] = true end
  for k = 0, 2 do local p = PL[k]; p.vis, p.lbl, p.money = false, false, nil end
  yak_talk("Представляю", "участников!")
  V.phase = "intro"
end
local function remove_player()
  local p = PL[CP]
  p.spr, p.lbl, p.money, p.human = nil, false, nil, false
  V.wheel = S.sector
end
local function presentation()
  for j = 0, 2 do
    local p = PL[j]
    p.lbl, p.capvis, p.nshow = true, true, false
    for i = 3, 0, -1 do
      p.capvis = (i & 1) == 0
      sound(i * 10 + 100, 20); delay(120)
    end
    sound(50, 100)
    if j ~= S.winner then
      p.name, p.score, p.human = "", 0, false
      if j > 0 and j <= NH then
        yak_silent(); yak_talk("Пожалуйста,", "представьтесь!")
        p.spr = "player"
        V.phase = "name"
        yield()                                             -- Draw the screen once before the keyboard covers the screen.
        local l, raw = ask_letters("Имя", 10)
        p.name = table.concat(l or {})
        if p.name == "" and raw and raw:find("%S") then p.name = "ИГРОК" end   -- Text without Cyrillic letters (from a Latin keyboard) also counts as a name.
        if p.name == "" and j == 1 then p.name = "ИГРОК" end   -- Seat 2 is always human, so an empty name gets a default there.
        p.human = p.name ~= ""
      end
      if p.name == "" then
        local c = S.chars[S.charid + 1]
        p.spr, p.name = c[1], c[2]
        S.charid = (S.charid + 1) % #S.chars
      end
      p.human = p.human or false
      if p.human then p.spr = "player" end
    end
    p.vis, p.nshow = true, true
    V.wheel = 0
    update_money(j)
    delay(500)
  end
  S.winner = 3
end
local function select_word()
  local cur = rand(#QUESTIONS) + 1
  S.word = letters_of(QUESTIONS[cur][1])
  S.remaind = #S.word
  S.wx = 121 + 12 * 16 - ((S.remaind >>> 1) << 4)
  V.word, V.wx = { l = S.word, open = {} }, S.wx
  yak_silent(); yak_talk("Начинаем игру!", "Загадано слово:")
  waitkey(2500)
  yak_silent(); yak_talk("Тема:", QUESTIONS[cur][2])
  V.phase = "theme"
  waitkey(INF)
  yak_silent()
end
