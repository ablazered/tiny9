local CP = 0
local function eyes(st, y) V.ye, V.ey = st, y end
local function yak_silent()
  V.bub = nil
  speech_sound()
  V.yb = "pas"; eyes("open", 209)
end
local function yak_talk(s1, s2)
  speech_sound()
  eyes("close", 209); delay(200); eyes("open", 209); delay(150); eyes("close", 209); delay(150)
  V.yb = "act"; eyes("close", 201)
  for _ = 2, 0, -1 do
    speech_sound()
    V.yb = "pas"; eyes("open", 209); delay(rand(2) * 200 + 100)
    V.yb = "act"; eyes(nil, 201); delay(rand(2) * 50 + 100)
  end
  V.bub = { s1, s2 }
  speech_sound()
  eyes("open", 201); delay(100); eyes("close", 201); delay(100)
end
local function ptalk(k, text)
  V.pb = { k, text }
  waitkey(1000)
  V.pb = nil
end
local function update_money(k)
  local p = PL[k]
  if p.score == 0 then p.money = "candy"; return end
  local coins = {}
  p.money = coins
  for i = 1, p.score do
    if #coins < 30 then coins[#coins + 1] = { rand(12) - 4, rand(7) - 1 } end
    sound(rand(10) + 50, 2)
  end
  p.money = "pile"
end
-- Returns 0 (left) or 1 (right). A computer player chooses at random unless forced is set. Only computer players show phrases.
local function decision(l1, l2, ph1, ph2, forced)
  local p = PL[CP]
  local res = 0
  if l1 ~= "" then V.dec, V.dk = { l1, l2 }, CP end
  if p.human then
    H.mode, H.min, H.max, H.ofs, H.step, H.on = "dec", 0, 4, 4, 4, true
    V.phase = l1 == "" and "box-pick" or (l1:find("Беру    Беру") and "prize-ask" or "decide")
    local i = 2
    while true do
      if i > H.ofs then i = i - 1 elseif i < H.ofs then i = i + 1 end
      V.anim = { k = CP, spr = DECISION_ANIM[i] }
      delay(100)
      if H.on and waitkey(0) then res = H.ofs >>> 2; H.ofs, H.on = 2, false end
      if i == 2 and H.ofs == 2 then break end
    end
    V.anim = nil
  else res = forced or rand(2) end
  V.dec = nil
  yak_silent()
  if not p.human then ptalk(CP, res == 0 and ph1 or ph2) end
  return res
end
