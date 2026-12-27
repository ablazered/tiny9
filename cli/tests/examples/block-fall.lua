-- name: Block Fall
-- id: block-fall
-- Falling-blocks puzzle. Left/Right = move, Up or O (A) = rotate, Down = soft drop, X (B) = hard drop.
-- Fill a row to clear it. O restarts after game over.
-- how: Faster fall as you clear rows
--   Stack reaches top: game over
-- controls: left/right=move up=rotate down=soft drop A=rotate B=hard drop

BW, BH, CELL = 10, 20, 11
OX, OY = 145, 10

-- Cells of each piece relative to its pivot, in the order I O T S Z J L. The O piece (2) does not rotate.
SHAPES = {
  {{-1, 0}, {0, 0}, {1, 0}, {2, 0}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
  {{-1, 0}, {0, 0}, {1, 0}, {0, 1}}, {{0, 0}, {1, 0}, {-1, 1}, {0, 1}},
  {{-1, 0}, {0, 0}, {0, 1}, {1, 1}}, {{-1, 0}, {0, 0}, {1, 0}, {-1, 1}},
  {{-1, 0}, {0, 0}, {1, 0}, {1, 1}},
}
FILL = {7, 6, 9, 13, 4, 2, 11}
POINTS = {100, 300, 500, 800}

function make_piece(kind)
  local cells = {}
  for c in all(SHAPES[kind]) do add(cells, {c[1], c[2]}) end
  return {kind = kind, cells = cells, x = 4, y = 0}
end
function fits(cells, px, py)
  for c in all(cells) do
    local x, y = px + c[1], py + c[2]
    if x < 0 or x >= BW or y >= BH then return false end
    if y >= 0 and grid[y][x] != 0 then return false end
  end
  return true
end
function spawn()
  cur = make_piece(nxt)
  nxt = 1 + flr(rnd(7))
  if not fits(cur.cells, cur.x, cur.y) then
    over = true
    sfx("death")
    if score > best then best = score dset(0, best) end
  end
end
function _init()
  best = dget(0)
  grid = {}
  for y = 0, BH - 1 do
    grid[y] = {}
    for x = 0, BW - 1 do grid[y][x] = 0 end
  end
  score, lines, level, timer, over, full, flash = 0, 0, 1, 0, false, {}, 0
  nxt = 1 + flr(rnd(7))
  spawn()
end
function lock()
  for c in all(cur.cells) do
    local y = cur.y + c[2]
    if y >= 0 then grid[y][cur.x + c[1]] = cur.kind end
  end
  sfx("blip")
  full = {}
  for y = 0, BH - 1 do
    local n = 0
    for x = 0, BW - 1 do if grid[y][x] != 0 then n += 1 end end
    if n == BW then add(full, y) end
  end
  if #full > 0 then flash = 8 sfx("coin") else spawn() end
end
function clear_rows()
  for y in all(full) do
    for yy = y, 1, -1 do grid[yy] = grid[yy - 1] end
    grid[0] = {}
    for x = 0, BW - 1 do grid[0][x] = 0 end
  end
  score += POINTS[#full] * level
  lines += #full
  level = 1 + lines \ 8
  full = {}
  spawn()
end
function try_move(dx, dy)
  local ok = fits(cur.cells, cur.x + dx, cur.y + dy)
  if ok then cur.x += dx cur.y += dy end
  return ok
end
function rotate()
  if cur.kind == 2 then return end
  local r = {}
  for c in all(cur.cells) do add(r, {-c[2], c[1]}) end
  for kick in all({0, -1, 1, -2, 2}) do
    if fits(r, cur.x + kick, cur.y) then
      cur.cells, cur.x = r, cur.x + kick
      sfx("select")
      return
    end
  end
end
function _update()
  if over then
    if btnp(4) then _init() end
    return
  end
  if flash > 0 then
    flash -= 1
    if flash == 0 then clear_rows() end
    return
  end
  if btnp(0) then try_move(-1, 0) end
  if btnp(1) then try_move(1, 0) end
  if btnp(2) or btnp(4) then rotate() end
  if btnp(5) then
    while try_move(0, 1) do score += 2 end
    lock()
    return
  end
  timer += 1
  if timer >= max(3, 26 - level * 3) or (btn(3) and timer >= 2) then
    timer = 0
    if not try_move(0, 1) then lock() end
  end
end
function cell(x, y, kind)
  local px, py = OX + x * CELL, OY + y * CELL
  rectfill(px, py, px + CELL - 2, py + CELL - 2, FILL[kind])
  rect(px, py, px + CELL - 2, py + CELL - 2, 7)
end
function _draw()
  cls(0)
  rect(OX - 3, OY - 3, OX + BW * CELL + 1, OY + BH * CELL + 1, 7)
  for y = 0, BH - 1 do
    for x = 0, BW - 1 do
      if grid[y][x] != 0 then cell(x, y, grid[y][x]) end
    end
  end
  for y in all(full) do
    if flash % 2 == 0 then rectfill(OX, OY + y * CELL, OX + BW * CELL - 2, OY + y * CELL + CELL - 2, 0) end
  end
  if not over then for c in all(cur.cells) do cell(cur.x + c[1], cur.y + c[2], cur.kind) end end
  print("NEXT", 285, 14, 7)
  for c in all(SHAPES[nxt]) do
    rectfill(290 + c[1] * 10, 40 + c[2] * 10, 298 + c[1] * 10, 48 + c[2] * 10, FILL[nxt])
  end
  print("score " .. score .. "\nlines " .. lines .. "\nlevel " .. level .. "\nbest  " .. best, 285, 90, 7)
  print("left/right move\nO or up rotate\ndown soft drop\nX hard drop", 10, 20, 7)
  if over then gameover{score = score, best = best} end
end
