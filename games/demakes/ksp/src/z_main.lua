
title_sel = 1
function title_open()
  state = "title"
  play_music("title")
  controls{["up/down"] = "pick mode", A = "start", Y = "new game"}
  title_info = {}
  for m = 1, 3 do title_info[m] = dget(10 + m) > 0 end
  best_firsts = dget(20)
end
title_ask = false
function title_input()
  if title_ask then
    if btnp(BTN_A) then title_ask = false title_go(true) elseif btnp(BTN_B) then title_ask = false sfx("blip") end
    return
  end
  if btnp(BTN_UP) then title_sel = (title_sel - 2) % 3 + 1 sfx("blip") end
  if btnp(BTN_DOWN) then title_sel = title_sel % 3 + 1 sfx("blip") end
  if btnp(BTN_Y) and title_info[title_sel] and not transitioning() then title_ask = true sfx("select") return end
  if (btnp(BTN_A) or btnp(BTN_Y)) and not transitioning() then title_go(btnp(BTN_Y)) end
end
function title_go(fresh)
  jingle("start")
  transition("iris", 24, function()
    if fresh or not load_game(title_sel) then new_game(title_sel) end
    fx_clear()
    goto_ksc()
  end)
end
function draw_title()
  cls(0)
  local tk = t()
  for i, st in ipairs(STARS) do pset((st.a / TAU * GW + tk * 2) % GW, st.y * (150 + DY), 7) end
  move_to(DX // 2, COMPACT and -36 or DY)
  local cx, cy, r = 200, 560, 400
  for y = 160, 239, 2 do
    local dy = y - cy
    local w = msqrt(max(0, r * r - dy * dy))
    line(cx - w, y, cx + w, y, 7)
  end
  circ(cx, cy, r, 7) circ(cx, cy, r + 3, 7)
  for i = 0, 4 do local x = (i * 97 + tk * 6) % (GW + 80) - 40 - DX // 2 spr(CLOUD, x, 170 + (i % 3) * 14) end
  move_to(DX // 2, DY / 2)
  circfill(326, 108, 22, 0) circ(326, 108, 22, 7)
  circ(318, 100, 5, 7) circ(334, 114, 4, 7) circ(330, 96, 2, 7) circ(314, 116, 3, 7)
  move_to(DX // 2, DY)
  local lt = (tk * 30) % 300
  local ry = 196 - lt * lt * 0.004
  if ry > 70 then
    rspr(PART[PID["FL-T400 Fuel Tank"]].spr, 372, ry, 0, 0.6)
    rspr(PART[PID["Mk1 Command Pod"]].spr, 372, ry - 12, 0, 0.6)
    local L = 10 + rnd(6)
    trifill(368, ry + 9, 376, ry + 9, 372, ry + 9 + L, 7)
    if flr(tk * 30) % 4 == 0 then emit("smoke", 372 + DX // 2, ry + 14 + DY, 1, {vy = 0.5, life = 40, shape = "disc", fade = "shrink", size = 3}) end
  end
  move_to(DX // 2, DY / 2)
  local kx, ky = 92 + sin(tk / 9) * 10, 126 + sin(tk / 5) * 6
  rspr(EVA, kx, ky, sin(tk / 11) * 0.06, 2)
  move_to(DX // 2, COMPACT and -20 or DY / 4)
  rectfill(-DX // 2, 22, GW - 1 - DX // 2, 74, 7)
  color(0)
  text_scaled("KERBAL", 146, 26, 3)
  font(2) print("SPACE PROGRAM", MID_X - 13 * 4, 56, 0) font(0)
  color(7)
  move_to(DX // 2, COMPACT and -34 or DY / 2)
  local modes = {"Career", "Science", "Sandbox"}
  for i, m in ipairs(modes) do
    local y = COMPACT and 92 + (i - 1) * 12 or 92 + (i - 1) * 16
    local s = m .. (title_info[i] and " (saved)" or "")
    if i == title_sel then rectfill(150, y - 2, 290, y + 10, 7) print(s, 220, y, 0, "center") else rectfill(150, y - 2, 290, y + 10, 0) rect(150, y - 2, 290, y + 10, 7) print(s, 220, y, 7, "center") end
  end
  local s = "World firsts: " .. best_firsts
  local fy = COMPACT and 128 or 141
  rectfill(150, fy, 290, fy + 10, 0) print(s, 220, fy + 1, 7, "center")
  move_to(DX // 2, DY)
  rectfill(-DX // 2, 197, GW - 1 - DX // 2, 227, 0)
  for i, l in ipairs(MUSIC_CREDITS) do print(l, MID_X, 198 + (i - 1) * 10, 7, "center") end
  move_to(DX // 2, DY / 2)
  if title_ask then
    box2(90, 90, 310, 150)
    local m = ({"Career", "Science", "Sandbox"})[title_sel]
    print("Start a new " .. m .. " game?", MID_X, 100, 7, "center")
    print("The saved one is lost.", MID_X - 22 * 3, 112, 7)
    print("Ⓐ new game   Ⓑ keep save", MID_X - 24 * 3, 132, 7)
  end
  move_to(0, 0)
end
MUSIC_CREDITS = {"Kevin MacLeod (incompetech.com), CC BY 4.0: Sneaky Adventure,",
  "Arcadia, Impact Lento, Dreamy Flashback, Frost Waltz, Frozen",
  "Star, Bathed in the Light, Wizardtorium. Theme: F. Falanghe"}

function _init()
  screen_size()
  gmode = nil
  ut = 0
  craft = stock_craft("Jumping Flea")
  saved_craft = {}
  contracts, vessels, crew, firsts, subj, sci_by, flags_planted = {}, {}, {}, {}, {}, {}, {}
  funds, sci, rep = 0, 0, 0
  tech, fac = {start = true}, {}
  flight_t = 0
  dheat = 1
  state = "loading"
  load_i = 0
end
LOAD_TIPS = {"Reticulating Splines...", "Adding Hype...", "Calibrating Ambition...", "Increasing Tire Pressure...", "Placating Kraken...", "Generating Terrain..."}
LOAD_K = 1
function load_step()
  local c = stat(1) or 1
  if load_i > 0 then LOAD_K = mid(1, min(LOAD_K * 2, flr(LOAD_K * 0.7 / max(0.05, c))), 6) end
  for _ = 1, LOAD_K do
    if load_i >= #LOADQ then ksc_objects() title_open() return end
    if not LOADQ[load_i + 1]() then load_i += 1 end
  end
end
function draw_loading()
  move_to(DX // 2, DY / 2)
  rectfill(-DX // 2, 60, GW - 1 - DX // 2, 110, 7)
  color(0) text_scaled("KERBAL", 146, 64, 3) font(2) print("SPACE PROGRAM", 148, 92, 0) font(0) color(7)
  local tip = LOAD_TIPS[flr(load_i / 12) % #LOAD_TIPS + 1]
  print(tip, MID_X, 150, 7, "center")
  rect(100, 170, 300, 180, 7)
  rectfill(102, 172, 102 + flr(196 * load_i / max(1, #LOADQ)), 178, 7)
  move_to(0, 0)
end
function _update()
  gframe = (gframe or 0) + 1
  dheat = ({0.75, 1, 1.25})[difficulty() + 1]
  if state ~= "flight" then flight_t += 1 end
  if transitioning() then return end
  if state == "loading" then load_step() return end
  if gframe % 30 == 0 then crew_respawn() end
  if state == "title" then title_input()
  elseif state == "ksc" then ksc_input()
  elseif state == "vab" then vab_input()
  elseif state == "flight" then flight_update()
  elseif state == "scr" then screen_input()
  elseif state == "results" then results_input() end
  game_hints()
  if firsts then
    local n = 0
    for _ in pairs(firsts) do n += 1 end
    if n > (best_firsts or 0) then best_firsts = n dset(20, n) end
  end
end
function _draw()
  cls(0)
  ps_frame()
  local night = false
  if state == "flight" and act then night = mapview > 0
  elseif state == "scr" and scr.id == "trk" then night = true end
  invert(night)
  if state == "loading" then draw_loading()
  elseif state == "title" then draw_title()
  elseif state == "ksc" then draw_ksc()
  elseif state == "vab" then draw_vab()
  elseif state == "flight" and act then
    if mapview > 0 then draw_map() else draw_flight_world() draw_flight_objects() end
    particles()
    draw_flight_hud()
    if ymenu then draw_menu(ymenu, GW - 160, 40, 156) end
    if sci_box then move_to(DX // 2, 0) draw_sci_box() move_to(0, 0) end
  elseif state == "scr" then draw_screen()
  elseif state == "results" then draw_results() end
  draw_floats()
end
FLOATS = {}
function float_text(s, x, y, n) add(FLOATS, {s = s, x = x, y = y, t = 0, n = n or 36}) end
function draw_floats()
  for f in all(FLOATS) do
    f.t += 1
    if f.t > f.n then del(FLOATS, f) else local ink = state == "flight" and mapview == 0 and sky_ink(f.x, f.y) or 7 text_outline(f.s, f.x - text_width(f.s) // 2, f.y - f.t * 0.5, ink) end
  end
end
function draw_sci_box()
  local b = sci_box
  box2(60, 50, 340, 150)
  rectfill(63, 53, 337, 64, 7)
  print(EXP[b.e].n, MID_X, 55, 0, "center")
  textbox(b.title, 70, 70, 260, "left", 7)
  icon(ICON_S, 70, 101) print("Recovery: +" .. fmt1(b.val), 80, 100, 7)
  icon(ICON_S, 70, 113) print("Transmit: +" .. fmt1(b.tx), 80, 112, 7)
  print("Ⓐ Keep" .. (act_ant() and "  Ⓨ Transmit" or "") .. "  Ⓑ Discard", 70, 134, 7)
end
