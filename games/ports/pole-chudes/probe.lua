-- Test probe appended after main.lua. PROBE_MODE: 1 random buttons, 2 three computers, 3 one human. Results go to save offset 512.
local seen, last_sig, run, maxrun, games, was_top, stuck = {}, "", 0, 0, 0, false, ""
local alias = { assist = "open", tell = "word", ["box-rise"] = "box", ["prize-ask"] = "prize" }
if PROBE_MODE == 2 then NH = 0 end
if PROBE_MODE >= 2 then function _draw() end end
local update_game = _update60
local function note(s)
  if not seen[s] then seen[s] = true; seen[#seen + 1] = s end
end
local function sig()
  local sc = 0
  for k = 0, 2 do sc = sc + PL[k].score + (PL[k].spr and 1 or 0) end
  return table.concat({ V.scr, tostring(V.phase), S.stage, CP, S.remaind, sc, V.bub and V.bub[1] or "", V.wheel }, ",")
end
function _update60()
  update_game()
  note(V.scr)
  if V.phase then note(alias[V.phase] or V.phase) end
  if V.phase == "top8" and not was_top then games = games + 1 end
  was_top = V.phase == "top8"
  local s = sig()
  if s == last_sig then run = run + 1 else run, last_sig = 0, s end
  if run > maxrun then maxrun, stuck = run, s end
  save_put(512, table.concat(seen, ",") .. "|maxrun=" .. maxrun .. "|games=" .. games .. "|longest still state: " .. stuck .. "|heapKB=" .. floor(collectgarbage("count")))
end
