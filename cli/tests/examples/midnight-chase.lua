-- name: Midnight Chase
-- id: midnight-chase
-- Top-down city driving. Grab the cash drops, shake off the police.
-- Up/Down = gas/brake, Left/Right = steer. O (A) restarts after a bust.
-- how: Drive around the city
--   Police catch you: run over
-- controls: up/down=gas, brake left/right=steer A=restart after a bust

TILE, COLS, ROWS = 40, 24, 15
WORLD_W, WORLD_H = COLS * TILE, ROWS * TILE

function wall_at(x, y)
  local i, j = flr(x / TILE), flr(y / TILE)
  return i < 0 or j < 0 or i >= COLS or j >= ROWS or (i % 4 != 0 and j % 3 != 0)
end

-- a is in turns: 0 = right, 0.25 = up
corners = array(8, "f32")
for i, v in ipairs({8, 4, 8, -4, -8, -4, -8, 4}) do corners[i - 1] = v end
car = array(8, "f32")
function car_points(x, y, a)
  return xform(corners, 4, a, 1, x, y, car)
end
function hits_wall(x, y, a)
  local p = car_points(x, y, a)
  for i = 0, 6, 2 do
    if wall_at(p[i], p[i + 1]) then return true end
  end
  return false
end

function clear_line(x0, y0, x1, y1)
  for k = 0, 8 do
    if wall_at(x0 + (x1 - x0) * k / 8, y0 + (y1 - y0) * k / 8) then return false end
  end
  return true
end

function cop_goal(c)
  if clear_line(c.x, c.y, me.x, me.y) then return me.x, me.y end
  if abs(c.x - c.wx) + abs(c.y - c.wy) < 14 then
    local best_d = 1e9
    for step in all({{4, 0}, {-4, 0}, {0, 3}, {0, -3}}) do
      local x, y = (c.gi + step[1]) * TILE + 20, (c.gj + step[2]) * TILE + 20
      local d = abs(x - me.x) + abs(y - me.y) + rnd(80)
      if not wall_at(x, y) and d < best_d then best_d, c.wx, c.wy = d, x, y end
    end
    c.gi, c.gj = flr(c.wx / TILE), flr(c.wy / TILE)
  end
  return c.wx, c.wy
end

function crossing()
  return 4 * flr(rnd(6)) * TILE + 20, 3 * flr(rnd(5)) * TILE + 20
end
function spawn_cop()
  for try = 1, 20 do
    local x, y = crossing()
    if abs(x - me.x) + abs(y - me.y) > 300 or try == 20 then
      add(cops, {x = x, y = y, a = 0, top = 3.2 + 0.2 * #cops, gi = flr(x / TILE), gj = flr(y / TILE), wx = x, wy = y})
      return
    end
  end
end
function new_game()
  me = {x = 4 * TILE + 20, y = 3 * TILE + 20, a = 0, v = 0}
  cops = {}
  cash, busted, tick, over = 0, 0, 0, false
  drop = {}
  drop.x, drop.y = crossing()
  spawn_cop()
end
function _init()
  best = dget(0)
  new_game()
end
function _update()
  tick += 1
  if over then
    if btnp(4) then new_game() end
    return
  end
  if btn(2) then me.v += 0.3 end
  if btn(3) then me.v -= 0.4 end
  me.v = mid(-2, me.v * 0.97, 4.5)
  local steer = 0.025 * mid(-1, me.v / 2, 1)
  if btn(0) then me.a += steer end
  if btn(1) then me.a -= steer end
  local nx, ny = me.x + cos(me.a) * me.v, me.y + sin(me.a) * me.v
  if hits_wall(nx, ny, me.a) then
    if abs(me.v) > 2 then sfx("hit") end
    me.v = -me.v * 0.4
  else
    me.x, me.y = nx, ny
  end
  if abs(me.x - drop.x) < 16 and abs(me.y - drop.y) < 16 then
    cash += 1
    sfx("coin")
    drop.x, drop.y = crossing()
    if #cops < min(1 + flr(cash / 2), 4) then spawn_cop() sfx("laser") end
  end
  local close = false
  for c in all(cops) do
    local gx, gy = cop_goal(c)
    local want = atan2(gx - c.x, gy - c.y)
    c.a += mid(-0.1, (want - c.a + 0.5) % 1 - 0.5, 0.1)      -- Only the car body turns smoothly
    local cx, cy = c.x + cos(want) * c.top, c.y + sin(want) * c.top
    if not wall_at(cx, cy) then c.x, c.y = cx, cy end
    if abs(me.x - c.x) < 14 and abs(me.y - c.y) < 14 then close = true end
  end
  if close then busted += 1 else busted = max(0, busted - 1) end
  if busted > 25 then
    over = true
    sfx("explosion")
    if cash > best then best = cash dset(0, best) end
  end
end
function draw_car(c, hollow)
  poly(car_points(c.x, c.y, c.a), 7)
  circfill(c.x, c.y, 3, hollow and 0 or 7)
  line(c.x, c.y, c.x + cos(c.a) * 9, c.y + sin(c.a) * 9, 7)
end
function _draw()
  cls(0)
  camera(mid(0, me.x - SCREEN_W / 2, WORLD_W - SCREEN_W), mid(0, me.y - SCREEN_H / 2, WORLD_H - SCREEN_H))
  for b = 0, 5 do
    for r = 0, 4 do
      local x0, y0 = (4 * b + 1) * TILE + 3, (3 * r + 1) * TILE + 3
      rectfill(x0, y0, x0 + 3 * TILE - 7, y0 + 2 * TILE - 7, 5)
      rect(x0, y0, x0 + 3 * TILE - 7, y0 + 2 * TILE - 7, 7)
    end
  end
  rect(0, 0, WORLD_W - 1, WORLD_H - 1, 7)
  circfill(drop.x, drop.y, 7, 7)
  print("$", drop.x - 2, drop.y - 4, 0)
  draw_car(me, false)
  for c in all(cops) do draw_car(c, (tick \ 3) % 2 == 0) end
  camera()
  print("cash " .. cash .. "\nbest " .. best .. "\ncops " .. #cops, 4, 4, 7)
  rect(SCREEN_W - 64, 6, SCREEN_W - 6, 12, 7)
  rectfill(SCREEN_W - 64, 6, SCREEN_W - 64 + busted * 58 / 25, 12, 7)
  if over then gameover{name = "BUSTED!", score = cash, best = best} end
end
