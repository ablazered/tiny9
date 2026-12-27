-- Screenshot autopilot. The runner dumps the screen when the save data at offset 512 changes to "SHOT <n> <name>".
local FORCE, hturn, nshot = {}, 0, 0
local PLAN = {
  [1] = { sector = 3 },
  [2] = { sector = 12 },
  [3] = { sector = 14 },
  [4] = { sector = 2, moves = 3 },
  [5] = { say = true },
  [6] = { sector = 6, prize = true },
  [7] = { sector = 6, prize = true, money = 2 },
  [8] = { say = true },
}
local real_take, real_spin, real_adware, real_waitkey = take_turn, spin, adware, waitkey
waitkey = function(ms)
  if ms == INF then KEY = false; delay(150) end
  return real_waitkey(ms)
end
take_turn = function()
  if PL[CP].human then
    hturn = hturn + 1
    local pl = PLAN[hturn] or {}
    if S.stage == 7 then pl = { say = true } end
    FORCE.sector = pl.sector
    BOT.say_word, BOT.take_prize, BOT.take_money, BOT.money_after, BOT.offer = pl.say or false, pl.prize or false, pl.money ~= nil, pl.money or 0, 0
    if pl.moves then S.moves = pl.moves end
  end
  return real_take()
end
spin = function()
  local i = real_spin()
  if FORCE.sector then
    i = FORCE.sector; FORCE.sector = nil
    S.sector = i << 1; V.wheel = S.sector
    yield()
  end
  return i
end
adware = function()
  real_adware()
  if S.stage == 2 then S.stage = 6 end
end
local function hand_on() return V.hand == true end
local function typed() return BOT.asking() end
local function moving() return V.anim ~= nil and V.anim.spr ~= "player" end
local function scr(n) return function() return V.scr == n end end
local function has(k) return function() return V[k] ~= nil end end
local function settled() return V.slide ~= nil and V.slide.y < 190 end
local WANT = {                                             -- Each entry: phase, frames in the phase before the screenshot, name, optional condition on the screen contents.
  { "splash-logo", 3, "01-splash-logo" }, { "splash-title", 100, "02-splash-title" }, { "splash-help", 3, "03-title-help" },
  { "intro", 10, "04-intro" }, { "name", 20, "05-name-entry", typed }, { "theme", 30, "06-theme" }, { "decide", 25, "07-decision", moving },
  { "spin", 45, "08-wheel" }, { "sector", 30, "09-sector" }, { "pick", 15, "10-letter-pick", hand_on },
  { "assist", 120, "11-helper", has("as") }, { "plus", 3, "12-plus", hand_on }, { "tell", 20, "13-word-entry", typed },
  { "box-rise", 25, "14-box-rise", has("bx") }, { "box-closed", 45, "15-box-shuffle", has("bx") },
  { "box-pick", 3, "16-box-pick", moving }, { "box-result", 5, "17-box-result", has("bx") }, { "prize-ask", 40, "18-prize-ask", has("dec") },
  { "prize-text", 3, "19-prize-text", scr("prize") }, { "rain", 25, "20-money-rain", scr("prize") }, { "adware", 3, "21-advertisement", settled },
  { "end", 3, "22-final", scr("end") }, { "top8", 3, "23-top8", settled },
}
local seen, plog, lastph = {}, {}, nil
local update_bot = _update60
function _update60()
  update_bot()
  local ph = V.phase
  if ph ~= lastph then
    lastph = ph
    plog[#plog + 1] = frame() .. ":" .. tostring(ph) .. "/" .. S.stage .. "/" .. hturn
    if #plog > 60 then table.remove(plog, 1) end
    save_put(1000, table.concat(plog, " ") .. "\n")
  end
  for i, w in ipairs(WANT) do
    if ph == w[1] and not w.done and (not w[4] or w[4]()) then
      seen[i] = (seen[i] or 0) + 1
      if seen[i] >= w[2] then
        w.done = true
        nshot = nshot + 1
        save_put(512, string.format("%-60s", "SHOT " .. nshot .. " " .. w[3]))
      end
    end
  end
  if frame() % 600 == 0 then save_put(700, string.format("%-60s", (V.phase or "?") .. " stage=" .. S.stage .. " ht=" .. hturn)) end
  if WANT[#WANT].done and ph ~= "top8" then save_put(512, "DONE") end
  if frame() > 600000 then save_put(512, "DONE") end
end
