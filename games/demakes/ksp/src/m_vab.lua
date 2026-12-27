
craft = {name = "Untitled Space Craft", stack = {}}
vab = {cat = 1, sel = 1, scroll = 0, focus = "parts", held = nil, ap = 1, sym = 1, csel = 1, ssel = 1}
function part_unlocked(p) return gmode == 3 or (tech[p.tech] == true) end
function cat_parts(c)
  local o = {}
  for p in all(PART) do if p.cat == c and part_unlocked(p) then add(o, p) end end
  return o
end
function stock_craft(name)
  local function S(list)
    local c = {name = name, stack = {}}
    for e in all(list) do
      if type(e) == "string" then add(c.stack, node(PID[e]))
      else
        local host = c.stack[#c.stack]
        host.rad = {sym = e.sym, list = {}}
        for n in all(e) do add(host.rad.list, node(PID[n])) end
      end
    end
    auto_stage(c)
    return c
  end
  if name == "Jumping Flea" then return S{"Mk16 Parachute", "Mk1 Command Pod", "RT-5 \"Flea\" Solid Fuel Booster"} end
  if name == "Kerbal 1" then return S{"Mk16 Parachute", "Mk1 Command Pod", {sym = 2, "Mystery Goo™ Containment Unit"}, "TD-12 Decoupler", "FL-T400 Fuel Tank", "LV-T30 \"Reliant\" Liquid Fuel Engine", {sym = 3, "Basic Fin"}} end
  if name == "Kerbal 2" then return S{"Mk16 Parachute", "Mk1 Command Pod", "Heat Shield (1.25m)", "TD-12 Decoupler", "FL-T400 Fuel Tank", "LV-909 \"Terrier\" Liquid Fuel Engine", "TD-12 Decoupler", "FL-T800 Fuel Tank", {sym = 2, "TT-38K Radial Decoupler", "Aerodynamic Nose Cone", "BACC \"Thumper\" Solid Fuel Booster"}, "FL-T400 Fuel Tank", "LV-T45 \"Swivel\" Liquid Fuel Engine", {sym = 4, "Basic Fin"}} end
  if name == "Kerbal X" then return S{"Mk16 Parachute", "Mk1 Command Pod", "Heat Shield (1.25m)", "TD-12 Decoupler", "FL-T800 Fuel Tank", "LV-909 \"Terrier\" Liquid Fuel Engine", {sym = 4, "LT-1 Landing Struts"}, "TD-12 Decoupler", "Rockomax Brand Adapter", "Rockomax X200-32 Fuel Tank", {sym = 2, "TT-38K Radial Decoupler", "Aerodynamic Nose Cone", "Rockomax X200-16 Fuel Tank", "LV-T45 \"Swivel\" Liquid Fuel Engine"}, "Rockomax X200-16 Fuel Tank", "RE-M3 \"Mainsail\" Liquid Fuel Engine", {sym = 4, "AV-T1 Winglet"}} end
  if name == "Mun Lander" then return S{"Mk16 Parachute", "Mk1 Command Pod", "Heat Shield (1.25m)", "TD-12 Decoupler", "FL-T400 Fuel Tank", "LV-909 \"Terrier\" Liquid Fuel Engine", {sym = 4, "LT-1 Landing Struts"}, "TD-12 Decoupler", "FL-T800 Fuel Tank", "FL-T800 Fuel Tank", "LV-T45 \"Swivel\" Liquid Fuel Engine", "TD-12 Decoupler", "Rockomax Brand Adapter", "Rockomax X200-32 Fuel Tank", {sym = 2, "TT-38K Radial Decoupler", "Aerodynamic Nose Cone", "S1 SRB-KD25k \"Kickback\" Solid Fuel Booster"}, "RE-I5 \"Skipper\" Liquid Fuel Engine", {sym = 4, "Basic Fin"}} end
end
STOCK = {"Jumping Flea", "Kerbal 1", "Kerbal 2", "Mun Lander", "Kerbal X"}
function craft_locked(c)
  local bad = nil
  each_node(c.stack, function(nd) if not part_unlocked(PART[nd.p]) then bad = PART[nd.p].n end end)
  return bad
end
function attach_points(p)
  local pts = {}
  local st = craft.stack
  if p.radial then
    for i, nd in ipairs(st) do if not nd.rad then add(pts, {k = "rad", i = i}) end end
  else
    for j = 1, #st + 1 do add(pts, {k = "core", j = j}) end
    for i, nd in ipairs(st) do
      if nd.rad and PART[nd.rad.list[1].p].k == "rdec" then
        for j = 2, #nd.rad.list + 1 do add(pts, {k = "sub", i = i, j = j}) end
      end
    end
  end
  return pts
end
-- Returns an undo function. The ghost preview is the held part, attached for one draw.
function attach_node(c, n, ap)
  local st = c.stack
  if ap.k == "core" then add(st, n, ap.j) return function() deli(st, ap.j) end end
  if ap.k == "rad" then st[ap.i].rad = {sym = vab.sym, list = {n}} return function() st[ap.i].rad = nil end end
  local g = st[ap.i].rad.list
  add(g, n, ap.j)
  return function() deli(g, ap.j) end
end
function place_part(p, ap)
  attach_node(craft, node(p.i), ap)
  auto_stage(craft)
  sfx{wave = "sq50", freq = 220, ms = 60, vol = 0.5}
  sfx{wave = "noise", freq = 3000, ms = 40, vol = 0.3}
end
function craft_nodes()
  local o = {}
  for i, nd in ipairs(craft.stack) do
    add(o, {nd = nd, i = i})
    if nd.rad then for j, r in ipairs(nd.rad.list) do add(o, {nd = r, i = i, j = j}) end end
  end
  return o
end
VDV = {}
function vab_dv(c)
  local h = #c.stack
  for nd in all(c.stack) do
    h = (h * 31 + nd.p * 7 + (nd.stage or 0)) % 1000003
    if nd.rad then
      h = (h * 31 + nd.rad.sym) % 1000003
      for r in all(nd.rad.list) do h = (h * 31 + r.p * 7 + (r.stage or 0)) % 1000003 end
    end
  end
  if VDV.c ~= c or VDV.h ~= h then VDV.c, VDV.h, VDV.d = c, h, stage_dv(c.stack) end
  return VDV.d
end
function vab_rows() return 4 + flr(DY / 33) end
function vab_open()
  state = "vab"
  vab.focus = "parts"
  vab.held = nil
  play_music("vab")
  controls{A = "pick / place", B = "back / drop", X = "panel", Y = "menu", dpad = "move", start = "launch"}
end
function vab_input()
  if vab_menu then vab_menu_input() return end
  local f = vab.focus
  if btnp(BTN_X) then
    vab.held = nil
    vab.focus = f == "parts" and "craft" or f == "craft" and "stages" or "parts"
    sfx("select")
    return
  end
  if btnp(BTN_Y) then vab_menu_open() return end
  if btnp(BTN_START) then vab_launch() return end
  if vab.held then
    local pts = attach_points(vab.held)
    if #pts == 0 then vab.held = nil return end
    vab.ap = mid(1, vab.ap, #pts)
    if btnp(BTN_UP) then vab.ap = (vab.ap - 2) % #pts + 1 sfx("blip") end
    if btnp(BTN_DOWN) then vab.ap = vab.ap % #pts + 1 sfx("blip") end
    if vab.held.radial and btnp(BTN_RIGHT) then vab.sym = vab.sym % 4 + 1 sfx("blip") end
    if vab.held.radial and btnp(BTN_LEFT) then vab.sym = (vab.sym - 2) % 4 + 1 sfx("blip") end
    if btnp(BTN_A) then
      place_part(vab.held, pts[vab.ap])
      if not btn(BTN_B) then vab.held = nil end
    elseif btnp(BTN_B) then vab.held = nil sfx("hit") end
    return
  end
  if f == "parts" then
    local list = cat_parts(vab.cat)
    if btnp(BTN_LEFT) then
      if (vab.sel - 1) % 3 == 0 then vab.cat = (vab.cat - 2) % #CATS + 1 vab.sel = 1 vab.scroll = 0 else vab.sel -= 1 end
      sfx("blip")
    end
    if btnp(BTN_RIGHT) then
      if vab.sel % 3 == 0 or vab.sel >= #list then vab.cat = vab.cat % #CATS + 1 vab.sel = 1 vab.scroll = 0 else vab.sel += 1 end
      sfx("blip")
    end
    if btnp(BTN_UP) then vab.sel = max(1, vab.sel - 3) sfx("blip") end
    if btnp(BTN_DOWN) then vab.sel = min(max(1, #list), vab.sel + 3) sfx("blip") end
    local row = flr((vab.sel - 1) / 3)
    if row < vab.scroll then vab.scroll = row end
    if row > vab.scroll + vab_rows() - 1 then vab.scroll = row - vab_rows() + 1 end
    if btnp(BTN_A) and list[vab.sel] then
      vab.held = list[vab.sel]
      local pts = attach_points(vab.held)
      vab.ap = vab.held.radial and 1 or #pts > 0 and (#craft.stack + 1) or 1
      if not vab.held.radial and #craft.stack > 0 then
        if vab.held.k == "chute" or vab.held.k == "cone" then vab.ap = 1 end
      end
      sfx("select")
    end
    if btnp(BTN_B) then vab_exit() end
  elseif f == "craft" then
    local list = craft_nodes()
    if #list == 0 then vab.focus = "parts" return end
    vab.csel = mid(1, vab.csel, #list)
    if btnp(BTN_UP) then vab.csel = (vab.csel - 2) % #list + 1 sfx("blip") end
    if btnp(BTN_DOWN) then vab.csel = vab.csel % #list + 1 sfx("blip") end
    if btnp(BTN_A) then
      local e = list[vab.csel]
      local p = PART[e.nd.p]
      if e.j then
        local g = craft.stack[e.i].rad
        if e.j == 1 then craft.stack[e.i].rad = nil else deli(g.list, e.j) end
      else deli(craft.stack, e.i) end
      auto_stage(craft)
      vab.held = p
      vab.ap = 1
      sfx("hit")
    end
    if btnp(BTN_B) then vab.focus = "parts" end
  else
    local list = {}
    each_node(craft.stack, function(nd) if nd.stage then add(list, nd) end end)
    table.sort(list, function(a, b) return a.stage < b.stage end)
    if #list == 0 then vab.focus = "parts" return end
    vab.ssel = mid(1, vab.ssel, #list)
    if btnp(BTN_UP) then vab.ssel = (vab.ssel - 2) % #list + 1 sfx("blip") end
    if btnp(BTN_DOWN) then vab.ssel = vab.ssel % #list + 1 sfx("blip") end
    local nd = list[vab.ssel]
    vab.stage_node = nd
    if btnp(BTN_LEFT) and nd.stage > 1 then nd.stage -= 1 sfx("blip") end
    if btnp(BTN_RIGHT) then nd.stage += 1 sfx("blip") end
    if btnp(BTN_LEFT) or btnp(BTN_RIGHT) then compact_stages(craft) end
    if btnp(BTN_B) then vab.focus = "parts" end
  end
end
function vab_menu_open()
  local it = {}
  local function A(l, f) add(it, {l = l, f = f}) end
  A("Launch", vab_launch)
  A("New", function() craft = {name = "Untitled Space Craft", stack = {}} end)
  for i = 1, 4 do
    local sc = saved_craft[i]
    if sc then A("Load: " .. sc.name, function() craft = craft_copy(sc) auto_stage(craft) end) end
  end
  for n in all(STOCK) do A("Load stock: " .. n, function() craft = stock_craft(n) end) end
  A("Save Craft", function()
    local name = craft.name == "Untitled Space Craft" and ("Craft " .. (#saved_craft + 1)) or craft.name
    craft.name = name
    local slot = #saved_craft + 1
    for i, sc in ipairs(saved_craft) do if sc.name == name then slot = i end end
    if slot > 4 then slot = 4 end
    saved_craft[slot] = craft_copy(craft)
    save_game() float_text("Saved", GW // 2, MID_Y) sfx("coin")
  end)
  A("Space Center", vab_exit)
  vab_menu = {items = it, sel = 1}
end
function vab_menu_input()
  local m = vab_menu
  if btnp(BTN_UP) then m.sel = (m.sel - 2) % #m.items + 1 sfx("blip") end
  if btnp(BTN_DOWN) then m.sel = m.sel % #m.items + 1 sfx("blip") end
  if btnp(BTN_A) then local f = m.items[m.sel].f vab_menu = nil f() sfx("select")
  elseif btnp(BTN_B) or btnp(BTN_Y) then vab_menu = nil end
end
function vab_exit() transition("fade", 16, function() goto_ksc() end) end
vab_err, vab_err_t = "", 0
function vab_fail(s) vab_err, vab_err_t = s, 90 sfx("hit") shake(2, 6) end
function vab_launch()
  if #craft.stack == 0 then vab_fail("No parts") return end
  if not stack_has(craft.stack, function(p) return is_cmd(p.k) end) then vab_fail("No command module") return end
  local bad = craft_locked(craft)
  if bad then vab_fail(bad .. ": not researched") return end
  local m, cost, n = craft_stats(craft)
  if gmode ~= 3 and n > LIM.vab[fac_lvl("vab")] then vab_fail("Too many parts for the VAB") return end
  if gmode ~= 3 and m > LIM.pad[fac_lvl("pad")] then vab_fail("Too heavy for the Launch Pad") return end
  if gmode == 1 and cost > funds then vab_fail("Not enough Funds") return end
  revert_save = save_string()
  revert_craft = craft_copy(craft)
  if gmode == 1 then funds -= cost end
  local v = new_vessel_from(craft, {})
  local seats = 0
  for nd in all(craft.stack) do if seats == 0 then seats = PART[nd.p].crew or 0 end end
  for c in all(crew) do
    if #v.crew < seats and c.st == "avail" then add(v.crew, c.n) c.st = "mission" end
  end
  transition("iris", 24, function() start_flight(v) end)
end
function draw_hangar()
  local lv = fac_lvl("vab")
  local vx, vy = 214, 104
  local x0, x1, y0, y1 = 142, 286, 26, 196 + DY
  for y = y0 + 6, y1, 10 do line(122, 14 + (y - 14) * 1.0, x0, y, 7) end
  local yb = 214 + DY
  for y = 18, yb, 2 do line(x1 + 1, y0 + (y - 18) * (y1 - y0) / (yb - 18), 305, y, 7) end
  line(122, 14, x0, y0, 7) line(306, 14, x1, y0, 7) line(122, yb, x0, y1, 7) line(306, yb, x1, y1, 7)
  rect(x0, y0, x1, y1, 7)
  for k = -4, 4 do line(vx + k * 18, y1, vx + k * 40, GH + 11, 7) end
  for y in all({203, 214, 230}) do line(122, y + DY, 306, y + DY, 7) end
  if lv >= 2 then
    for x = x0 + 24, x1 - 1, 24 do line(x, y0, x, y1, 7) end
    for y in all({y0 + 14, y0 + 17}) do line(x0, y, x1, y, 7) end
    if lv == 3 then fillp(0x5A5A) rectfill(x0 + 1, y0 + 15, x1 - 1, y0 + 16, 7) fillp() end
  else
    for y = y0 + 12, y1, 12 do line(x0, y, x1, y, 7) end
    for x = x0, x1 - 36, 36 do line(x, y0, x + 36, y0 + 36, 7) end
  end
  for gx in all({126, 294}) do
    line(gx, 20, gx, GH - 28, 7) line(gx + 8, 20, gx + 8, GH - 28, 7)
    for y = 20, 192 + DY, 8 do line(gx, y, gx + 8, y + 8, 7) end
    if lv >= 2 then for y = 60, 180 + DY, 40 do rectfill(gx - 2, y, gx + 10, y + 1, 7) end end
  end
  for i = 1, lv + 1 do
    local lx = x0 + i * (x1 - x0) / (lv + 2)
    line(lx, 13, lx, 18, 7) rectfill(lx - 3, 18, lx + 3, 19, 7) pset(lx, 20, 7)
  end
end
ED = {}
function ed_xy(ox, oy)
  return ED.x + ox * ED.s, ED.y + oy * ED.s
end
SEL = {}
function craft_draw(c, cx, top, scale, ghost, apart)
  local v = {stack = c.stack}
  vlayout(v)
  local s = scale or 1
  if s >= 1 then s = min(2, min((175 + DY) / max(1, v.Hlow), 150 / max(1, v.W))) end
  ED = {s = s, x = cx, y = top}
  local function dn(nd, mir, sel)
    local p = PART[nd.p]
    local x, y = ed_xy((nd.ox or 0) * mir, nd.oy or 0)
    sq_add((mir < 0 and p.radial) and p.sprf or p.spr, x, y, 0, s)
    if sel then add(SEL, {x, y, p.w * s / 2, p.hh * s / 2}) end
  end
  local selnd = nil
  if vab.focus == "craft" and not vab.held then local l = craft_nodes() if l[vab.csel] then selnd = l[vab.csel].nd end end
  if vab.focus == "stages" and vab.stage_node then selnd = vab.stage_node end
  local first = {}
  draw_order(c.stack, function(nd, mir)
    if nd ~= ghost or flight_t % 16 < 11 then dn(nd, mir, nd == selnd and not first[nd]) end
    first[nd] = true
  end)
  sq_draw(apart)
  for q in all(SEL) do
    local x, y, hw, hh = q[1], q[2], q[3], q[4]
    rect(x - hw - 2, y - hh - 2, x + hw + 2, y + hh + 2, 7)
    if flight_t % 20 < 10 then rect(x - hw - 4, y - hh - 4, x + hw + 4, y + hh + 4, 7) end
  end
  for i = #SEL, 1, -1 do SEL[i] = nil end
  return v, s
end
function draw_vab()
  cls(0)
  draw_hangar()
  local list = cat_parts(vab.cat)
  rectfill(0, 0, 118, GH, 0) line(119, 0, 119, GH, 7)
  rectfill(0, 0, GW - 1, 12, 7)
  print(craft.name, 124, 2, 0)
  if gmode == 1 then icon(ICON_F, 316 + DX, 3) print(fmoney(funds), 326 + DX, 2, 0) end
  print(CATS[vab.cat], 4, 2, 0)
  for i = 1, #CATS do
    local x = 2 + (i - 1) * 13
    if i == vab.cat then rectfill(x, 15, x + 11, 26, 7) end
    rect(x, 15, x + 11, 26, 7)
    local p = cat_parts(i)[1]
    if p then rspr(p.spr, x + 6, 21, 0, min(0.6, min(9 / p.w, 9 / p.hh))) end
  end
  local nk = vab_rows() * 3
  for k = 1, nk do
    local idx = vab.scroll * 3 + k
    local p = list[idx]
    if p then
      local cx, cy = 3 + ((k - 1) % 3) * 38, 30 + flr((k - 1) / 3) * 33
      rect(cx, cy, cx + 35, cy + 30, 7)
      if idx == vab.sel and vab.focus == "parts" then rect(cx + 1, cy + 1, cx + 34, cy + 29, 7) rect(cx - 1, cy - 1, cx + 36, cy + 31, 7) end
      rspr(p.spr, cx + 18, cy + 15, 0, min(1, min(30 / p.w, 26 / p.hh)))
    end
  end
  if #list > nk then print((vab.scroll > 0 and "▲" or " ") .. (vab.scroll * 3 + nk < #list and "▼" or ""), 100, 161 + DY, 7) end
  local p = vab.held or (vab.focus == "parts" and list[vab.sel])
  if p then
    rectfill(0, 164 + DY, 118, GH - 1, 0) rect(0, 164 + DY, 118, GH - 1, 7)
    local _, nl = textbox(p.n, 3, 166 + DY, 114, "left", 7)
    local y = 168 + DY + nl * 10
    print("Mass: " .. string.format("%.3gt", p.m + p.fuel), 3, y, 7)
    print("Cost: " .. fmoney(p.c), 3, y + 9, 7)
    if p.thr then print("Thrust: " .. p.thr .. "kN", 3, y + 18, 7) print("Isp: " .. p.isp0 .. "/" .. p.ispv .. "s", 3, y + 27, 7)
    elseif p.crew then print("Crew: " .. p.crew, 3, y + 18, 7)
    elseif p.fuel > 0 and p.k == "tank" then print("Fuel: " .. string.format("%.3gt", p.fuel), 3, y + 18, 7)
    elseif p.exp then print(EXP[p.exp].n, 3, y + 18, 7) end
  end
  local pts, ghost, undo = vab.held and attach_points(vab.held) or {}, nil, nil
  local anchors = {}
  for i, ap in ipairs(pts) do
    if ap.k == "core" then anchors[i] = craft.stack[ap.j] or ap
    elseif ap.k == "rad" then anchors[i] = craft.stack[ap.i]
    else anchors[i] = craft.stack[ap.i].rad.list[ap.j] or ap end
  end
  if pts[vab.ap] then ghost = node(vab.held.i) undo = attach_node(craft, ghost, pts[vab.ap]) end
  local v, s = craft_draw(craft, 212, 22, 1, ghost, true)
  if undo then undo() end
  vab_s = s
  for i, ap in ipairs(pts) do
    local ox, oy, nd = 0, 0, anchors[i]
    if i == vab.ap and ap.k ~= "rad" then ox, oy = ghost.ox, ghost.oy - PART[ghost.p].hh / 2
    elseif ap.k == "core" then oy = nd.top and nd.top or v.H
    elseif ap.k == "rad" then ox, oy = PART[nd.p].w / 2 + 3, nd.oy
    else
      local g = craft.stack[ap.i].rad.list
      local last = nd.p and nd or g[#g]
      ox = last.ox or 0
      oy = nd.p and (last.oy - PART[last.p].hh / 2) or (last.oy + PART[last.p].hh / 2)
    end
    local x, y = ed_xy(ox, oy)
    if i == vab.ap then
      circfill(x, y, 4, 7) circ(x, y, 6, 7)
      if vab.held.radial then
        local sym = ap.k == "sub" and craft.stack[ap.i].rad.sym or vab.sym
        print("x" .. sym, x + vab.held.w * s + 6, y - 4, 7)
      end
    else circ(x, y, 2, 7) end
  end
  if #craft.stack == 0 and not vab.held then print("Ⓐ", 206, 100, 7) rspr(PART[1].spr, 212, 80 + flr(sin(flight_t / 40) * 2), 0, 1) end
  local rx = 306 + DX
  rectfill(rx, 14, GW - 1, GH, 0) line(rx, 14, rx, GH, 7)
  local m, cost, n = craft_stats(craft)
  local dvs = vab_dv(craft)
  local tot = 0
  for d in all(dvs) do tot += d.dv end
  print("ΔV " .. fmoney(tot) .. "m/s", rx + 4, 16, 7)
  print(string.format("Mass %.1ft", m), rx + 4, 26, 7)
  print("Cost " .. fmoney(cost), rx + 4, 36, 7)
  local pl = gmode == 3 and 9999 or LIM.vab[fac_lvl("vab")]
  print("Parts " .. n .. (pl < 9999 and ("/" .. pl) or ""), rx + 4, 46, 7)
  line(rx + 2, 57, GW - 3, 57, 7)
  local ns = stage_count(craft)
  local y = 60
  for s2 = 1, ns do
    if y > GH - 24 then break end
    local d = dvs[s2]
    rectfill(rx + 2, y, rx + 16, y + 11, 7) print(ns - s2, rx + 5, y + 1, 0)
    local x = rx + 20
    local cnt = 0
    each_node(craft.stack, function(nd)
      if nd.stage == s2 and cnt < 4 then
        local q = PART[nd.p]
        rspr(q.spr, x + 5, y + 6, 0, min(1, min(10 / q.w, 11 / q.hh)))
        if vab.focus == "stages" and nd == vab.stage_node then rect(x - 1, y - 1, x + 11, y + 12, 7) end
        x += 12 cnt += 1
      end
    end)
    y += 13
    if d and d.dv > 0 then print(fmoney(d.dv) .. " " .. string.format("%.2f", d.twr), rx + 20, y - 1, 7) y += 10 end
  end
  local tabs = {"parts", "craft", "stages"}
  for i, t in ipairs(tabs) do
    local x = 122 + (i - 1) * 60
    local ty = 212 + DY
    if vab.focus == t then rectfill(x, ty, x + 56, ty + 14, 7) print(t, x + 28, ty + 4, 0, "center") else box(x, ty, x + 56, ty + 14) print(t, x + 28, ty + 4, 7, "center") end
  end
  if vab_err_t > 0 then
    vab_err_t -= 1
    box(124, 100, 302, 124) textbox(vab_err, 128, 103, 170, "center", 7)
  end
  if vab_menu then draw_menu(vab_menu, 140, 30, 160) end
end
function draw_menu(m, x, y, w)
  local h = #m.items * 11 + 6
  box2(x, y, x + w, y + h)
  for i, it in ipairs(m.items) do
    local yy = y + 4 + (i - 1) * 11
    if i == m.sel then rectfill(x + 4, yy - 1, x + w - 4, yy + 9, 7) print(it.l, x + 8, yy, 0) else print(it.l, x + 8, yy, 7) end
  end
end
