
function state_hints()
  if state == "title" then return title_ask and {A = "new game", B = "keep save"} or (title_info[title_sel] and {A = "continue", Y = "new game"} or {A = "start"}), "pin" end
  if state == "ksc" then
    if pad_menu then return {A = "launch", B = "close"}, "pin" end
    return {A = "enter", B = "main menu", Y = "tracking"}, "pin"
  end
  if state == "vab" then
    if vab_menu then return {A = "choose", B = "close"}, "pin" end
    if vab.held then
      local t = {A = "place", B = "delete part", ud = "attach point", start = "launch"}
      if vab.held.radial then t.lr = "symmetry" end
      return t, "pin"
    end
    if vab.focus == "parts" then return {A = "grab part", B = "space center", X = "craft list", Y = "menu", start = "launch"}, "pin" end
    if vab.focus == "craft" then return {A = "grab part", B = "parts", X = "stages"}, "pin" end
    return {lr = "move stage", B = "parts", X = "parts"}, "pin"
  end
  if state == "scr" then
    local id = scr.id
    if id == "rnd" then return {A = "research", B = "back"}, "pin" end
    if id == "mc" then return scr.tab == 1 and {A = "accept", Y = "decline", X = "active", B = "back"} or {X = "available", B = "back"}, "pin" end
    if id == "ac" then return {A = "hire", B = "back"}, "pin" end
    if id == "adm" then return {A = "upgrade", B = "back"}, "pin" end
    return {A = "fly", Y = "recover/terminate", B = "back"}, "pin"
  end
  if state == "results" then return revert_save and {A = "space center", Y = "revert VAB", X = "relaunch"} or {A = "space center"}, "pin" end
  if state ~= "flight" or not act then return nil end
  local v = act
  if sci_box then return {A = "keep data", Y = act_ant() and "transmit" or nil, B = "discard"}, "pin" end
  if ymenu then return {A = "choose", B = "close", X = "altitude ASL/AGL"}, "pin" end
  if nodeedit then return {ud = node_handle == 1 and "prograde ΔV" or "radial ΔV", lr = "node time", A = "other handle", B = "delete node", X = "zoom", Y = "done", start = "warp to node", select = "to Ap/Pe"} end
  if v.chute and not v.landed then return {start = pw < 4 and "faster time" or nil, select = pw > 1 and "slower time" or nil, A = "stage", X = "map view", Y = "actions"}, "pin" end
  local last = map_after(mapview) == 0
  local t = {X = mapview == 0 and "map view" or last and "flight view" or "zoom out", Y = "actions", start = "warp up", select = "warp down"}
  if v.kind == "kerbal" then t.A = v.landed and "jump" or nil t.dpad = v.landed and "walk" or "jetpack" return t end
  t.ud, t.lr, t.A, t.B = "throttle", "pitch", "stage", "SAS mode"
  return t
end
function game_hints()
  if not hints then return end
  local t, f = state_hints()
  if t then hints(t, f) else hints() end
end
