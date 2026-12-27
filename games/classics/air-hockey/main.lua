-- name: Air Hockey
-- id: air-hockey
-- how: Hit puck into opponent's goal
--   Score 7 to win
--   Puck speeds up each hit
--   Block shots with your paddle
-- controls: dpad=move paddle A=start or back to title
-- screen: min 128x64
-- hook: the puck whistles past your paddle and you feel the ice under it
-- design: ice: new 1, speed 2, bounce 3, mixed 4

local WIN_SCORE = 7

state, tick = "title", 0
trail, ta = {}, {}

local function layout()
  SW, SH = width(), height()
  tiny = SH < 100
  local hud = tiny and 0 or SH // 8
  FY = hud
  FH = SH - 2 * hud - (tiny and 1 or 0)
  K = FH / 180
  local m = tiny and 12 or flr(20 * K)
  FW = min(SW - 2 * m, flr(2.5 * FH))
  FX = (SW - FW) // 2
  GOAL_W = flr(64 * K)
  GOAL_Y_TOP = FY + (FH - GOAL_W) // 2
  GOAL_Y_BOT = GOAL_Y_TOP + GOAL_W
  PADDLE_R, PUCK_R = flr(18 * K), max(tiny and 4 or 7, flr(10 * K))
end

-- No sound on 128x64: the board has no sound, and the engine's sound code does not fit in the Lua memory of the board.
local function snd(n) if not tiny then sfx(n) end end
local function jing(n) if not tiny then jingle(n) end end
local function tune() local s = not tiny and data("music.grid") if s then music(s:sub(1, #s), true) end end

local function title_pucks()
  ta = {}
  for i = 1, 3 do
    add(ta, {x = rnd(SW * 0.75) + SW / 8, y = rnd(SH * 0.67) + SH / 6,
      vx = (rnd(4) + 2) * K * (rnd(1) < 0.5 and 1 or -1), vy = (rnd(3) + 1.5) * K * (rnd(1) < 0.5 and 1 or -1)})
  end
end

local function reset_puck(who_scored)
  bx, by = FX + FW / 2, FY + FH / 2
  speed_mult = 1.0
  local ang = (who_scored == "ai") and (rnd(0.3) - 0.15 + 0.5) or (rnd(0.3) - 0.15)
  bvx, bvy = polar(3.8 * K, ang)
  trail = {}
end

local function start_game()
  pscore, ascore = 0, 0
  px, py = FX + 45 * K, FY + FH / 2
  ax, ay = FX + FW - 45 * K, FY + FH / 2
  just_scored, scored_timer, goal_flash_timer, ignore_a_timer = nil, 0, 0, 0
  reset_puck(nil)
end

function _init()
  srand(99)
  layout()
  state, tick = "title", 0
  title_pucks()
  start_game()
  tune()
end

local function draw_paddle(x, y, cpu)
  local r = PADDLE_R
  if tiny then
    circfill(x, y, r, 7)
    circfill(x, y, cpu and r - 2 or 1, 0)
    if cpu then circfill(x, y, 1, 7) end
    return
  end
  local s = max(1, r // 6)
  circfill(x + s, y + s, r, 7)
  circfill(x, y, r, 0)
  circ(x, y, r, 7)
  circ(x, y, r - 1, 7)
  local i = flr(r * 0.72)
  if cpu then
    circ(x, y, i, 7)
    local d = flr(r * 0.61)
    for o = 0, 1 do
      line(x - d + o, y - d, x + d + o, y + d, 7)
      line(x + d + o, y - d, x - d + o, y + d, 7)
    end
  else
    circfill(x, y, i, 7)
    circfill(x, y, r // 6, 0)
    local a, b = r - r // 6, r - flr(r * 0.44)
    line(x - a, y, x - b, y, 0)
    line(x + b, y, x + a, y, 0)
    line(x, y - a, x, y - b, 0)
    line(x, y + b, x, y + a, 0)
  end
end

local function draw_puck(x, y, r)
  local s = max(1, r // 5)
  circfill(x + s, y + s, r, 7)
  circfill(x, y, r, 7)
  if r >= 5 then
    circ(x, y, flr(r * 0.7), 0)
    circ(x, y, flr(r * 0.6), 0)
  end
end

local function bounce(ox, oy)
  local nx, ny = unit(ox, oy)
  bx += ox
  by += oy
  local dot = bvx * nx + bvy * ny
  local rvx, rvy = bvx - 2 * dot * nx, bvy - 2 * dot * ny
  speed_mult = min(speed_mult + 0.1, 2.5)
  local spd = min(sqrt(rvx * rvx + rvy * rvy) * speed_mult, 12 * K)
  local ux, uy = unit(rvx, rvy)
  bvx, bvy = ux * spd, uy * spd
  emit("sparks", bx, by, tiny and 2 or 5)
end

local function goal(who, gx)
  if who == "player" then pscore += 1 else ascore += 1 end
  just_scored, scored_timer, goal_flash_timer = who, 75, 8
  if who == "player" then
    snd("coin")
    emit("confetti", gx, by, tiny and 10 or 30)
  else
    snd("hurt")
    emit("explosion", gx, by, tiny and 8 or 20)
  end
  emit("sparks", gx, by, tiny and 6 or 18)
  shake(tiny and 2 or 5, 12)
  flash(6)
end

function _update()
  tick += 1
  if state == "title" then
    for t in all(ta) do
      t.x += t.vx
      t.y += t.vy
      local e = 20 * K
      if t.x < e or t.x > SW - e then t.x, t.vx = clamp(t.x, e, SW - e), -t.vx end
      if t.y < e or t.y > SH - e then t.y, t.vy = clamp(t.y, e, SH - e), -t.vy end
    end
    if btnp(4) then
      start_game()
      state = "play"
      jing("start")
    end
    return
  end

  if state == "win" or state == "lose" then
    ignore_a_timer -= 1
    if ignore_a_timer <= 0 and btnp(4) then
      state = "title"
      tune()
      title_pucks()
    end
    return
  end

  if goal_flash_timer > 0 then goal_flash_timer -= 1 end
  if scored_timer > 0 then
    scored_timer -= 1
    if scored_timer == 0 then
      local who = just_scored
      just_scored = nil
      if pscore >= WIN_SCORE or ascore >= WIN_SCORE then
        state = pscore >= WIN_SCORE and "win" or "lose"
        jing(state)
        if not tiny then music() end
        ignore_a_timer = 20
        if state == "win" and pscore > dget(0) then dset(0, pscore) end
      else
        reset_puck(who)
      end
    end
    return
  end

  local pspd = 5 * K
  if btn(0) then px -= pspd end
  if btn(1) then px += pspd end
  if btn(2) then py -= pspd end
  if btn(3) then py += pspd end
  px = clamp(px, FX + PADDLE_R, FX + FW / 2 - 2)
  py = clamp(py, FY + PADDLE_R, FY + FH - PADDLE_R)

  local ai_spd = (3.0 + speed_mult * 0.3) * K
  local ai_ty, ai_tx = FY + FH / 2, FX + FW - 52 * K
  if bvx > 0 then
    local tt = (ax - bx) / (bvx + 0.001)
    if tt > 0 and tt < 80 then ai_ty = by + bvy * tt * 0.6 end
  end
  ai_ty = clamp(ai_ty, FY + PADDLE_R, FY + FH - PADDLE_R)
  ax, ay = approach(ax, ai_tx, ai_spd), approach(ay, ai_ty, ai_spd)
  ax = clamp(ax, FX + FW / 2 + 2, FX + FW - PADDLE_R)
  ay = clamp(ay, FY + PADDLE_R, FY + FH - PADDLE_R)

  add(trail, {x = bx, y = by})
  if #trail > 8 then deli(trail, 1) end
  bx += bvx
  by += bvy

  if by - PUCK_R < FY then
    by, bvy = FY + PUCK_R, abs(bvy)
    snd("bounce")
  end
  if by + PUCK_R > FY + FH then
    by, bvy = FY + FH - PUCK_R, -abs(bvy)
    snd("bounce")
  end
  local in_goal = by >= GOAL_Y_TOP and by <= GOAL_Y_BOT
  if bx - PUCK_R < FX then
    if in_goal then goal("ai", FX) else
      bx, bvx = FX + PUCK_R, abs(bvx)
      snd("bounce")
    end
  end
  if bx + PUCK_R > FX + FW then
    if in_goal then goal("player", FX + FW) else
      bx, bvx = FX + FW - PUCK_R, -abs(bvx)
      snd("bounce")
    end
  end
  if scored_timer > 0 then return end

  local hit, ox, oy = circ_hit(bx, by, PUCK_R, px, py, PADDLE_R)
  if hit then
    bounce(ox, oy)
    snd("hit")
    freeze(2)
  end
  hit, ox, oy = circ_hit(bx, by, PUCK_R, ax, ay, PADDLE_R)
  if hit then
    bounce(ox, oy)
    snd("blip")
  end

  local cs = sqrt(bvx * bvx + bvy * bvy)
  if cs < 2.5 * K then
    local ux, uy = unit(bvx, bvy)
    bvx, bvy = ux * 3.2 * K, uy * 3.2 * K
  end
end

local function draw_rink()
  local x1, y1, cx, cy = FX + FW, FY + FH, FX + FW / 2, FY + FH / 2
  local p, n = flr(11 * K), flr(8 * K)
  rectfill(FX, FY, x1, y1, 0)
  circ(cx, cy, flr(30 * K), 7)
  circfill(cx, cy, max(1, flr(4 * K)), 7)
  line(cx, FY, cx, y1, 7)
  rect(FX, FY, x1, y1, 7)
  rect(FX + 2, FY + 2, x1 - 2, y1 - 2, 7)
  circ(FX, cy, flr(22 * K), 7)
  circ(x1, cy, flr(22 * K), 7)
  rectfill(0, FY + 1, FX - 1, y1 - 1, 0)
  rectfill(x1 + 1, FY + 1, SW - 1, y1 - 1, 0)
  for side = 0, 1 do
    local x, o = side == 0 and FX or x1, side == 0 and -1 or 1
    local back = x + o * n
    rectfill(x - 3 * o, GOAL_Y_TOP + 1, x + o, GOAL_Y_BOT - 1, 0)
    rectfill(back, GOAL_Y_TOP - p // 2, x - 3 * o, GOAL_Y_TOP + p // 2, 7)
    rectfill(back, GOAL_Y_BOT - p // 2, x - 3 * o, GOAL_Y_BOT + p // 2, 7)
    line(back, GOAL_Y_TOP, back, GOAL_Y_BOT, 7)
    for yy = GOAL_Y_TOP + p // 2, GOAL_Y_BOT - p // 2, max(2, n) do line(back, yy, x + o, yy, 7) end
  end
end

local function draw_hud()
  if tiny then
    print(pscore, FX // 2, 2, 7, "center")
    print(ascore, SW - FX // 2, 2, 7, "center")
    return
  end
  local cx = SW / 2
  local ty = (FY - 16) // 2
  line(cx, 2, cx, FY - 3, 7)
  print("YOU", cx - 70, ty + 4, 7)
  font(2)
  print(pscore, cx - 28, ty, 7)
  print(ascore, cx + 10, ty, 7)
  font(0)
  print("CPU", cx + 40, ty + 4, 7)
  local pip_y, step, r = (FY + FH + SH) // 2, 14, max(2, flr(5 * K))
  for i = 0, WIN_SCORE - 1 do
    local lx, rx = cx - WIN_SCORE * step - 2 + i * step, cx + step - 2 + i * step
    if i < pscore then circfill(lx, pip_y, r, 7) else circ(lx, pip_y, r, 7) end
    if i < ascore then circfill(rx, pip_y, r, 7) else circ(rx, pip_y, r, 7) end
  end
end

local function banner(w, h, cy)
  rectfill(SW / 2 - w / 2 - 3, cy - h / 2 - 3, SW / 2 + w / 2 + 3, cy + h / 2 + 3, 7)
  rectfill(SW / 2 - w / 2, cy - h / 2, SW / 2 + w / 2, cy + h / 2, 0)
end
local function ctext(s, y, f)
  font(f or 0)
  local w, h = text_width(s), f == 2 and 16 or 10
  local x = (SW - w) // 2
  rectfill(x - 2, y - 1, x + w + 1, y + h - 1, 0)
  print(s, x, y, 7)
  font(0)
end

function _draw()
  cls(0)
  if state == "title" then
    local function y(v) return flr(v * SH / 240) end
    local rr = min(94 * K, SH / 2 - 30)
    if not tiny then
      circ(SW / 2, SH / 2, rr, 7)
      circ(SW / 2, SH / 2, rr - 2, 7)
      circfill(SW / 2, SH / 2, 5 * K, 7)
      for t in all(ta) do draw_puck(flr(t.x), flr(t.y), PUCK_R) end
    end
    local best = dget(0)
    if tiny then
      banner(SW - 16, 18, 12)
      ctext("AIR HOCKEY", 5, 2)
      ctext("VS COMPUTER", 26)
      ctext("BEST " .. best, 36)
      if tick % 30 < 20 then ctext("Press Ⓐ to start", 50) end
      return
    end
    local c = SH // 2 - 22
    banner(294, 44, c)
    text_scaled("AIR HOCKEY", (SW - 3 * text_width("AIR HOCKEY")) // 2, c - 15, 3, 7)
    ctext("VS  COMPUTER", c + 30)
    ctext("BEST  " .. best, c + 44)
    if tick % 30 < 20 then ctext("Press Ⓐ to start", SH - 22) end
    return
  end

  if goal_flash_timer > 0 and goal_flash_timer % 2 == 0 then
    rectfill(FX, FY, FX + FW, FY + FH, 7)
  else
    draw_rink()
  end
  for i, t in ipairs(trail) do
    local alpha = i / #trail
    local r = flr(PUCK_R * alpha * 0.55)
    if alpha > 0.3 and r >= 2 then circfill(flr(t.x), flr(t.y), r, 7) end
  end
  draw_paddle(flr(px), flr(py), false)
  draw_paddle(flr(ax), flr(ay), true)
  draw_puck(flr(bx), flr(by), PUCK_R)
  draw_hud()

  local cy = FY + FH / 2
  if just_scored and scored_timer > 0 then
    banner(tiny and 56 or min(130, FW - 16), tiny and 16 or 30, cy)
    ctext(just_scored == "player" and "GOAL!" or "OH NO!", cy - 8, 2)
  end
  if state ~= "play" then
    local best = dget(0)
    banner(min(184, FW - 20), tiny and 46 or 66, cy)
    ctext(state == "win" and "YOU WIN!" or "CPU WINS!", cy - (tiny and 21 or 26), 2)
    local nb = state == "win" and pscore >= best
    ctext(pscore .. ":" .. ascore .. (nb and " NEW BEST" or " BEST " .. best), cy - (tiny and 3 or 2))
    ctext("Ⓐ play again", cy + (tiny and 9 or 14))
  end
end
