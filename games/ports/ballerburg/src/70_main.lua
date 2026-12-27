function _init()
  W, H = max(SCREEN_W, 384), SCREEN_H
  camx, side, mode, me = 0, 0, "menu", 0
  sfx(-1) stat(7)                             -- preload two engine parts, so that the first sfx("name") call does not load them during play
  make_textures()
  new_match()
  if load_match() then mode = "resume" else build_world() end
end

function run_script(f) script = coroutine.create(f) end

function start_turn()
  begin_turn()
  save_in = 3                                 -- keep the save out of the frame that ends the previous turn
  play_turn()
end
function play_turn()
  bubble = nil
  mode = "turn" lock = 14
  if who[me] > 0 then
    mode = "computer"
    run_script(function()
      wait(26)
      local i, vx, vy, ang, pow = computer_turn(me)
      if i then
        sel[me] = i
        local g = guns[me][i]
        wait(10)
        local a0, p0 = g.ang, g.pow
        for k = 1, 24 do g.ang = flr(a0 + (ang - a0) * k / 24) g.pow = flr(p0 + (pow - p0) * k / 24) yield() end
        wait(14)
        fire(vx, vy)
      else pass() end
    end)
  end
end
function pass() after_shot() end
function fire(vx, vy)
  mode = "shot"
  run_script(function() shoot(sel[me], vx, vy) after_shot() end)
end
function after_shot()
  end_turn()
  if over then
    forget_match()
    mode = "end"
    run_script(function()
      wait(20)
      if over.why == "king" then collapse(over.loser) end
      wait(20)
      bubble = nil lock = 20 mode = "over"
      victory_music()
    end)
  else start_turn() end
end

held = {}
function stepper(b)
  if not btn(b) then held[b] = 0 return 0 end
  held[b] = (held[b] or 0) + 1
  local h = held[b]
  if h == 1 then return 1 end
  if h < 15 then return 0 end
  if h < 50 then return h % 3 == 0 and 1 or 0 end
  return b < 2 and (h % 3 == 0 and 1 or 0) or 1
end

function update_turn()
  local n, g = me, guns[me][sel[me]]
  if g.alive then
    local da = stepper(BTN_UP) - stepper(BTN_DOWN)
    local dp = stepper(BTN_RIGHT) - stepper(BTN_LEFT)
    local a, p = mid(0, g.ang + da, 180), mid(5, g.pow + dp, min(20, max(5, powder[n])))
    if a ~= g.ang and a % 5 == 0 then sfx{wave = "sq12", freq = 300 + a * 4, ms = 12, vol = 0.25} end
    if p ~= g.pow then sfx{wave = "tri", freq = 200 + p * 20, ms = 25, vol = 0.5} end
    g.ang, g.pow = a, p
  end
  if btnp(BTN_Y) then next_gun() sfx("select") end
  if btnp(BTN_B, -1) then if bubble then bubble = nil else audience(n) sfx("blip") end end
  if btnp(BTN_X) then waiting = BTN_X elseif btnp(BTN_A, -1) then waiting = BTN_A end
  if saving then return end                   -- both button actions change the world, so they wait until the save is done
  local press = waiting
  waiting = nil
  if press == BTN_X then mode, row, bubble = "market", 5, nil sfx("select") return end
  if press == BTN_A then
    if not g.alive then refuse("No gun! Ⓧ market")
    elseif powder[n] < 5 then refuse("Not enough powder! Ⓧ market")
    elseif balls[n] < 1 then refuse("No balls left! Ⓧ market")
    else
      bubble = nil
      g.pow = min(g.pow, powder[n])
      fire(shot_speed(g, n))
    end
  end
end
function refuse(s) say(me, s) sfx("hurt") end

function update_market()
  local n = me
  if btnp(BTN_UP) then row = (row + 6) % 8 + 1 sfx("blip") end
  if btnp(BTN_DOWN) then row = row % 8 + 1 sfx("blip") end
  if row == 7 then
    if btnp(BTN_LEFT) then tax[n] = max(0, tax[n] - 2) sfx("blip") end
    if btnp(BTN_RIGHT) then tax[n] = min(100, tax[n] + 2) sfx("blip") end
  end
  if btnp(BTN_B, -1) or btnp(BTN_X, -1) then mode = "turn" save_match() return end
  if btnp(BTN_A, -1) then
    if row == 8 then bubble = nil pass()
    elseif row < 7 then
      if can_buy(n, row) then
        buy(n, row) sfx("coin")
        if row == 1 then mode, left, armed = "build", 20, false cx, cy = side_x(n, edge(n) + 2), by[n] - 20 end
      else sfx("hurt") end
    end
  end
end

function stone_fits()
  local x, y = flr(cx), flr(cy)
  local function s(dx, dy) return solid(x + dx, y + dy) end
  return not (s(0, 0) or s(1, 1) or s(-1, 0)) and (s(2, -1) or s(2, 1) or s(-2, -1) or s(-2, 1) or s(1, 2) or s(-1, 2) or s(1, -2) or s(-1, -2))
end
function update_build()
  local n = me
  local v = btn(BTN_A) and 0.5 or 1
  if btn(BTN_LEFT) then cx -= v end if btn(BTN_RIGHT) then cx += v end
  if btn(BTN_UP) then cy -= v end if btn(BTN_DOWN) then cy += v end
  local far = edge(n) + 9
  if n == 0 then cx = mid(2, cx, far) else cx = mid(W - 1 - far, cx, W - 3) end
  cy = mid(H * 0.39, cy, H - 14)
  if not btn(BTN_A) then armed = true end
  if armed and btn(BTN_A) and stone_fits() then
    target(WORLD) rectfill(cx - 1, cy, cx + 1, cy + 1, 7) target()
    left -= 1 sfx{wave = "noise", freq = 1500, ms = 30, vol = 0.4}
  end
  if left == 0 or btnp(BTN_B, -1) then mode = "turn" draw_stores(n) lock = 8 save_match() end
end

function update_menu()
  local change = false
  if btnp(BTN_LEFT) or btnp(BTN_RIGHT) then side = 1 - side sfx("blip") end
  if btnp(BTN_UP) then castle[side] = castle[side] % 6 + 1 change = true end
  if btnp(BTN_DOWN) then castle[side] = (castle[side] + 4) % 6 + 1 change = true end
  if btnp(BTN_X) then who[side] = (who[side] + 1) % 8 sfx("select") end
  if change then sfx("blip") run_script(function() build_world(yield) end) end
  if not script and (btnp(BTN_A, -1) or btnp(BTN_START, -1)) then
    new_match() sfx("powerup") start_turn()
  end
end

function _update60()
  if lock and lock > 0 then lock -= 1 end
  if bubble then bubble.t -= 1 if bubble.t < 0 then bubble = nil end end
  move_stones()
  if saving then step_save()
  elseif save_in then save_in -= 1 if save_in == 0 then save_in = nil save_match() end end
  if script then
    local s = script
    local ok, err = coroutine.resume(s)
    if not ok then printh(err) error(err) end
    if script == s and coroutine.status(s) == "dead" then script = nil end
  end
  if mode == "menu" then update_menu()
  elseif mode == "resume" then
    if btnp(BTN_A, -1) or btnp(BTN_START, -1) then sfx("powerup") play_turn()
    elseif btnp(BTN_B, -1) then mode = "menu" new_match() run_script(function() build_world(yield) end) end
  elseif lock and lock > 0 then
  elseif mode == "turn" then update_turn()
  elseif mode == "market" then update_market()
  elseif mode == "build" then update_build()
  elseif mode == "over" and (btnp(BTN_A, -1) or btnp(BTN_START, -1)) then
    music_stop() over = nil mode = "menu" new_match() run_script(function() build_world(yield) end)
  end
  local aim = ball and ball.x or mode == "end" and side_x(over.loser, 50) or mode == "menu" and side_x(side, 60) or mode ~= "shot" and side_x(me, 60) or camx + SCREEN_W / 2
  camx = mid(0, camx + mid(-7, (aim - SCREEN_W / 2 - camx) * 0.15, 7), W - SCREEN_W)
end

function _draw()
  cls(0)
  camx = camx + 0.0
  local c = camx camx = flr(camx)
  draw_world()
  if mode == "turn" and guns[me][sel[me]].alive then
    local g = guns[me][sel[me]]
    local dir = me == 0 and 1 or -1
    local x, y = axle(g, me)
    y -= 1
    local cs, sn = cos(g.ang / 360) * dir, sin(g.ang / 360)
    for i = 11, 11 + g.pow, 4 do rectfill(x + cs * i, y + sn * i, x + cs * i + 1, y + sn * i + 1, 7) end
    local ay = g.y - 22 - (frame() \ 12) % 2 * 2
    if g.ang > 60 and g.ang < 120 then ay = g.y - 44 end
    circfill(x, ay + 1, 7, 0) circ(x, ay + 1, 7, 7) trifill(x - 4, ay - 1, x + 4, ay - 1, x, ay + 4, 7)
  end
  if mode == "build" then
    local ok = stone_fits()
    drawmode("xor") rect(cx - 4, cy - 3, cx + 4, cy + 4, 7) if ok then rectfill(cx - 1, cy, cx + 1, cy + 1, 7) end drawmode()
  end
  particles()
  camera()
  draw_bubble()
  if mode == "menu" then draw_menu()
  elseif mode == "turn" or mode == "computer" then draw_panel()
    if mode == "turn" then strip(SCREEN_W >= 300 and "Ⓐ fire  Ⓨ gun  Ⓧ market  Ⓑ King" or "Ⓐ fire Ⓨ gun Ⓧ market Ⓑ King") end
  elseif mode == "market" then draw_market() strip("▲▼  Ⓐ buy  Ⓑ back")
  elseif mode == "build" then strip("Ⓐ place a stone, " .. left .. " left  Ⓑ stop")
  elseif mode == "over" then draw_over()
  elseif mode == "resume" then draw_resume() end
  camx = c
end
