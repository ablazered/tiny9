-- name: Noughts and Crosses
-- id: noughts
-- D-pad moves the cursor one cell. A places your mark. After a win or a draw, A starts again.
-- Two players take turns on one pad. Three in a row wins.
-- how: Two players take turns
--   After a game: Ⓐ restarts
-- controls: dpad=move the cursor A=place your mark

local CELL = 60
local OX, OY = (SCREEN_W - 3 * CELL) / 2, (SCREEN_H - 3 * CELL) / 2
local WINS = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {1, 4, 7}, {2, 5, 8}, {3, 6, 9}, {1, 5, 9}, {3, 5, 7}}

-- Board cells: 0 is empty, 1 is X, 2 is O.
function _init()
  board = {0, 0, 0, 0, 0, 0, 0, 0, 0}
  cx, cy = 2, 2
  turn, winner, moves = 1, 0, 0
end

local function cell(x, y) return (y - 1) * 3 + x end

local function winner_of_board()
  for _, w in ipairs(WINS) do
    local a = board[w[1]]
    if a ~= 0 and a == board[w[2]] and a == board[w[3]] then return a end
  end
  return 0
end

function _update()
  if winner ~= 0 or moves == 9 then
    if btnp(4) then _init() end
    return
  end
  if btnp(0) then cx = max(1, cx - 1) end
  if btnp(1) then cx = min(3, cx + 1) end
  if btnp(2) then cy = max(1, cy - 1) end
  if btnp(3) then cy = min(3, cy + 1) end
  if btnp(4) then
    local i = cell(cx, cy)
    if board[i] == 0 then
      board[i] = turn
      moves += 1
      winner = winner_of_board()
      turn = 3 - turn
    end
  end
end

local function draw_mark(x, y, who)
  if who == 1 then
    line(x + 14, y + 14, x + 46, y + 46, 7)
    line(x + 15, y + 14, x + 47, y + 46, 7)
    line(x + 46, y + 14, x + 14, y + 46, 7)
    line(x + 47, y + 14, x + 15, y + 46, 7)
  else
    circ(x + 30, y + 30, 16, 7)
    circ(x + 30, y + 30, 17, 7)
  end
end

function _draw()
  cls(0)
  for k = 1, 2 do
    line(OX + k * CELL, OY, OX + k * CELL, OY + 3 * CELL, 7)
    line(OX, OY + k * CELL, OX + 3 * CELL, OY + k * CELL, 7)
  end
  for i = 1, 9 do
    if board[i] ~= 0 then
      draw_mark(OX + ((i - 1) % 3) * CELL, OY + flr((i - 1) / 3) * CELL, board[i])
    end
  end
  if winner == 0 and moves < 9 then
    local bx, by = OX + (cx - 1) * CELL, OY + (cy - 1) * CELL
    rect(bx + 3, by + 3, bx + CELL - 3, by + CELL - 3, 7)
    rect(bx + 4, by + 4, bx + CELL - 4, by + CELL - 4, 7)
  end
  local msg = "X to play"
  if turn == 2 then msg = "O to play" end
  if winner == 1 then msg = "X wins - press A" end
  if winner == 2 then msg = "O wins - press A" end
  if winner == 0 and moves == 9 then msg = "Draw - press A" end
  print(msg, (SCREEN_W - text_width(msg)) / 2, 14, 7)
  print("d-pad moves, A places", 4, SCREEN_H - 12, 7)
end
