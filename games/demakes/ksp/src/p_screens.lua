
scr = {sel = 1, tab = 1}
function screen_open(id)
  state = "scr"
  scr = {id = id, sel = 1, tab = 1, t = 0}
  if id == "rnd" then scr.node = 1 RNDS = 0 RNDC.s = nil end
  if id == "mc" then refill_contracts() end
  play_music(nil)
  controls{dpad = "select", A = "choose", B = "back", X = "tab"}
end
function screen_back() transition("fade", 12, function() goto_ksc() end) end
function list_input(n)
  if n == 0 then return end
  if btnp(BTN_UP) then scr.sel = (scr.sel - 2) % n + 1 sfx("blip") end
  if btnp(BTN_DOWN) then scr.sel = scr.sel % n + 1 sfx("blip") end
  scr.sel = mid(1, scr.sel, n)
end
function screen_input()
  scr.t += 1
  local id = scr.id
  if btnp(BTN_B) and not transitioning() then screen_back() return end
  if id == "trk" then
    local list = trk_list()
    list_input(#list)
    local v = list[scr.sel]
    if v and btnp(BTN_A) and v.kind ~= "flag" then transition("iris", 20, function() resume_vessel(v) end) end
    if v and btnp(BTN_Y) then
      if v.landed and v.body == KERBIN and v.kind ~= "flag" then act = v loaded = {v} recover(v)
      else
        for n in all(v.crew or {}) do kill_kerbal(n, true) end
        del(vessels, v) sfx("explosion")
      end
    end
  elseif id == "rnd" then rnd_input()
  elseif id == "mc" then
    if btnp(BTN_X) then scr.tab = 3 - scr.tab scr.sel = 1 sfx("select") end
    local list = mc_list()
    list_input(#list)
    local c = list[scr.sel]
    if c and btnp(BTN_A) and c.st == "offer" then contract_accept(c) end
    if c and btnp(BTN_Y) and c.st == "offer" then del(contracts, c) rep -= 1 refill_contracts() sfx("hit") end
  elseif id == "ac" then
    local n = #crew + #applicants
    list_input(n)
    if btnp(BTN_A) and scr.sel > #crew then
      local cost = hire_cost()
      local alive = 0
      for c in all(crew) do if c.st ~= "kia" then alive += 1 end end
      if gmode == 1 and funds < cost then sfx("hit") float_text("Not enough Funds", GW // 2, MID_Y)
      elseif alive >= LIM.ac[fac_lvl("ac")] and gmode ~= 3 then sfx("hit") float_text("Astronaut Complex full", GW // 2, MID_Y)
      else
        if gmode == 1 then funds -= cost end
        local nm = deli(applicants, scr.sel - #crew)
        add(crew, {n = nm, st = "avail"})
        add(applicants, new_name())
        sfx("coin") jingle("pickup")
      end
    end
  elseif id == "adm" then
    list_input(#FAC)
    if btnp(BTN_A) then
      local f = FAC[scr.sel]
      local l = fac_lvl(f.id)
      local cost = f.up[l]
      if cost and gmode == 1 and funds >= cost then
        funds -= cost fac[f.id] = l + 1 sfx("powerup") shake(3, 10) emit("dust", GW // 2, 150, 12)
        float_text(f.n .. " level " .. (l + 1), GW // 2, 110)
      elseif cost and gmode ~= 1 then fac[f.id] = l + 1 sfx("powerup")
      else sfx("hit") end
    end
  end
end
function hire_cost() local n = 0 for c in all(crew) do if c.st ~= "kia" then n += 1 end end return flr(20000 + n * 4000) end
function trk_list()
  local o = {}
  for v in all(vessels) do if not v.dead then add(o, v) end end
  return o
end
function mc_list()
  local o = {}
  for c in all(contracts or {}) do if (scr.tab == 1 and c.st == "offer") or (scr.tab == 2 and c.st == "active") then add(o, c) end end
  return o
end
function vsit(v)
  local b = BODY[v.body]
  if v.kind == "flag" then return "Planted on " .. b.n end
  if v.landed then return (v.splashed and "Splashed at " or "Landed at ") .. b.n end
  if v.orb then
    local pe, ap = pe_ap(v.orb)
    if v.orb.e < 1 and pe > b.R + (b.atm or 0) then return "Orbiting " .. b.n end
    if v.orb.e >= 1 then return "Escaping " .. b.n end
  end
  return "Sub-orbital, " .. b.n
end
function room_band(id)
  local lv = fac_lvl(id)
  local H = 43
  move_to(DX // 2, 0)
  local L, R = -DX // 2, PLAN_W - 1 + DX // 2
  rectfill(L, 0, R, H, 0)
  local x0, x1, y0, y1 = 56, 344, 14, 33
  line(L, 0, x0, y0, 7) line(R, 0, x1, y0, 7) line(L, H, x0, y1, 7) line(R, H, x1, y1, 7)
  rect(x0, y0, x1, y1, 7)
  for y = 1, H - 1, 3 do
    local xl = y < y0 and x1 + (R - x1) * (y0 - y) / y0 or y > y1 and x1 + (R - x1) * (y - y1) / (H - y1) or x1
    line(xl + 1, y, R, y, 7)
  end
  for k = -6, 6 do line(MID_X + k * 24, y1, MID_X + k * 58, H, 7) end
  for _, d in ipairs({2, 5}) do local t = d / (H - y1) line(x0 + (L - x0) * t, y1 + d, x1 + (R - x1) * t, y1 + d, 7) end
  dither(0.12) rectfill(x0 + 1, y0 + 1, x1 - 1, y1 - 1, 7) polyfill({L, 0, R, 0, x1, y0, x0, y0}, 7) dither()
  line(L, H, R, H, 7)
  for k = 1, lv * 2 - 1 do
    local lx = x0 + k * (x1 - x0) / (lv * 2)
    if mabs(lx - MID_X) > 80 then line(lx, 0, lx, y0 - 5, 7) rectfill(lx - 3, y0 - 5, lx + 3, y0 - 4, 7) pset(lx, y0 - 3, 7) end
  end
  local wins = ({mc = {66, 120, 264, 318}, trk = {66, 310}, rnd = {66, 110, 270, 314}, ac = {160, 196}, adm = {156, 222}})[id] or {}
  if lv >= 2 then for wx in all(wins) do rect(wx, y0 + 2, wx + 18, y0 + 9, 7) line(wx + 9, y0 + 2, wx + 9, y0 + 9, 7) line(wx, y0 + 5, wx + 18, y0 + 5, 7) end end
  if lv == 1 then for x = x0 + 4, x1 - 4, 16 do line(x, y1 - 3, x + 6, y1 - 3, 7) end end
  local who = ({mc = {{200, "stand"}}, rnd = {{226, "board"}}, adm = {{200, "desk"}}, ac = {{196, "stand"}, {120, "stand"}}, trk = {{150, "desk"}, {250, "desk"}}})[id]
  local function kerbal(x, pose)
    local fy = y1 + 2
    if pose == "desk" then rectfill(x - 3, fy - 7, x + 3, fy - 2, 7) else rectfill(x - 3, fy - 9, x + 3, fy, 7) line(x - 1, fy - 2, x - 1, fy + 3, 7) line(x + 1, fy - 2, x + 1, fy + 3, 7) end
    if pose == "board" then line(x - 3, fy - 8, x - 9, fy - 13, 7) end
    spr(FACE.mini, x - 7, fy - 20)
  end
  if id == "mc" then
    rectfill(160, y0 + 1, 236 + 4, y1 - 2, 7) rectfill(162, y0 + 3, 238, y1 - 4, 0) oval(184, y0 + 5, 216, y1 - 7, 7) circfill(MID_X, y0 + 9, 2, 7)
    for cx = 70, 320, 28 do rectfill(cx, y1, cx + 18, y1 + 4, 7) pset(cx + 4, y1 + 2, 0) pset(cx + 9, y1 + 2, 0) pset(cx + 14, y1 + 2, 0) end
  elseif id == "trk" then
    rectfill(110, y0 + 1, 290, y1 - 2, 7) rectfill(112, y0 + 3, 288, y1 - 4, 0)
    for x = 114, 286, 2 do pset(x, 23 + sin(x / 60) * 4, 7) end
    for x = 130, 280, 30 do circfill(x, 20 + (x * 7) % 8, 1, 7) end
    for cx = 70, 320, 50 do rectfill(cx, y1, cx + 24, y1 + 4, 7) pset(cx + 5, y1 + 2, 0) end
  elseif id == "rnd" then
    rectfill(150, y0 + 1, 250, y1 - 4, 7) rectfill(152, y0 + 3, 248, y1 - 6, 0)
    line(160, 21, 180, 21, 7) line(186, 18, MID_X, 24, 7) line(MID_X, 18, 186, 24, 7) line(206, 21, 236, 21, 7) line(214, 18, 214, 24, 7)
    for bx = 64, 300, 78 do
      rectfill(bx, y1 - 1, bx + 46, y1 + 1, 7) line(bx + 2, y1 + 1, bx + 2, y1 + 6, 7) line(bx + 44, y1 + 1, bx + 44, y1 + 6, 7)
      trifill(bx + 8, y1 - 2, bx + 16, y1 - 2, bx + 12, y1 - 9, 7) circ(bx + 30, y1 - 5, 3, 7) line(bx + 38, y1 - 2, bx + 38, y1 - 10, 7)
    end
  elseif id == "ac" then
    for lx = 66, 150, 12 do rect(lx, y0 + 1, lx + 10, y1, 7) line(lx + 3, y0 + 4, lx + 7, y0 + 4, 7) line(lx + 3, y0 + 6, lx + 7, y0 + 6, 7) end
    for hx = 236 + 4, 330, 22 do circ(hx, y0 + 6, 4, 7) rectfill(hx - 2, y0 + 5, hx + 2, y0 + 7, 7) rect(hx - 5, y0 + 11, hx + 5, y1 - 1, 7) end
    rectfill(160, y1, 226, y1 + 2, 7) line(164, y1 + 2, 164, y1 + 6, 7) line(222, y1 + 2, 222, y1 + 6, 7)
  elseif id == "adm" then
    rectfill(166, y1 - 2, 234, y1, 7) line(170, y1, 170, y1 + 7, 7) line(230, y1, 230, y1 + 7, 7)
    rect(194, y1 - 10, 206, y1 - 3, 7) rectfill(196, y1 - 8, 204, y1 - 5, 7)
    for sx = 64, 140, 3 do line(sx, y0 + 2, sx, y1 - 1, 7) end
    for y = y0 + 7, y1 - 1, 6 do line(62, y, 142, y, 7) end
    rect(256, y0 + 2, 330, y1 - 3, 7) for y = y0 + 4, y1 - 4, 2 do line(257, y, 329, y, 7) end
    line(340, y1, 340, y0, 7) rectfill(341, y0, 343, y0 + 3, 7)
  end
  if who and lv >= 1 then for _, w in ipairs(who) do kerbal(w[1], w[2]) end end
  move_to(0, 0)
end
function screen_title(s)
  room_band(scr.id)
  local w = text_width(s) + 8
  local cx = GW // 2
  rectfill(cx - w / 2, 1, cx + w / 2, 12, 0) rect(cx - w / 2, 1, cx + w / 2, 12, 7)
  print(s, cx + 4 - w / 2, 4, 7)
  rectfill(0, 44, GW - 1, 45, 0)
  if gmode == 1 then rectfill(298 + DX, 1, 362 + DX, 12, 0) icon(ICON_F, 300 + DX, 4) print(fmoney(funds), 310 + DX, 4, 7) end
  if gmode ~= 3 then rectfill(2, 1, 52, 12, 0) icon(ICON_S, 4, 4) print(fmt1(sci), 14, 4, 7) end
end
function draw_screen()
  cls(0)
  local id = scr.id
  if id == "trk" then
    screen_title("Tracking Station")
    local list = trk_list()
    box(2, 46, 168, 225 + DY)
    if #list == 0 then print("No vessels in flight", 10, 54, 7) end
    local rows = flr((GH - 50) / 23)
    local first = lwin(scr.sel, #list, rows)
    for i, v in ipairs(list) do
      if i >= first and i < first + rows then
      local y = 50 + (i - first) * 23
      if i == scr.sel then rectfill(4, y - 1, 166, y + 18, 7) color(0) else color(7) end
      local c = i == scr.sel and 0 or 7
      print(sub(v.name, 1, 26), 8, y, c)
      print(vsit(v), 8, y + 9, c)
      color(7)
      end
    end
    lmarks(first, rows, #list, 156, 48, 50 + rows * 23)
    local v = list[scr.sel]
    box(172, 46, GW - 3, 222 + DY)
    if v then
      local b = BODY[v.body]
      local rmax = b.R * 2
      if v.orb and not v.landed then local pe, ap = pe_ap(v.orb) rmax = max(rmax, min(ap, b.soi) * 1.1) end
      local k = (88 + DY / 2) / rmax
      local mx, my = 285 + DX // 2, 134 + DY / 2
      clip(173, 47, GW - 176, 175 + DY)
      draw_body(v.body, mx, my, k, true)
      if v.orb and not v.landed then
        draw_conic(v.orb, mx, my, k, b.soi, false)
        local x, y = state_of(v.orb)
        circfill(mx + x * k, my - y * k, 3, 7)
      elseif v.lon then
        local a = v.lon + b.rang
        local r = max(3, b.R * k)
        circfill(mx + mcos(a) * r, my - msin(a) * r, 3, 0) circ(mx + mcos(a) * r, my - msin(a) * r, 3, 7)
      end
      clip()
    end
  elseif id == "rnd" then draw_rnd()
  elseif id == "mc" then
    screen_title("Mission Control")
    for i, t in ipairs({"Available", "Active"}) do
      local x = 4 + (i - 1) * 80
      if scr.tab == i then rectfill(x, 47, x + 76, 57, 7) print(t, x + 38, 49, 0, "center") else rect(x, 47, x + 76, 57, 7) print(t, x + 38, 49, 7, "center") end
    end
    local active = 0
    for c in all(contracts or {}) do if c.st == "active" then active += 1 end end
    print("Active " .. active .. "/" .. LIM.mc[fac_lvl("mc")], 300 + DX, 49, 7)
    local list = mc_list()
    if gmode ~= 1 then print("Contracts: Career only", 10, 64, 7) end
    for i, c in ipairs(list) do
      local step = max(30, 30 + flr(DY / 5))
      local rows = min(5, flr((GH - 60) / step))
      local first = lwin(scr.sel, #list, rows)
      if i >= first and i < first + rows then
      local y = 60 + (i - first) * step
      if i == scr.sel then box2(2, y, GW - 3, y + 28) else box(2, y, GW - 3, y + 28) end
      textbox(c.title, 8, y + 4, 250 + DX, "left", 7)
      icon(ICON_F, 270 + DX, y + 5) print(fmoney(c.f), 280 + DX, y + 4, 7)
      icon(ICON_S, 270 + DX, y + 13) print(fmt1(c.s), 280 + DX, y + 12, 7)
      icon(ICON_R, 340 + DX, y + 5) print(c.r, 350 + DX, y + 4, 7)
      if c.typ == "sci" then print(fmt1(c.got) .. "/" .. c.amt, 340 + DX, y + 12, 7) end
      if c.adv > 0 and c.st == "offer" then print("+" .. fmoney(c.adv), 340 + DX, y + 20, 7) end
      end
    end
    local step = max(30, 30 + flr(DY / 5))
    local rows = min(5, flr((GH - 60) / step))
    lmarks(lwin(scr.sel, #list, rows), rows, #list, GW - 14, 61, 60 + rows * step)
  elseif id == "ac" then
    screen_title("Astronaut Complex")
    print("Available", 8, 48, 7) print("Applicants", 220, 48, 7)
    local rows = flr((GH - 60) / 26)
    local first = lwin(min(scr.sel, #crew), #crew, rows)
    for i, c in ipairs(crew) do
      local y = 60 + (i - first) * 26
      if i >= first and y <= GH - 26 then
      if i == scr.sel then rect(4, y - 2, 196, y + 23, 7) end
      ac_face(6, y - 1, c.n, c.st == "kia")
      print(c.n, 46, y + 1, 7)
      print(c.st == "kia" and (c.back and "Missing" or "K.I.A.") or c.st == "mission" and "Assigned" or ("Flights: " .. (c.flights or 0)), 46, y + 12, 7)
      end
    end
    lmarks(first, rows, #crew, 188, 58, 60 + rows * 26)
    local rows2 = flr((GH - 116) / 26) + 1
    local first2 = lwin(max(1, scr.sel - #crew), #applicants, rows2)
    lmarks(first2, rows2, #applicants, GW - 12, 58, 60 + rows2 * 26)
    for i, n in ipairs(applicants) do
      local y = 60 + (i - first2) * 26
      if i >= first2 and y <= GH - 56 then
      local k = #crew + i
      if k == scr.sel then rect(216, y - 2, GW - 4, y + 23, 7) end
      ac_face(218, y - 1, n)
      print(n, 255, y + 1, 7)
      print("Hire: " .. fmoney(hire_cost()), 255, y + 12, 7)
      end
    end
    print("Crew limit " .. (gmode == 3 and "-" or LIM.ac[fac_lvl("ac")]), 220, GH - 12, 7)
  elseif id == "adm" then
    screen_title("Administration")
    local step = max(21, 21 + flr(DY / 8))
    local rows = min(#FAC, flr((GH - 47) / step))
    local first = lwin(scr.sel, #FAC, rows)
    for i, f in ipairs(FAC) do
      local y = 47 + (i - first) * step
      local l = fac_lvl(f.id)
      if i >= first and i < first + rows then
      if i == scr.sel then box2(2, y, GW - 3, y + 20) else box(2, y, GW - 3, y + 20) end
      print(f.n, 8, y + 1, 7)
      for k = 1, 3 do if k <= l then rectfill(8 + (k - 1) * 12, y + 11, 17 + (k - 1) * 12, y + 16, 7) else rect(8 + (k - 1) * 12, y + 11, 17 + (k - 1) * 12, y + 16, 7) end end
      print(f.eff[l], 50, y + 10, 7)
      if f.up[l] then icon(ICON_F, 300 + DX, y + 2) print(fmoney(f.up[l]), 310 + DX, y + 1, 7) print("Ⓐ Upgrade", 300 + DX, y + 10, 7) end
      end
    end
    lmarks(first, rows, #FAC, GW - 16, 49, 47 + rows * step)
  end
end
RNDS = 0
function node_xy(t) return 8 + t.x * 49 + DX / 2, 47 + t.y * max(22, 22 + DY * 2 / 15) - RNDS end
function tech_avail(t)
  if tech[t.id] then return false end
  for r in all(t.req) do if tech[r] then return true end end
  return false
end
function rnd_input()
  local cur = TECH[scr.node]
  local dx = (btnp(BTN_RIGHT) and 1 or 0) - (btnp(BTN_LEFT) and 1 or 0)
  local dy = (btnp(BTN_DOWN) and 1 or 0) - (btnp(BTN_UP) and 1 or 0)
  if dx ~= 0 or dy ~= 0 then
    local best, bd = nil, 1e9
    for t in all(TECH) do
      local ox, oy = t.x - cur.x, t.y - cur.y
      if (dx ~= 0 and sgn(ox) == dx and ox ~= 0) or (dy ~= 0 and sgn(oy) == dy and oy ~= 0) then
        local d = (dx ~= 0 and mabs(ox) * 1 + mabs(oy) * 2) or (mabs(oy) + mabs(ox) * 2)
        if d < bd then bd, best = d, t.i end
      end
    end
    if best then scr.node = best sfx("blip") end
  end
  if btnp(BTN_A) then
    local t = TECH[scr.node]
    if tech_avail(t) and sci >= t.c and (gmode == 3 or t.c <= LIM.rnd[fac_lvl("rnd")]) then
      sci -= t.c tech[t.id] = true
      sfx("powerup") jingle("level") emit("sparks", node_xy(t))
      float_text(t.n, GW // 2, 150)
    else sfx("hit") end
  end
end
function draw_rnd_node(t)
  local x, y = node_xy(t)
  if tech[t.id] then rectfill(x, y, x + 36, y + 20, 7) rectfill(x + 3, y + 3, x + 33, y + 17, 0) rect(x + 5, y + 5, x + 31, y + 15, 7)
  elseif tech_avail(t) then rectfill(x, y, x + 36, y + 20, 0) rect(x, y, x + 36, y + 20, 7) rect(x + 2, y + 2, x + 34, y + 18, 7)
  else rectfill(x, y, x + 36, y + 20, 0) for i = 0, 36, 4 do pset(x + i, y, 7) pset(x + i, y + 20, 7) end for i = 0, 20, 4 do pset(x, y + i, 7) pset(x + 36, y + i, 7) end end
  for p in all(PART) do if p.tech == t.id then rspr(p.spr, x + 18, y + 10, 0, min(0.9, min(22 / p.w, 12 / p.hh))) break end end
end
RNDC = {}
function draw_rnd()
  screen_title("Research and Development")
  local _, sy = node_xy(TECH[scr.node])
  local bottom = 198 + DY
  if sy + 20 > bottom then RNDS += sy + 20 - bottom elseif sy < 47 then RNDS -= 47 - sy end
  -- The tree is cached in sheet 1 and redrawn on scroll or research. The blinking node is drawn over the cached copy.
  local h = bottom - 44
  local n = 0
  for _ in pairs(tech) do n += 1 end
  clip(0, 46, GW, h)
  if RNDC.made ~= GW * 1000 + h then sheet(1, GW, h) sheet(0) RNDC.made, RNDC.s = GW * 1000 + h, nil end
  if RNDC.s ~= RNDS or RNDC.n ~= n then
    for t in all(TECH) do
      local x, y = node_xy(t)
      for r in all(t.req) do
        local px, py = node_xy(TID[r])
        line(px + 36, py + 10, x - 2, y + 10, 7)
      end
    end
    for t in all(TECH) do draw_rnd_node(t) end
    grab(1, 0, 0, 0, 46, GW, h)
    RNDC.s, RNDC.n = RNDS, n
  else
    sheet(1) sspr(0, 0, GW, h, 0, 46) sheet(0)
  end
  if scr.t % 20 < 14 then
    local sx, sy = node_xy(TECH[scr.node])
    rect(sx - 3, sy - 3, sx + 39, sy + 23, 7) rect(sx - 2, sy - 2, sx + 38, sy + 22, 7)
    for i = scr.node + 1, #TECH do
      local x, y = node_xy(TECH[i])
      if x <= sx + 39 and x + 36 >= sx - 3 and y <= sy + 23 and y + 20 >= sy - 3 then draw_rnd_node(TECH[i]) end
    end
  end
  clip()
  local t = TECH[scr.node]
  local lo = 0
  for t in all(TECH) do local _, y = node_xy(t) lo = max(lo, y + 20) end
  lmarks(RNDS > 0 and 2 or 1, 1, (lo > bottom + 2) and 3 or 1, GW - 10, 47, bottom + 1)
  move_down(DY)
  box(2, 202, GW - 3, 226)
  print(t.n, 6, 205, 7)
  icon(ICON_S, 6, 216) print(t.c, 16, 215, 7)
  local x = 60
  for p in all(PART) do if p.tech == t.id and x < 300 then rspr(p.spr, x, 216, 0, min(0.8, min(12 / p.w, 10 / p.hh))) x += 16 end end
  local st = tech[t.id] and "Researched" or tech_avail(t) and (sci >= t.c and "Ⓐ Research" or "Need science") or "Locked"
  if not tech[t.id] and gmode ~= 3 and t.c > LIM.rnd[fac_lvl("rnd")] then st = "Upgrade R&D" end
  print(st, GW - 8, 205, 7, "right")
  move_down(0)
end
function ac_face(x, y, name, dead)
  local k = face_kind(name)
  clip(x - CAMOX, y - CAMOY, 36, 24)
  draw_face(x, y, k, dead and "dead" or "open", dead and "dead" or FACE_REST[k] or "smile")
  clip()
end
function draw_results()
  cls(0)
  local r = results
  move_to(DX // 2, 0)
  box2(30, 14, 370, 226 + DY)
  rectfill(33, 17, 367, 32, 7)
  print(r.title, MID_X, 21, 0, "center")
  box(308, 36, 367, 63)
  spr(FACE.cabin, 309, 37)
  if r.good then draw_face(327, 37, face_kind(r.who), results_t % 110 < 4 and "shut" or "open", "grin")
  elseif r.who then draw_face(327, 37, face_kind(r.who), "dead", "dead")
  else draw_face(327, 37, "bowl", "worry", "wavy", 0, 1) end
  for i, l in ipairs(r.lines) do print(l[1], 42, 40 + (i - 1) * 11, 7) print(l[2], 160, 40 + (i - 1) * 11, 7) end
  print("Flight Log:", 42, 92, 7)
  line(42, 101, 358, 101, 7)
  local n = #r.log
  local nl = 9 + flr(DY / 10)
  for i = max(1, n - nl), n do
    local e = r.log[i]
    local y = 104 + (i - max(1, n - nl)) * 10
    print("[" .. fdur(e.t) .. "] " .. sub(e.s, 1, 44), 42, y, 7)
  end
  if results_t > 15 then
    local s = revert_save and "Ⓐ space center  Ⓧ relaunch  Ⓨ revert VAB" or "Ⓐ space center"
    if results_t % 30 < 20 then print(s, MID_X, 212 + DY, 7, "center") end
  end
  move_to(0, 0)
end
function results_input()
  results_t += 1
  if results_t < 15 then return end
  if btnp(BTN_A) then revert_save = nil transition("fade", 16, function() goto_ksc() end)
  elseif btnp(BTN_Y) and revert_save then do_revert("vab")
  elseif btnp(BTN_X) and revert_save then do_revert("pad") end
end
