-- name: Minesweeper
-- id: minesweeper
-- how: A number shows how many mines are next to the cell
--   Ⓑ flag: mark a mine
--   Opening a mine loses
--   The first move is always safe
--   Hold the d-pad at the end to see the field
--   Ⓐ on a number with enough flags: opens its neighbors
-- controls: dpad=cursor a=open b=flag
-- screen: min 128x64
-- hook: The first move is always safe, and the field opens in a wave from the first cell.

W, H = 16, 10
LEVELS = {
  {name = "Easy", mines = 16},
  {name = "Medium", mines = 28},
  {name = "Hard", mines = 40},
}
-- cell: bit 1 mine, 2 open, 4 flag, number of neighboring mines * 8
cell = array(W * H, "u8")
at = array(W * H, "i32")

function layout()
  SW, SH = width(), height()
  tiny = SH < 100
  local pw = tiny and 44 or 72
  local p1 = min((SW - 8) // W, (SH - 24) // H)
  local p2 = min((SW - pw - 8) // W, (SH - 4) // H)
  side = tiny or p2 > p1
  P = tiny and 10 or side and p2 or p1
  G = tiny and 1 or max(1, P // 5)
  B = P - G
  VW, VH = tiny and (SW - pw) // P or W, tiny and SH // P or H
  OX0 = side and (SW - pw - VW * P) // 2 or (SW - W * P) // 2
  OY0 = side and (SH - VH * P) // 2 or 20 + (SH - 20 - H * P) // 2
  PX = OX0 + VW * P + 4
  SMINE = sprite{"..#..", ".###.", "#####", ".###.", "..#.."}
  SFLAG = sprite{".##...", ".####.", ".##...", ".#....", ".#....", "###..."}   -- 128x64 draws the flag as a sprite, because trifill loads a 12 KB part of the engine.
end

function scroll()
  vx = mid(0, mid(cx - VW + 1, vx, cx), W - VW)
  vy = mid(0, mid(cy - VH + 1, vy, cy), H - VH)
  OX, OY = OX0 - vx * P, OY0 - vy * P
end

-- No sound on 128x64: the sound (25 KB) and transition (15 KB) code of the engine does not fit in Lua memory.
function snd(n) if not tiny then sfx(n) end end

function ctext(s, y, c, sc)
  if sc then text_scaled(s, (SW - sc * text_width(s)) // 2, y, sc, c) else print(s, SW // 2, y, c, "center") end
end

function nb(i, f)
  local x, y = i % W, i // W
  for yy = max(0, y - 1), min(H - 1, y + 1) do
    for xx = max(0, x - 1), min(W - 1, x + 1) do
      if xx ~= x or yy ~= y then f(yy * W + xx) end
    end
  end
end
function bit(i, b) return cell[i] & b ~= 0 end
function tsec(f) return flr(f / 30) .. " s" end
function rec_text(l) return best[l] > 0 and best[l] .. " s" or "none" end

function draw_mine(x, y, r)
  circfill(x, y, r, 7)
  local d = flr(r * 0.7)
  line(x, y - r - 2, x, y + r + 2, 7)
  line(x - r - 2, y, x + r + 2, y, 7)
  line(x - d - 2, y - d - 2, x + d + 2, y + d + 2, 7)
  line(x + d + 2, y - d - 2, x - d - 2, y + d + 2, 7)
  circfill(x - 2, y - 2, 1, 0)
  line(x + 2, y - r, x + 5, y - r - 3, 7)
  if flr(tt / 4) % 2 == 0 then
    pset(x + 6, y - r - 4, 7)
    pset(x + 7, y - r - 6, 7)
  end
end

function draw_flag(x0, y0)
  local function s(v) return flr(v * B / 16) end
  rectfill(x0 + s(4), y0 + s(13), x0 + s(11), y0 + s(14), 7)
  line(x0 + s(6), y0 + s(2), x0 + s(6), y0 + s(13), 7)
  trifill(x0 + s(7), y0 + s(2), x0 + s(13), y0 + s(5), x0 + s(7), y0 + s(8), 7)
end

function _init()
  layout()
  -- 128x64 has little Lua memory. A collection after 30 % growth keeps the memory peak under the limit.
  if tiny then collectgarbage("incremental", 130) end
  level = 2
  best = {}
  for i = 1, 3 do best[i] = dget(i) end
  tt = 0
  fall = {}
  for i = 1, 4 do add(fall, {x = SW * ({30, 75, 325, 370})[i] // 400, y = 0, s = 0.6 + i * 0.25}) end
  new_game()
  state = "title"
end

function new_game()
  cell:fill(0)
  started, won, newbest, state = false, false, false, "play"
  cx, cy, flags, opened, tm, wait, boom, vx, vy = 8, 5, 0, 0, 0, 0, -1, 0, 0
  scroll()
end

function place_mines(sx, sy)
  local left = LEVELS[level].mines
  local mine, count = array(W * H, "u8"), array(W * H, "u8")
  while left > 0 do
    local x, y = flr(rnd(W)), flr(rnd(H))
    local i = y * W + x
    if mine[i] == 0 and not (abs(x - sx) <= 1 and abs(y - sy) <= 1) then
      mine[i] = 1
      left -= 1
    end
  end
  -- Add to the cells instead of overwriting them, to keep flags set before the first reveal.
  cell:add(mine)
  cell:add(count:neighbors(mine, W), 8)
end

function reveal(x, y)
  local stack = {y * W + x}
  while #stack > 0 do
    local i = stack[#stack]
    stack[#stack] = nil
    if cell[i] & 6 == 0 then
      local px, py = i % W, i // W
      cell[i] += 2
      at[i] = tt + max(abs(px - x), abs(py - y)) * 2
      opened += 1
      if cell[i] < 8 and not bit(i, 1) then
        nb(i, function(j) if cell[j] & 7 == 0 then add(stack, j) end end)
      end
    end
  end
end


function act_open(x, y)
  local i = y * W + x
  if bit(i, 4) then return end
  local n = cell[i] // 8
  if bit(i, 2) then
    local f = 0
    nb(i, function(j) if bit(j, 4) then f += 1 end end)
    if n > 0 and f == n then
      nb(i, function(j) if cell[j] & 6 == 0 and state == "play" then act_open(j % W, j // W) end end)
    end
    return
  end
  if not started then
    place_mines(x, y)
    started = true
  end
  local lost = bit(i, 1)
  if not lost then
    reveal(x, y)
    snd("click")
  end
  if lost or opened >= W * H - LEVELS[level].mines then
    state, won, wait = "end", not lost, 0
    if lost then
      boom = i
      for j = 0, W * H - 1 do
        if bit(j, 1) and not bit(j, 2) then cell[j] += 2 end
      end
      local px, py = OX + x * P + B // 2, OY + y * P + B // 2
      shake(tiny and 2 or 6, 14)
      freeze(4)
      flash(3, true)
      emit("explosion", px, py, 30)
      emit("debris", px, py, 25)
      snd("explode")
    else
      local s = max(1, flr(tm / 30))
      newbest = best[level] == 0 or s < best[level]
      if newbest then
        best[level] = s
        dset(level, s)
      end
      emit("confetti", SW / 2, SH / 2, 60)
      if not tiny then jingle("win") end
    end
  end
end

function _update()
  tt += 1
  if state == "title" then
    for f in all(fall) do
      f.y += f.s
      if f.y > SH * 200 // 240 then f.y = -10 end
    end
    local l = mid(1, level + (btnp(1) and 1 or 0) - (btnp(0) and 1 or 0), 3)
    if l ~= level then
      level = l
      snd("select")
    end
    if btnp(4) and not transitioning() then
      if tiny then new_game() else transition("iris", 16, new_game) end
    end
    return
  end
  if state == "play" then
    cx = mid(0, cx + (btnp(1) and 1 or 0) - (btnp(0) and 1 or 0), W - 1)
    cy = mid(0, cy + (btnp(3) and 1 or 0) - (btnp(2) and 1 or 0), H - 1)
    scroll()
    if started then tm += 1 end
    local i = cy * W + cx
    if btnp(5) and not bit(i, 2) then
      local d = bit(i, 4) and -1 or 1
      cell[i] += 4 * d
      flags += d
      snd("select")
    end
    if btnp(4) then act_open(cx, cy) end
  elseif state == "end" then
    wait += 1
    if wait == 20 and not won and not tiny then jingle("lose") end
    if wait > 15 and btnp(4) then new_game() end
    if wait > 15 and btnp(5) then state = "title" end
  end
end

function draw_title()
  if tiny then
    ctext("MINES", 1, 7, 2)
    textbox("◄ " .. LEVELS[level].name .. " ►\nmines " .. LEVELS[level].mines .. "\nBest: " .. rec_text(level), 0, 22, SW, "center", 7)
    if flr(tt / 20) % 2 == 0 then ctext("A: play", 53, 7) end
    return
  end
  local Y = split(SH >= 200 and "14,84,92,112,128,146,166,200,222,60" or "3,43,49,64,78,92,107,131,149,20", ",")
  local function y(i) return Y[i] * (SH >= 200 and SH / 240 or 1) // 1 end
  local function t(s, yy)
    local w = text_width(s)
    rectfill((SW - w) // 2 - 2, yy - 1, (SW + w) // 2 + 1, yy + 9, 0)
    ctext(s, yy, 7)
  end
  local sc = SH >= 200 and 5 or 3
  for f in all(fall) do draw_mine(f.x, flr(f.y) + y(10), 5) end
  rectfill(0, y(1), SW - 1, y(2), 7)
  ctext("MINESWEEPER", (y(1) + y(2) - 10 * sc) // 2 + 1, 0, sc)
  t("◄ " .. LEVELS[level].name .. " ►", y(4))
  t("mines " .. LEVELS[level].mines, y(5))
  t("Best: " .. rec_text(level), y(6))
  local n = (SW - 40) // 19
  local x1, s = (SW - n * 19) // 2, y(7)
  rectfill(x1 - 2, s - 2, x1 + n * 19 - 2, s + 17, 0)
  for i = 0, n - 1 do
    local x = x1 + i * 19
    rect(x, s, x + 15, s + 15, 7)
    rect(x + 2, s + 2, x + 13, s + 13, 7)
    if (i * 7 + flr(tt / 12)) % 5 == 0 then rectfill(x + 4, s + 4, x + 11, s + 11, 7) end
  end
  if flr(tt / 20) % 2 == 0 then t("A: play", y(8)) end
end

function draw_board()
  clip(OX0 - G, OY0 - G, VW * P + 2 * G, VH * P + 2 * G)
  for y = vy, min(H - 1, vy + VH) do
    for x = vx, min(W - 1, vx + VW) do
      local i = y * W + x
      local v = cell[i]
      local x0, y0 = OX + x * P, OY + y * P
      local x1, y1 = x0 + B - 1, y0 + B - 1
      local mx, my = x0 + B // 2, y0 + B // 2
      rect(x0, y0, x1, y1, 7)
      if v & 2 ~= 0 and tt >= at[i] then
        local n = v // 8
        if i == boom then
          rectfill(x0, y0, x1, y1, wait < 8 and flr(wait / 2) % 2 == 0 and 7 or 0)
          rect(x0, y0, x1, y1, 7)
        end
        if v & 1 ~= 0 then
          if tiny then spr(SMINE, x0 + 2, y0 + 2) else draw_mine(mx, my, max(4, B // 4)) end
        elseif n > 0 and x < vx + VW and y < vy + VH then
          print(n, x0 + B // 2 + 1, y0 + (B - 9) // 2, 7, "center")
        end
      elseif state == "end" and v & 5 == 4 then
        local k = B // 5
        line(x0 + k, y0 + k, x1 - k, y1 - k, 7)
        line(x1 - k, y0 + k, x0 + k, y1 - k, 7)
      elseif v & 4 ~= 0 then
        if tiny then spr(SFLAG, x0 + 2, y0 + 1) else draw_flag(x0, y0) end
      elseif tiny then
        rectfill(x0, y0, x1, y1, 7)
      else
        rect(x0 + 2, y0 + 2, x1 - 2, y1 - 2, 7)
      end
    end
  end
  if state == "play" then
    local x0, y0, g = OX + cx * P, OY + cy * P, G - 1
    if tiny then
      drawmode("xor"); rectfill(x0, y0, x0 + B - 1, y0 + B - 1, 7); drawmode()
      rect(x0 - 1, y0 - 1, x0 + B, y0 + B, 7)
    else
      for k = -g - 1, -g do rect(x0 + k, y0 + k, x0 + B - 1 - k, y0 + B - 1 - k, 7) end
    end
  end
  clip()
end

function draw_hud()
  local left = LEVELS[level].mines - flags
  if tiny then
    spr(SMINE, PX, 3)
    print(left, PX + 7, 1, 7)
    print(tsec(tm), PX, 13, 7)
    rect(PX, 26, PX + W + 1, 27 + H, 7)
    rectfill(PX + 1 + vx, 27 + vy, PX + vx + VW, 26 + vy + VH, 7)
    if state == "end" then print(won and "WIN" or "BOOM", PX, 44, 7) end
  elseif side then
    print(LEVELS[level].name .. "\n\nMines " .. left .. "\n\nTime\n" .. tsec(tm), PX, OY0, 7)
  else
    local y = (OY0 - 12) // 2
    print("Mines " .. left, OX0, y, 7)
    ctext(LEVELS[level].name, y, 7)
    print("Time " .. tsec(tm), OX0 + W * P - G, y, 7, "right")
  end
end

function draw_panel()
  local lh = tiny and 10 or 14
  local hs = tiny and 1 or 2
  local ph = 10 * hs + 4 * lh + (tiny and 2 or 26)
  local pw = tiny and SW or 240
  local x0, y0 = (SW - pw) // 2, (SH - ph) // 2
  rectfill(x0, y0, x0 + pw - 1, y0 + ph - 1, 0)
  if not tiny then
    rect(x0, y0, x0 + pw - 1, y0 + ph - 1, 7)
    rect(x0 + 2, y0 + 2, x0 + pw - 3, y0 + ph - 3, 7)
    y0 += 12
  end
  ctext(won and "YOU WIN!" or "BOOM!", y0, 7, hs)
  y0 += 10 * hs + (tiny and 1 or 8)
  ctext("Score: " .. opened, y0, 7)
  ctext("Time: " .. tsec(tm), y0 + lh, 7)
  ctext(won and newbest and "NEW BEST!" or "Best: " .. rec_text(level), y0 + 2 * lh, 7)
  ctext("A: again  B: menu", y0 + 3 * lh + (tiny and 1 or 6), 7)
end

function _draw()
  cls(0)
  if state == "title" then
    draw_title()
    return
  end
  draw_board()
  local panel = state == "end" and wait > (tiny and 60 or 14) and btn() & 15 == 0
  if not panel then draw_hud() end
  if panel then
    draw_panel()
  end
end
