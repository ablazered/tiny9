-- Test autopilot that drives update() with scripted button presses. Append this code to main.lua to give it access to the locals of main.lua.
local BOT = { f = 0, now = {}, prev = {}, say_word = false, wrong_word = false, take_prize = false, take_money = false, box_side = 0,
              name = "ЗАЯЦ", gap = 18, money_after = 0 }
local FREQ = "ОЕАИНТСРВЛКМДПУЯЫЬГЗБЧЙХЖШЮЦЩЭФЪ"
local function bot_down(b) return BOT.now[b] == true end
local function bot_edge(b) return BOT.now[b] == true and BOT.prev[b] ~= true end
btn = bot_down
btnp = bot_edge
btnr = function(b) return BOT.prev[b] == true and BOT.now[b] ~= true end
local function nav(target, cnt)
  if H.ofs < target then if cnt % 3 == 0 then BOT.now[RIGHT] = true end
  elseif H.ofs > target then if cnt % 3 == 0 then BOT.now[LEFT] = true end
  else return true end
  return false
end
local function first_unused_letter()
  for _, c in utf8.codes(FREQ) do
    local i = c - 0x410
    if S.avail[i] then return i end
  end
  return 0
end
local waited = 0
local kbd_wait
function BOT.decide()
  BOT.prev, BOT.now = BOT.now, {}
  BOT.f = BOT.f + 1
  local f = BOT.f
  if kbd_wait then return end
  if H.on then
    waited = waited + 1
    if H.mode == "strip" then
      if nav(first_unused_letter(), waited) and waited % 8 == 0 then BOT.now[A] = true end
    elseif H.mode == "word" then
      local t = 0
      for i, ch in ipairs(S.word) do if S.avail[LIDX[ch]] then t = i - 1; break end end
      if nav(t, waited) and waited % 8 == 0 then BOT.now[A] = true end
    else
      local d = V.dec and V.dec[1] or ""
      local left
      if d:find("Скажу") then left = BOT.say_word
      elseif d:find("Беру   Буду") then left = BOT.take_prize
      elseif d:find("Беру    Беру") then BOT.offer = (BOT.offer or 0) + (waited == 4 and 1 or 0); left = not (BOT.take_money and BOT.offer > BOT.money_after)
      else left = BOT.box_side == 0 end
      if waited > 3 and waited < 12 then BOT.now[left and LEFT or RIGHT] = true end
      if waited > 30 and waited % 10 == 0 then BOT.now[A] = true end
    end
    return
  end
  waited = 0
  if V.slide and V.phase ~= "adware" and V.phase ~= "top8" then return end
  if f % BOT.gap == 0 then BOT.now[A] = true end
end
kbd_open = function() kbd_wait = 0; return true end
kbd = function()
  if not kbd_wait then return nil end
  kbd_wait = kbd_wait + 1
  if kbd_wait < 60 then return nil end
  kbd_wait = nil
  if BOT.cancel then return false end
  if V.phase ~= "tell" then return BOT.name end
  if BOT.told then return BOT.told end
  local told = {}
  for i, ch in ipairs(S.word) do told[i] = BOT.wrong_word and ALPHABET[(LIDX[ch] + 1) % 32] or ch end
  return table.concat(told)
end
function BOT.asking() return kbd_wait ~= nil end
local update_game = _update60
function _update60()
  BOT.decide()
  update_game()
end
