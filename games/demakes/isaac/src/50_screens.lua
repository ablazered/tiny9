tick, state, sel, best_floor = 0, "title", 1, 0
P, ROOM, FLOOR, RUN = nil, nil, nil, nil
killer, vs_t, vs_boss, dead_t, floor_card, unlock_msg = nil, 0, nil, 0, 0, nil
TFLIES = {}
for i = 1, 6 do add(TFLIES, {x = i <= 3 and 20 + rnd(80) or 300 + rnd(80), y = 90 + rnd(120), a = rnd(1)}) end
FLOOR_LAST_X, FLOOR_LAST_Y = 4, 3

function _init()
  play_mus("title")
end
function start_run(ci)
  RUN = {seen = {}, pillmap = {}, pillknown = {}, bosses = 0, clean = 0, noheart = 0}
  local effs = {}
  for i = 1, #PILLS do add(effs, i) end
  shuffle_t(effs)
  for i = 1, 6 do RUN.pillmap[i] = effs[i] end
  P = new_player(ci)
  BLUES, CREEP = {}, {}
  state = "loading"
end
function start_run2()
  gen_floor(1)
end
function start_run3()
  enter_room(room_at(4, 3))
  give_start(P)
  P.hold = 0
  STREAK.t = 0
  streak(FLOOR.name, "", 70, "floor")
  state = "play"
  jingle("start")
end
function player_die()
  state = "dying" dead_t = 0
  jingle("lose") music_stop(400)
  sfx{wave = "sq25", freq = 400, slide = -350, ms = 900, vol = 0.6}
  freeze(4) shake(6, 16)
  if killer == "mom_foot" then dset(4, dget(4) + 1) if dget(4) >= 4 then unlock(11) end end
  if FLOOR.n > dget(1) then dset(1, FLOOR.n) end
end
function win_game(final)
  state = "win" dead_t = 0
  dset(2, dget(2) + 1)
  if FLOOR.n == 12 then unlock(10) end
  if final then unlock(10) end
  if P.k == "isaac" then end
  play_mus("win")
  emit("confetti", 200, 100, 30)
end

function _update()
  tick += 1
  for f in all(TFLIES) do f.a += rnd(0.1) - 0.05 f.x = f.x + cos(f.a) * 1.2 f.y = mid(90, f.y + sin(f.a) * 1.2, 210) if f.x > 110 and f.x < 290 then f.a = 0.5 - f.a f.x = f.x < 200 and 110 or 290 end f.x = mid(8, f.x, 392) end
  if unlock_msg and unlock_msg.t > 0 then unlock_msg.t -= 1 end
  if state == "title" then
    if (btnp(4) or btnp(8)) and not transitioning() then
      transition("iris", 24, function() state = "select" sel = 1 end)
      sfx("select")
    end
  elseif state == "select" then
    if btnp(0) then sel = (sel - 2) % #CHARS + 1 sfx{wave = "sq50", freq = 500, ms = 40, vol = 0.3} end
    if btnp(1) then sel = sel % #CHARS + 1 sfx{wave = "sq50", freq = 560, ms = 40, vol = 0.3} end
    if btnp(5) then state = "title" end
    if (btnp(4) or btnp(8)) and not transitioning() then
      if unlocked(sel) then
        local s = sel
        transition("iris", 24, function() start_run(s) end)
        sfx("select")
      else sfx{wave = "sq12", freq = 120, ms = 150, vol = 0.4} shake(2, 4) end
    end
  elseif state == "loading" then
    load_t = (load_t or 0) + 1
    if load_t == 1 then start_run2() elseif load_t >= 2 then load_t = 0 start_run3() end
  elseif state == "vs" then
    vs_t += 1
    if vs_t > 80 or (vs_t > 20 and btnp(4)) then state = "play" end
  elseif state == "play" then
    update_play()
  elseif state == "dying" then
    dead_t += 1
    if dead_t == 20 then play_mus("over", true) end
    if dead_t > 40 and (btnp(4) or btnp(8)) and not transitioning() then
      transition("fade", 20, function() state = "title" play_mus("title") end)
    end
  elseif state == "win" then
    dead_t += 1
    if dead_t > 45 and (btnp(4) or btnp(8)) and not transitioning() then
      transition("fade", 20, function() state = "title" play_mus("title") end)
    end
  end
end
function update_play()
  if STREAK.t > 0 then STREAK.t -= 1 end
  if POCKETMSG.t > 0 then POCKETMSG.t -= 1 end
  if pan then
    pan.t += 1
    if pan.t >= 10 then pan = nil end
    return
  end
  if transitioning() then return end
  if ROOM.x >= 0 then FLOOR_LAST_X, FLOOR_LAST_Y = ROOM.x, ROOM.y end
  if tick % 4 == 0 then update_dmap() end
  if ENV.freeze > 0 then ENV.freeze -= 1 end
  if ENV.slow > 0 then ENV.slow -= 1 end
  update_player()
  if state ~= "play" or pan then return end
  for e in all(ENEMIES) do
    if e.boss then update_boss(e) else update_enemy(e) end
    if state ~= "play" then return end
  end
  update_tears()
  update_stomps()
  if not ROOM.cleared and ROOM.type ~= "boss" and #ENEMIES == 0 then room_cleared() end
end

function draw_bg_at(i, ox, oy)
  sheet(i) sspr(0, 0, PLAN_W, PLAN_H, ox, oy) sheet(0)
end
function _draw()
  cls(0)
  if SW > PLAN_W or SH > PLAN_H then surround() end
  if state == "title" then draw_title()
  elseif state == "select" then draw_select()
  elseif state == "loading" then
    load_t = (load_t or 0) + 1
    if load_t == 1 then start_run2() elseif load_t >= 2 then load_t = 0 start_run3() end
  elseif state == "vs" then draw_vs()
  elseif state == "play" or state == "dying" then
    if state == "dying" and dead_t > 20 then draw_will() return end
    ensure_bg()
    local ox, oy = view()
    if SMALL then clip(0, 0, ROOMW, SH) else clip(ox, oy + 40, PLAN_W, PLAN_H - 40) end
    camera(-ox, -oy)
    if pan then
      local d = DOORS[pan.d]
      local k = pan.t / 10
      local sx, sy = d[1] * 400, d[2] * 240
      draw_bg_at(old_bg, flr(-sx * k), flr(-sy * k))
      draw_bg_at(cur_bg, flr(sx * (1 - k)), flr(sy * (1 - k)))
    else
      draw_bg_at(cur_bg, 0, 0)
      draw_fires()
      draw_pickups()
      draw_enemies()
      draw_familiars()
      if state == "play" or dead_t < 20 then
        if state == "dying" then dspr("isaac_dead", P.x, P.y) else draw_player() end
      end
      draw_shots()
      particles()
    end
    camera() clip()
    draw_hud(ox, oy)
  elseif state == "win" then draw_win() end
end

WINGP = {0, -14, 30, -30, 62, -40, 98, -38, 112, -30, 100, -22, 108, -12, 92, -6, 98, 4, 78, 6, 80, 16, 56, 16, 50, 24, 24, 18, 0, 14}
function wing(cx, cy, s)
  local p = {}
  for i = 1, #WINGP, 2 do add(p, cx + s * WINGP[i]) add(p, cy + WINGP[i + 1]) end
  polyfill(p, 0) poly(p, 7)
  for i = 9, #WINGP - 2, 4 do line(cx + s * 6, cy, cx + s * WINGP[i], cy + WINGP[i + 1], 7) end
  for k = 0, 3 do line(cx + s * (14 + k * 22), cy - 18 - k * 4, cx + s * (30 + k * 22), cy - 26 - k * 3, 7) end
  hatchbox(cx + (s > 0 and 2 or -40), cy - 12, cx + (s > 0 and 40 or -2), cy + 10, 3)
  local fl = flr(sin(tick / 60) * 2)
  line(cx + s * 4, cy - 10 + fl, cx + s * 100, cy - 36, 7)
end
function draw_title()
  for i = 0, SMALL and -1 or 6 do
    local x, y = LX((i * 67) % 380 + 10), LY(170 + (i * 37) % 60)
    circ(x, y, 5, 7) line(x, y + 5, x, y + 16, 7) line(x - 6, y + 9, x + 6, y + 9, 7)
  end
  local ly = LY(0) + (SMALL and -4 or 0)
  wing(LX(114), ly + 50, -1) wing(LX(286), ly + 50, 1)
  local lx = LX(200) - 200
  font(2) print("THE BINDING OF", lx + 144, ly + 6, 7) font(0)
  rectfill(lx + 116, ly + 24, lx + 284, ly + 66, 7)
  color(0) text_scaled("ISAAC", lx + 126, ly + 30, 5) color(7)
  rect(lx + 114, ly + 22, lx + 286, ly + 68, 7)
  rectfill(lx + 232, ly + 66, lx + 290, ly + 78, 7) color(0) print("REBIRTH", lx + REBIRTH_X, ly + 68, 0) color(7)
  local nx, ny = lx + 136, ly + 86
  local nh = min(150, SH - ny - 14)
  local k = nh / 150
  local note = {nx, ny, nx + 128, ny + 4, nx + 124, ny + nh - 4, nx + 6, ny + nh, nx - 4, ny + flr(80 * k)}
  polyfill(note, 0) poly(note, 7)
  local fy = max(ny + flr(92 * k), ny + 50)
  line(nx + 40, ny + 4, nx + 28, fy, 7) line(nx + 86, ny + 6, nx + 98, fy, 7)
  if SMALL then oval(nx + 32, fy - 6, nx + 96, fy + 2, 7) else oval(nx + 22, fy - 10, nx + 106, fy + 12, 7) end
  local bob = flr(sin(tick / 50) * 1.5 + 0.5)
  dspr_b("isaac_down", nx + 64, fy - 18 + bob)
  dspr_b("body_1", nx + 64, fy + bob)
  for f in all(TFLIES) do dspr(tick % 6 < 3 and "fly" or "fly_2", LX(f.x), LY(f.y)) end
  if tick % 30 < 20 then font(2) print("PRESS START", nx + 20, max(fy + 3, ny + nh - 32), 7) font(0) end
  local bf = max(1, dget(1))
  print("BEST " .. FLOORS[min(12, bf)].name, 6, SH - 14, 7)
  if dget(2) > 0 then print("WINS " .. dget(2), SW - 60, SH - 14, 7) end
end
function draw_select()
  local cx = SW / 2
  font(2) print("WHO AM I?", SW // 2, LY(8), 7, "center") font(0)
  local c = CHARS[sel]
  local my = LY(100)
  local gap = min(74, flr((SW - 60) / 5))
  for i = -2, 2 do
    local ci = (sel - 1 + i) % #CHARS + 1
    dspr_s(CHARS[ci].k .. (unlocked(ci) and "_down" or "_down$"), cx + i * gap, my, i == 0 and 2 or 1)
  end
  rect(cx - 42, my - 38, cx + 42, my + 38, 7)
  local ty = my + 46
  font(2) print(unlocked(sel) and c.name or "?????", SW // 2, ty, 7, "center") font(0)
  local hy, iy = ty + 30, ty + 60
  if SMALL then hy, iy = ty + 24, ty + 24 end
  if unlocked(sel) then
    local nh = ceil(c.hp / 2) + ceil((c.soul or 0) / 2) + ceil((c.black or 0) / 2)
    local its = {}
    if c.act and (not c.needd6 or dget(9) > 0) then add(its, c.act) end
    for k in all(c.items or {}) do if ITEM[k] then add(its, k) end end
    if c.pill then add(its, "pill_1") end
    if c.random then add(its, "?") end
    local hx = cx - nh * 7 + 7
    if SMALL then hx = cx - (nh * 14 + #its * 30) / 2 + 7 end
    local i = 0
    for h = 1, ceil(c.hp / 2) do dspr("hud_heart", hx + i * 14, hy) i += 1 end
    for h = 1, ceil((c.soul or 0) / 2) do dspr("hud_soul", hx + i * 14, hy) i += 1 end
    for h = 1, ceil((c.black or 0) / 2) do dspr("hud_black", hx + i * 14, hy) i += 1 end
    if c.lost then print("x", cx - 3, hy - 4, 7) end
    local ix = SMALL and hx + nh * 14 + 8 or cx - (#its - 1) * 15
    for j, k in ipairs(its) do dspr(k, ix + (j - 1) * 30, iy) end
  else
    dspr(c.why, cx - 30, hy + 4)
    print(c.lock, cx - 14, hy, 7)
  end
  print("◄", cx - 2 * gap - 34, my - 4, 7) print("►", cx + 2 * gap + 28, my - 4, 7)
  if tick % 30 < 20 then print("Ⓐ start   Ⓑ back", cx - 51, SH - 14, 7) end
end
function draw_vs()
  rectfill(0, 0, SW - 1, SH - 1, 7)
  local k = mid(0, vs_t / 12, 1)
  local lx, gy = LX(200) - 200, SH - (SMALL and 40 or 70)
  ovalfill(lx + 30, gy, lx + 170, gy + 30, 0) ovalfill(lx + 220, gy + 6, lx + 380, gy + 42, 0)
  color(0)
  local nm = string.upper(BOSS[vs_boss].name)
  local ty = LY(30)
  text_scaled(string.upper(P.name), flr(lx + 40 - (1 - k) * SLIDE_PX), ty, 3)
  text_scaled("VS", lx + 180, ty, 4)
  local sc = #nm > 10 and 2 or 3
  text_scaled(nm, flr(min(lx + 392 - text_width(nm) * sc, lx + REBIRTH_X) + (1 - k) * SLIDE_PX), ty + 4 + (sc == 2 and 8 or 0), sc)
  color(7)
  dspr_s(P.k .. "_down", lx + 100, gy - 20, 2)
  dspr_s(BOSS[vs_boss].art, lx + 300, gy - 10 + flr(sin(vs_t / 20) * 2), SMALL and 1 or 1.5)
end
function draw_will()
  rectfill(0, 0, SW - 1, SH - 1, 7)
  local function X(x) return LX(x) end
  local Y = LY
  local note = {X(66), Y(6), X(334), Y(10), X(330), Y(234), X(70), Y(230), X(62), Y(120)}
  polyfill(note, 0) poly(note, 7)
  for x = 74, 320, 22 do pset(X(x), Y(12) + x % 5, 7) end
  font(SMALL and 0 or 1)
  print("DEAR DIARY,", X(84), Y(18), 7) print("TODAY I DIED.", X(84), Y(32), 7)
  print("Me", X(256), Y(14), 7) line(X(270), Y(22), X(282), Y(30), 7)
  dspr("isaac_dead", X(296), Y(36))
  print("I WAS KILLED BY", X(84), Y(54), 7) print("THIS THING →", X(84), Y(68), 7)
  rect(X(232), Y(46), X(296), Y(96), 7)
  local kk = killer or "isaac_hurt"
  if not has_art(kk) then kk = "isaac_hurt" end
  dspr(kk, X(264), Y(71))
  print("IN SOME " .. string.upper(FLOORS[FLOOR.n].word), X(84), Y(104), 7)
  print("I LEAVE ALL THAT I OWN", X(84), Y(124), 7) print("TO MY CAT GUPPY", X(84), Y(138), 7)
  font(0)
  local most = SMALL and 5 or 16
  for i, k in ipairs(P.items) do
    if i <= most then dspr(k, X(96) + ((i - 1) % 8) * 28, Y(166) + flr((i - 1) / 8) * 26) end
  end
  local cs = SMALL and Y(150) - 10 or Y(150)
  print("Cool Stuff!", X(254), cs, 7) line(X(252), cs + 4, X(236), cs + 12, 7)
  font(SMALL and 0 or 1)
  local gy = SMALL and Y(194) or Y(202)
  print("GOODBYE CRUEL WORLD", X(84), gy, 7)
  print("XOXO " .. P.name, X(232), Y(216), 7)
  font(0)
  rectfill(X(236), Y(100), X(322), Y(100) + 13, 7) color(0) print(FLOOR.name, X(236 + 4), Y(100) + 2, 0) color(7)
  local bf = max(dget(1), FLOOR.n)
  local by = SMALL and gy + 11 or Y(218)
  print("BEST " .. FLOORS[min(12, bf)].name, X(84), by, 7)
  if FLOOR.n >= bf and FLOOR.n > 1 then print("NEW BEST!", X(160), by, 7) end
  dspr("hud_coin", X(262), Y(170)) print(P.coins, X(272), Y(170) - 4, 7) dspr("skull_pot", X(300), Y(170)) print(P.kills, X(312), Y(170) - 4, 7)
  if dead_t > 40 then local x, y = X(314), Y(226) - 20 rectfill(x, y, x + 20, y + 20, 7) color(0) font(2) print("Ⓐ", x + 6, y + 2, 0) font(0) color(7) end
end
function draw_win()
  rectfill(0, 0, SW - 1, SH - 1, 0)
  local cx = SW / 2
  font(2) print("THE END", SW // 2, LY(20), 7, "center") font(0)
  local cy = LY(110)
  dspr_s("big_chest", cx, cy, SMALL and 1.5 or 2)
  dspr_b(P.k .. "_down", cx, cy - (SMALL and 20 or 28) + flr(sin(tick / 40) * 2))
  print(FLOOR.name .. " - " .. P.name, SW // 2, LY(156) - (SMALL and 4 or 0), 7, "center")
  local n = min(#P.items, flr((SW - 40) / 26))
  for i, k in ipairs(P.items) do if i <= n then dspr(k, cx - (n - 1) * 13 + (i - 1) * 26, SH - 54 + (SMALL and 14 or 0)) end end
  print("WINS " .. dget(2), cx - 24, SH - 28 + (SMALL and 8 or 0), 7)
  if dead_t > 45 and tick % 30 < 20 then print("Ⓐ", cx - 4, SH - 14, 7) end
end

