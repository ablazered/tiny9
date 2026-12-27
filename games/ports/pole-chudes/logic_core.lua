-- Tests yield because the engine allows 2M VM instructions per update(). pole_chudes_test.c reads the report at save offset 512.
local fails, notes = {}, {}
local function expect(c, msg) if not c then fails[#fails + 1] = msg end end
local function note(s) notes[#notes + 1] = s end
local tests = {}
local function test(fn) tests[#tests + 1] = coroutine.create(fn) end
local game_update = _update60
local nticks = 0
local function tick(n)
  for _ = 1, n or 1 do
    game_update()
    nticks = nticks + 1
    if nticks % 120 == 0 then yield() end
  end
end
local function run_blocking(fn, onframe, maxframes)
  local co = cocreate(fn)
  local out, frames = nil, 0
  CL = NOW
  while true do
    NOW = NOW + FMS
    if onframe then onframe(frames) end
    local ok, a, b = coresume(co)
    if not ok then fails[#fails + 1] = "error in blocking run: " .. tostring(a); return nil, frames end
    frames = frames + 1
    if costatus(co) == "dead" then out = a; return out, frames, b end
    if frames % 600 == 0 then yield() end
    if frames > (maxframes or 200000) then fails[#fails + 1] = "blocking run does not end"; return nil, frames end
  end
end
local function press_a(f) if f % 10 == 5 then KEY = true end end
local function new_game(nh, seed)
  NH, ENTROPY, played = nh, seed or 1, true
  KEY, ENT, H.on, V.keep, V.hand, V.phase = false, false, false, false, nil, nil
  BOT.cancel = false
  BOT.say_word, BOT.take_prize, BOT.take_money = false, false, false
  NOW, CL = 0, 0
  CO = cocreate(function() while true do game() end end)
end
local function seats(spec)
  for k = 0, 2 do
    local s = spec[k + 1]
    PL[k] = { spr = s[1], name = s[2], score = s[3], human = s[4] or false, vis = true, nshow = true }
  end
end
local function round(word, remaind_open)
  S.word = letters_of(word)
  S.remaind = #S.word
  S.wx = 121 + 12 * 16 - ((#S.word >>> 1) << 4)
  V.word = { l = S.word, open = {} }
  V.strip = {}
  for i = 0, 31 do S.avail[i] = true end
  S.moves, S.stage = 0, 0
end
local function npcs() seats({ { "c_owl", "СОВА", 0 }, { "c_ia", "ИА-ИА", 0 }, { "c_rabbit", "КРОЛИК", 0 } }) end
