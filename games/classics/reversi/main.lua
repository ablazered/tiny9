-- name: Reversi
-- id: reversi
-- how: Place discs to flip opponent's
--   Flipped discs change to your color
--   Most discs when board full wins
-- controls: dpad=move cursor A=place disc B=pass
-- screen: min 128x64
-- hook: A single move can flip a cascade of discs at once
-- design: corners dominate, greedy+corner AI, flip animation drama

N = 8
DIRS = {-1, -1, 0, -1, 1, -1, -1, 0, 1, 0, -1, 1, 0, 1, 1, 1}
board = array(64, "u8")   -- 0 empty, 1 you (black), 2 CPU (white). Cell (x, y) is at index y * 8 + x.
can = array(64, "u8")     -- Number of discs that your move on each cell flips.
turning = array(64, "u8")
state, best_p = "title", 0

function layout()
  SW, SH = width(), height()
  tiny = SH < 100
  C = min((SH - (tiny and 0 or 16)) // N, (SW - (tiny and 60 or 130)) // N)
  BW = N * C
  BX, BY = tiny and 0 or 10, (SH - BW) // 2
  SX = BX + BW + (tiny and 3 or 10)
  SPW = SW - SX - (tiny and 1 or 6)
  F = BW / 208
  RH = flr(62 * F)
  R = tiny and 2 or C // 2 - 3
end

-- The 128x64 board has no sound or transitions: these engine parts do not fit into its Lua memory.
function snd(n) if not tiny then sfx(n) end end
function fade(k, f) if tiny then f() else transition(k, 20, f) end end

function get(x, y) return (x < 0 or x >= N or y < 0 or y >= N) and 3 or board[y * N + x] end

function flips(x, y, who, out)
  if get(x, y) ~= 0 then return 0 end
  local n = 0
  for d = 1, 15, 2 do
    local dx, dy, k = DIRS[d], DIRS[d + 1], 1
    while get(x + k * dx, y + k * dy) == 3 - who do k += 1 end
    if k > 1 and get(x + k * dx, y + k * dy) == who then
      n += k - 1
      if out then
        for j = 1, k - 1 do add(out, (y + j * dy) * N + x + j * dx) end
      end
    end
  end
  return n
end

-- With out: stores the flips of each cell for who, returns the legal move count. Without out: returns 1 if a legal move exists, else 0.
function moves(who, out)
  local n = 0
  for i = 0, 63 do
    local k = flips(i % N, i // N, who)
    if out then out[i] = k elseif k > 0 then return 1 end
    if k > 0 then n += 1 end
  end
  return n
end

function ai_pick()
  local bs, bm = -9999, {}
  for i = 0, 63 do
    local x, y = i % N, i // N
    local sc = flips(x, y, 2)
    if sc > 0 then
      local ex, ey = x == 0 or x == N - 1, y == 0 or y == N - 1
      if ex and ey then sc += 100
      elseif (x <= 1 or x >= N - 2) and (y <= 1 or y >= N - 2) and get(x <= 1 and 0 or N - 1, y <= 1 and 0 or N - 1) == 0 then sc -= 30 end
      if sc > bs then bs, bm = sc, {i}
      elseif sc == bs then add(bm, i) end
    end
  end
  return rnd(bm)
end

function start_game()
  board:fill(0)
  board[27], board[36], board[28], board[35] = 2, 2, 1, 1
  cur_x, cur_y, turn, state = 3, 3, 1, "play"
  score_p, score_c, ai_timer, flip_list, flip_timer, flip_who, msg_timer, over_blink = 2, 2, 0, {}, 0, 0, 0, 0
  moves(1, can)
end

function _init()
  layout()
  best_p = dget(0)
  blink_t = 0
  start_game()
  state = "title"
  local s = not tiny and data("music.grid")
  if s then music(s:sub(1, #s), true) end
end

function cell_center(x, y) return BX + x * C + C // 2, BY + y * C + C // 2 end

function draw_disc(cx, cy, col, r)
  circfill(cx, cy, r, 7)
  if col == 1 then
    if r >= 5 then circfill(cx - flr(r * 0.32), cy - flr(r * 0.32), flr(r * 0.22), 0) end
  else
    if r >= 6 then
      circfill(cx, cy, r - 2, 0)
      circ(cx, cy, r - 4, 7)
    else
      circfill(cx, cy, r - 1, 0)
      circ(cx, cy, r, 7)
    end
  end
end

function end_turn()
  flip_list = {}
  turning:fill(0)
  score_p, score_c = board:count(1), board:count(2)
  local pm, cm = moves(1, can), moves(2)
  if pm == 0 and cm == 0 then
    state, over_blink = "over", 0
    freeze(4)
    if not tiny then jingle(score_p > score_c and "win" or "lose") end
    if score_p > best_p then
      best_p = score_p
      dset(0, best_p)
    end
    return
  end
  if turn == 1 then
    turn, ai_timer = 2, 26
    if cm == 0 then turn, msg_timer, passer = 1, 36, "CPU" end
  else
    turn = 1
    if pm == 0 then turn, msg_timer, ai_timer, passer = 2, 36, 26, "YOU" end
  end
end

function do_place(x, y, who, fl)
  board[y * N + x] = who
  flip_list, flip_timer, flip_who = fl, 12, who
  for p in all(fl) do turning[p] = 1 end
  snd("coin")
  local n = #fl
  if n >= 6 then
    shake(tiny and 2 or 5, 12)
    flash(4)
    snd("powerup")
  elseif n >= 3 then
    shake(tiny and 1 or 2, 7)
    snd("hit")
  end
  local px, py = cell_center(x, y)
  if n > 0 then
    if not tiny then popup("+" .. n, SX + SPW - 40, BY + (who - 1) * RH + RH // 2, 36, 1.0) end
    emit("sparks", px, py, min(n * (tiny and 1 or 3), 18))
  end
end

function _update()
  blink_t += 1
  if state == "title" then
    if btnp(4) then fade("iris", start_game) end
    return
  end
  if state == "over" then
    over_blink += 1
    if over_blink > 50 and btnp(4) then fade("fade", start_game) end
    return
  end
  if flip_timer > 0 then
    flip_timer -= 1
    if flip_timer == 0 then
      for p in all(flip_list) do
        board[p] = flip_who
        local fx, fy = cell_center(p % N, p // N)
        emit("sparks", fx, fy, tiny and 1 or 4)
      end
      end_turn()
    end
    return
  end
  if msg_timer > 0 then
    msg_timer -= 1
    return
  end
  if turn == 2 then
    ai_timer -= 1
    if ai_timer <= 0 then
      local i = ai_pick()
      if i then
        local fl = {}
        flips(i % N, i // N, 2, fl)
        do_place(i % N, i // N, 2, fl)
      end
    end
    return
  end
  cur_x = mid(0, cur_x + (btnp(1) and 1 or 0) - (btnp(0) and 1 or 0), N - 1)
  cur_y = mid(0, cur_y + (btnp(3) and 1 or 0) - (btnp(2) and 1 or 0), N - 1)
  if btnp(4) then
    local fl = {}
    if flips(cur_x, cur_y, 1, fl) > 0 then
      do_place(cur_x, cur_y, 1, fl)
    else
      snd("hit")
      shake(1, 4)
    end
  end
  if btnp(5) and moves(1) == 0 then turn, ai_timer = 2, 26 end
end

function draw_flip(x, y, v, ph)
  local cx, cy = cell_center(x, y)
  local rx = max(1, flr(R * (ph < 0.5 and 1 - ph * 2 or (ph - 0.5) * 2)))
  ovalfill(cx - rx, cy - R, cx + rx, cy + R, 7)
  local white = (ph < 0.5) == (v == 2)
  if white and rx > 2 then ovalfill(cx - max(1, rx - 2), cy - R + 2, cx + max(1, rx - 2), cy + R - 2, 0) end
  if not white and rx > 3 and R >= 5 then circfill(cx - flr(rx * 0.3), cy - flr(R * 0.3), flr(R * 0.18), 0) end
end

function ctext(s, y, c, f)
  font(f or 0)
  print(s, SW // 2, y, c, "center")
  font(0)
end

function boxtext(s, y, inv)
  local w = text_width(s)
  rectfill((SW - w) // 2 - 8, y - (tiny and 1 or 4), (SW + w) // 2 + 7, y + (tiny and 10 or 12), inv and 7 or 0)
  ctext(s, y, inv and 0 or 7)
end

function draw_title()
  local t2, k = blink_t * 0.025, tiny and 0.4 or min(SW / 400, SH / 240)
  for d in all{{30, 50, 14, 2, 0}, {370, 45, 12, 1, 1.1}, {60, 195, 16, 1, 0.5}, {340, 190, 13, 2, 1.7},
               {195, 215, 11, 1, 0.9}, {115, 170, 10, 2, 2.1}, {280, 170, 10, 1, 1.4}} do
    draw_disc(d[1] * SW // 400, d[2] * SH // 240 + flr(sin(t2 + d[5]) * 8 * k), d[4], max(2, flr(d[3] * k)))
  end
  local b1, b2 = SH * 12 // 100, SH * 40 // 100
  if tiny then b1, b2 = 2, 22 end
  rectfill(0, b1, SW - 1, b2, 7)
  ctext("REVERSI", (b1 + b2) // 2 - (tiny and 7 or 14), 0, 2)
  if tiny then boxtext("OTHELLO", 25) else ctext("OTHELLO", (b1 + b2) // 2 + 8, 0) end
  local py, prompt = b2 + 8, SH - (tiny and 12 or 24)
  local pc = min(26, (prompt - 32 - py) // 4)
  if pc >= 8 then
    local bx = (SW - 4 * pc) // 2
    rectfill(bx - 3, py - 3, bx + 4 * pc + 2, py + 4 * pc + 2, 7)
    rectfill(bx, py, bx + 4 * pc - 1, py + 4 * pc - 1, 0)
    for i = 0, 4 do
      line(bx + i * pc, py, bx + i * pc, py + 4 * pc, 7)
      line(bx, py + i * pc, bx + 4 * pc, py + i * pc, 7)
    end
    for d in all{{1, 1, 2}, {2, 2, 2}, {1, 2, 1}, {2, 1, 1}} do
      draw_disc(bx + d[1] * pc + pc // 2, py + d[2] * pc + pc // 2, d[3], max(2, pc // 2 - 3))
    end
    local sx, sy = bx + 4 * pc + 40, py + 2 * pc
    local srx = max(1, flr(10 * abs(sin((blink_t % 60) / 60))))
    ovalfill(sx - srx, sy - 10, sx + srx, sy + 10, 7)
    if blink_t % 60 >= 30 and srx > 2 then ovalfill(sx - max(1, srx - 2), sy - 8, sx + max(1, srx - 2), sy + 8, 0) end
    if blink_t % 60 < 30 and srx > 2 then circfill(sx - flr(srx * 0.3), sy - 3, 2, 0) end
  end
  boxtext("BEST: " .. best_p, prompt - (tiny and 13 or 20))
  if blink_t % 30 < 20 then boxtext("Ⓐ START", prompt, true) end
end

function draw_board()
  local fw = C >= 16 and 3 or 1
  rectfill(BX - fw, BY - fw, BX + BW + fw - 1, BY + BW + fw - 1, 7)
  rectfill(BX, BY, BX + BW - 1, BY + BW - 1, 0)
  for i = 0, N do
    line(BX + i * C, BY, BX + i * C, BY + BW, 7)
    line(BX, BY + i * C, BX + BW, BY + i * C, 7)
  end
  for d in all{2, 6} do
    for e in all{2, 6} do circfill(BX + d * C, BY + e * C, C >= 16 and 2 or 1, 7) end
  end
  local mine = turn == 1 and flip_timer == 0 and msg_timer == 0 and state == "play"
  local pulse = R >= 5 and flr(sin(blink_t * 0.1) * 1.5) or 0
  local ph = flip_timer > 0 and 1 - flip_timer / 12 or 0
  for i = 0, 63 do
    local x, y, v = i % N, i // N, board[i]
    local cx, cy = cell_center(x, y)
    if v == 0 then
      if mine and can[i] > 0 then
        if tiny then rectfill(cx - 1, cy - 1, cx + 1, cy + 1, 7) else
          circ(cx, cy, flr(R * 0.8) + pulse, 7)
          circ(cx, cy, flr(R * 0.4) + pulse, 7)
        end
      end
    elseif turning[i] > 0 then
      draw_flip(x, y, v, ph)
    else
      draw_disc(cx, cy, v, R)
    end
  end
  if mine then
    local x0, y0 = BX + cur_x * C, BY + cur_y * C
    if tiny then
      if blink_t % 16 < 11 then
        drawmode("xor")
        rectfill(x0 + 1, y0 + 1, x0 + C - 1, y0 + C - 1, 7)
        drawmode()
      end
    else
      local a, t = C * 7 // 26, 2
      for c in all{{0, 0, 1, 1}, {C, 0, -1, 1}, {0, C, 1, -1}, {C, C, -1, -1}} do
        local x, y = x0 + c[1], y0 + c[2]
        rectfill(x, y, x + a * c[3], y + t * c[4], 7)
        rectfill(x, y, x + t * c[3], y + a * c[4], 7)
      end
    end
  end
end

function draw_side()
  local SX2 = SX + SPW
  rectfill(SX, BY, SX2, BY + BW, 0)
  rect(SX, BY, SX2, BY + BW, 7)
  for k = 0, 1 do
    local who, y = k + 1, BY + k * RH
    local sc, go = k == 0 and score_p or score_c, turn == who and flip_timer == 0 and (k == 1 or msg_timer == 0)
    if tiny then
      print(k == 0 and "YOU" or "CPU", SX + 3, y + 3, 7)
      draw_disc(SX + 25, y + 7, who, 3)
      print(sc, SX + 31, y + 3, 7)
      if go and blink_t % 14 < 9 then circfill(SX2 - 5, y + 7, 2, 7) end
    else
      local r = flr(11 * F)
      local dy = y + 16 + r
      print(k == 0 and "YOU" or "CPU", SX + 6, y + 4, 7)
      draw_disc(SX + 5 + r, dy, who, r)
      font(1)
      print(sc, SX + 12 + 2 * r, dy - 6, 7)
      font(0)
      if go and blink_t % 14 < 9 then circfill(SX2 - 10, dy, 5, 7) end
    end
    line(SX, y + RH, SX2, y + RH, 7)
  end
  local by, bh, bw = BY + 2 * RH + (tiny and 3 or 8), BW - 2 * RH - (tiny and 5 or 20), SPW - 8
  local tw = score_p + score_c
  local bk = flr(bw * score_p / tw)
  rectfill(SX + 4, by, SX + 4 + bk, by + bh, 7)
  if bk < bw then rect(SX + 4 + bk, by, SX + 4 + bw, by + bh, 7) end
  if msg_timer > 0 then
    local s, my = passer .. ": PASS", by + bh // 2 - 6
    rectfill(SX + 1, my, SX2 - 1, my + 11, 7)
    print(s, SX + SPW // 2 + 1, my + 2, 0, "center")
  end
  if not tiny then
    print(score_p, SX + 4, by + bh + 2, 7)
    print(score_c, SX2 - 4, by + bh + 2, 7, "right")
    if turn == 2 and flip_timer == 0 and ai_timer > 0 and msg_timer == 0 then
      for i = 1, flr(blink_t / 7) % 4 do circfill(SX + 4 + (i - 1) * 14, BY + RH + flr(54 * F), 4, 7) end
    end
  end
end

function draw_over()
  cls(0)
  local result = score_p > score_c and "YOU WIN!" or score_c > score_p and "CPU WINS" or " DRAW!  "
  font(2)
  local oy, rw, mx = tiny and 4 or SH // 2 - 54, text_width(result), SW // 2
  rectfill((SW - rw) / 2 - 16, oy - (tiny and 4 or 12), (SW + rw) / 2 + 16, oy + (tiny and 20 or 36), 7)
  rectfill((SW - rw) / 2 - 10, oy - (tiny and 2 or 6), (SW + rw) / 2 + 10, oy + (tiny and 18 or 30), 0)
  ctext(result, oy, 7, 2)
  local sy, dr = oy + (tiny and 24 or 44), tiny and 3 or 10
  rectfill(mx - (tiny and 40 or 76), sy - 2, mx + (tiny and 40 or 76), sy + (tiny and 12 or 26), 0)
  local cy = sy + (tiny and 5 or 12)
  draw_disc(mx - (tiny and 30 or 56), cy, 1, dr)
  print(score_p, mx - (tiny and 24 or 40), cy - 4, 7)
  print("vs", mx - 6, cy - 4, 7)
  draw_disc(mx + (tiny and 18 or 32), cy, 2, dr)
  print(score_c, mx + (tiny and 24 or 46), cy - 4, 7)
  local ly = sy + (tiny and 15 or 34)
  if best_p > 0 and not tiny then boxtext("BEST: " .. best_p, ly) end
  if over_blink > 50 and over_blink % 30 < 20 then boxtext("Ⓐ play again", ly + (tiny and 4 or 22), true) end
end

function _draw()
  cls(0)
  if state == "title" then
    draw_title()
    return
  end
  draw_board()
  draw_side()
  if state == "over" then draw_over() end
end
