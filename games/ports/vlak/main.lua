-- name: Vlak
-- id: vlak
-- how: ◄ ► ▲ ▼ start and steer
--   Each thing becomes a car
--   Last thing opens the gate
--   Walls and own cars: crash
--   Ⓧ before the start: solution
--   Ⓑ after a crash: cells back
-- controls: dpad=steer A=whistle B=back after a crash X=show the solution Y=restart the level START=levels
-- screen: min 240x168
-- shelf: DOS
--
-- VLAK by Miroslav Nemecek (1993, MS-DOS). The rules follow the author's sources in orig/: game.cpp and levels.cpp of
-- 2.20 (PicoPad), VLAK200.ASM and VLAK200.SCN of 2.00 (DOS).

local GW, GH = 20, 12
local STEP = 20                                    -- updates per cell: 330 ms
local DX, DY = {[0] = -1, 0, 1, 0}, {[0] = 0, -1, 0, 1}   -- The order of the directions is the order of the tiles.
local DIR = {L = 0, U = 1, R = 2, D = 3}
local WALL, GATE, TRAIN = 100, 101, 102            -- cell values: 0 empty, 1..19 a thing
local T_CAR, T_GATE, T_WALL, T_CRASH = 60, 152, 158, 160

local CW, CH, TILES
local EM                                           -- the sprite of the train engine is larger than a cell by EM pixels on each side
local OX, OY, FW, FH
local BELOW
local ROOM
local BIG

local cells, moves
local lev = 1
local g = array(GW * GH, "u8")
local left, gx, gy, gopen
local X, Y, U, V, D, K = {}, {}, {}, {}, {}, {}    -- the train from the engine back: cell, cell before, direction, load
local dir, t, pace                                 -- direction (nil: the train stands), updates since the last step, updates per step
local log = {}                                     -- for every step made: the thing taken (0: none), and the cell and direction of the last car before the step
local undo = 0
local buf = {}
local state
local tick, clock = 0, 0
local macro, mpos
local puffs = {}
local built = 3                                    -- number of pages of sheet 1 that show the current state of the level (one page is drawn per update)
local fresh = 0
local curtain, after_curtain                       -- 0..1 closing, 1..2 closed, 2..3 opening
local toast = 0
local passed = 0
local cur, shown = 1, 0
local back

local function snd_step()
  sfx{wave = "noise", freq = 900, ms = 22, vol = .16, release = 12}
  tone_at(5, 600, 16, WAVE_NOISE, 28)
end
local function snd_take() sfx{wave = "sq50", freq = 420, slide = 1500, ms = 90, vol = .3} end
local function snd_gate()
  tone_at(6, 1318, 160, WAVE_TRI, 130) tone_at(15, 1760, 420, WAVE_TRI, 130)
end
local function whistle(ms)
  for i, f in ipairs{622, 740, 932} do
    sfx{wave = i == 2 and "tri" or "sq25", freq = f, ms = ms, vol = i == 2 and .35 or .13, attack = 25, release = 110, vibrato = 1, vibrato_rate = 7}
  end
  sfx{wave = "noise", freq = 5000, ms = ms, vol = .04, attack = 10, release = 90}
end

local function tile(n, x, y) spr(n, x, y) end

local function page(p)
  target(1)
  local oy = p * FH
  rectfill(0, oy, FW - 1, oy + FH - 1, 0)
  for i = 0, GW * GH - 1 do
    local c, x, y = g[i], i % GW * CW, oy + i // GW * CH
    if p == 3 or c == WALL then spr(T_WALL, x, y)
    elseif c > 0 and c < WALL then spr(p * 20 + c - 1, x, y) end
  end
  target()
end

local function wipe(x, y)
  target(1)
  for p = 0, 2 do rectfill(x * CW, p * FH + y * CH, x * CW + CW - 1, p * FH + y * CH + CH - 1, 0) end
  target()
end

local function load_level(n)
  lev, left, gopen, toast = n, 0, 0, 0
  for i = 1, #X do X[i], Y[i], U[i], V[i], D[i], K[i] = nil end
  for i = 0, GW * GH - 1 do
    local c = ord(cells, n * GW * GH + i + 1)
    local v = 0
    if c == 35 then v = WALL
    elseif c == 64 then v, gx, gy = GATE, i % GW, i // GW
    elseif c == 36 then v, X[1], Y[1], U[1], V[1], D[1], K[1] = TRAIN, i % GW, i // GW, i % GW, i // GW, 2, 0
    elseif c > 64 then v = c - 64 left += 1 end
    g[i] = v
  end
  dir, t, pace, tick, macro = nil, STEP, STEP, 0, nil
  buf, puffs, log, undo = {}, {}, {}, 0
  fresh, built = clock // 7 % 3, 0
end

local function phase() return built < 3 and fresh or clock // 7 % 3 end

local function build()
  if built < 3 then
    page((fresh + built) % 3)
    built += 1
  end
end

local function go(n, st)
  curtain, after_curtain = 0, function()
    load_level(n)
    state = st
    if st == "wait" and dget(0) ~= n then dset(0, n) end
    if st == "title" then macro, mpos = moves[n], 1 end
  end
end

local function reset()
  load_level(lev)
  build()
  state = "wait"
end

local function advance(d)
  for i = #X, 1, -1 do
    U[i], V[i] = X[i], Y[i]
    if i > 1 then X[i], Y[i], D[i] = X[i - 1], Y[i - 1], D[i - 1] end
  end
  X[1], Y[1], D[1] = X[1] + DX[d], Y[1] + DY[d], d
  t = 0
end

local function step()
  local x, y = X[1] + DX[dir], Y[1] + DY[dir]
  local c = WALL
  if x >= 0 and x < GW and y >= 0 and y < GH then c = g[y * GW + x] end
  if c == WALL or c == TRAIN or (c == GATE and gopen == 0) then return false end
  local n = #X
  local tx, ty, td = X[n], Y[n], D[n]
  advance(dir)
  g[y * GW + x] = TRAIN
  add(log, {c = c < WALL and c or 0, x = tx, y = ty, d = td})
  if c > 0 and c < WALL then
    n += 1
    X[n], Y[n], U[n], V[n], D[n], K[n] = tx, ty, tx, ty, td, c - 1
    left -= 1
    wipe(x, y)
    snd_take()
    if left == 0 then gopen, toast = 1, 45 snd_gate() end
  else
    g[ty * GW + tx] = 0
    snd_step()
  end
  return true
end

local function step_back()
  local s, n = deli(log), #X
  local x, y = X[1], Y[1]
  if s.c > 0 then
    X[n], Y[n], U[n], V[n], D[n], K[n] = nil, nil, nil, nil, nil, nil
    n -= 1
    left += 1
    gopen, toast = 0, 0
    target(1)
    for p = 0, 2 do spr(p * 20 + s.c - 1, x * CW, p * FH + y * CH) end
    target()
  end
  g[y * GW + x], g[s.y * GW + s.x] = s.c, TRAIN
  for i = 1, n do
    U[i], V[i] = X[i], Y[i]
    if i < n then X[i], Y[i], D[i] = X[i + 1], Y[i + 1], D[i + 1] else X[i], Y[i], D[i] = s.x, s.y, s.d end
  end
  t = 0
end

local function puff(x, y, k) if #puffs < 14 then add(puffs, {x = x, y = y, a = 0, v = rnd(.3) - .15, k = k}) end end

local function at(i)
  local f = min(1, (t + 1) / pace)
  return OX + flr((U[i] + (X[i] - U[i]) * f) * CW + .5), OY + flr((V[i] + (Y[i] - V[i]) * f) * CH + .5)
end

local CHIMNEY = {[0] = {.25, -.15}, {1.1, .25}, {.7, -.15}, {-.15, .7}}
local function steam(k)
  local x, y = at(1)
  local c = CHIMNEY[D[1]]
  puff(x + c[1] * CW, y + c[2] * CH, k)
end

local function smoke()
  for p in all(puffs) do
    p.a += 1
    p.x += p.v
    p.y -= .02 * CH
    if p.a > 44 then del(puffs, p) end
  end
  if clock % (state == "wait" and 40 or 11) == 0 and state ~= "crash" and state ~= "out" and state ~= "rewind" then steam(1) end
end

local function crashed()
  state, tick = "crash", 0
  sfx{wave = "noise", freq = 2200, slide = -3000, ms = 550, vol = .5, release = 250}
  shake(3, 14)
end

local function won()
  state, tick, passed = "out", 0, 0
  if not macro then
    dset(lev, 1)
    whistle(520)
    after(28, function() jingle("win") end)
  end
end

local function run()
  t += 1
  if t < pace then return end
  if macro then
    local m = sub(macro, mpos, mpos)
    mpos += 1
    if m == "" then state, tick = "halt", 0 return end
    dir = DIR[m]
  else
    while #buf > 0 and buf[1] == dir do deli(buf, 1) end
    if #buf > 0 then dir = deli(buf, 1) end
  end
  if not step() then
    if macro then state, tick = "halt", 0 else crashed() end
  elseif X[1] == gx and Y[1] == gy then won() end
end

local ARROWS = {BTN_LEFT, BTN_UP, BTN_RIGHT, BTN_DOWN}
local function arrow()
  for i = 1, 4 do if btnp(ARROWS[i], -1) then return i - 1 end end
end

local function steer()
  local d = arrow()
  if not d then return end
  if #buf == 2 then deli(buf, 1) end
  add(buf, d)
end

local function anykey()
  for i = 0, 8 do if btnp(i, -1) then return true end end
end

local function open_list()
  back = state
  cur, state = max(1, lev), "select"
  sfx("select")
end

local BACK = 5
local function rewind()
  if #log == 0 then sfx("blip") return end
  state, undo, buf = "rewind", undo + BACK, {}
end

local upd = {}

function upd.rewind()
  if btnp(BTN_B, -1) then undo += BACK end
  t += 1
  if t < pace and pace == 4 then return end
  if undo > 0 and #log > 0 then
    undo -= 1
    pace = 4
    step_back()
    sfx{wave = "noise", freq = 500, ms = 14, vol = .1}
  else state, undo, dir, t, pace = "wait", 0, nil, STEP, STEP end
end

function upd.wait()
  steer()
  if #buf > 0 then state = "go" run() return end
  if #log > 0 then
    if btnp(BTN_B, -1) then rewind() elseif btnp(BTN_Y, -1) then reset() end
  elseif btnp(BTN_X, -1) then state, macro, mpos = "go", moves[lev], 1 whistle(160) end
end

function upd.go()
  if macro then
    if anykey() then reset() return end
  else
    steer()
    if btnp(BTN_Y, -1) then reset() return end
  end
  run()
end

function upd.crash()
  if tick > 20 then
    if btnp(BTN_B, -1) and #log > 0 then rewind() return end
    if btnp(BTN_A, -1) or btnp(BTN_Y, -1) then reset() return end
  end
  if tick % 12 == 0 and tick > 40 then puff(OX + (X[1] + rnd(1)) * CW, OY + Y[1] * CH, 1.6) end
end

function upd.out()
  t += 1
  if t >= pace then
    advance(D[1])
    passed += 1
    snd_step()
    pace = max(4, pace - 3)
  end
  if passed >= #X or tick > 150 or (tick > 30 and anykey()) then
    if state ~= "title" and macro then reset()
    elseif lev == 50 then curtain, after_curtain = 0, function() state, tick = "end", 0 jingle("win") end
    else go(lev + 1, "wait") end
  end
end

function upd.halt()
  if tick > 96 or anykey() then reset() end
end

function upd.title()
  if btnp(BTN_START, -1) then lev = max(1, dget(0)) reset() open_list() return end
  if anykey() then
    whistle(420)
    go(max(1, dget(0)), "wait")
    return
  end
  if macro then
    run()
    if state ~= "title" then state, macro, tick = "title", nil, 0 end
  elseif tick > 110 then
    go(lev == 0 and rndi(1, 50) or 0, "title")
  end
end

function upd.select()
  local o = cur
  if btnp(BTN_LEFT, 16, 5) then cur -= 1 end
  if btnp(BTN_RIGHT, 16, 5) then cur += 1 end
  if btnp(BTN_UP, 16, 7) then cur -= 10 end
  if btnp(BTN_DOWN, 16, 7) then cur += 10 end
  cur = (cur - 1) % 50 + 1
  if cur ~= o then sfx("blip") end
  if btnp(BTN_A, -1) then
    sfx("select")
    go(cur, "wait")
  elseif btnp(BTN_B, -1) or btnp(BTN_START, -1) then state = back end
end

upd["end"] = function() if tick > 60 and anykey() then lev = 1 dset(0, 1) reset() open_list() end end

function _update60()
  clock += 1
  build()
  if curtain then
    curtain += 1 / 24
    if after_curtain and curtain >= 1 then after_curtain() after_curtain = nil end
    if curtain >= 1 and curtain < 2 and state ~= "wait" and built == 3 then curtain = 2 end
    if curtain >= 3 then curtain = nil end
    return
  end
  tick += 1
  if gopen > 0 and gopen < 5 and clock % 7 == 0 then gopen += 1 end
  if toast > 0 then toast -= 1 end
  if state == "wait" or state == "go" or state == "crash" then
    if btnp(BTN_START, -1) then open_list() return end
    if btnp(BTN_A, -1) and state ~= "crash" and not macro then whistle(300) steam(1.6) end
  end
  if state ~= "select" and state ~= "end" then smoke() end
  upd[state]()
end

local function plaque(s, x, y, w, h)
  rectfill(x, y, x + w - 1, y + h - 1, 0)
  rect(x, y, x + w - 1, y + h - 1, 7)
  local th = font() == 2 and 16 or 10
  print(s, x + (w - text_width(s)) // 2 + (font() == 2 and 0 or 1), y + (h - th + 1) // 2, 7)
end

local function prompt(s)
  local w = text_width(s) + 8
  if BELOW then print(s, (SCREEN_W - w) // 2 + 4, BELOW + (BIG and 3 or 0), 7)
  else
    local x = OX + (FW // 2 - w) // 2
    if gy == GH - 1 and gx < GW // 2 then x += FW // 2 end
    plaque(s, x, OY + FH - CH, w, CH)
  end
end

local function hud()
  font(BIG and 2 or 0)
  local n, r = tostr(lev), tostr(left)
  if BELOW then
    if ROOM then font(2) end
    local y, h = ROOM and OY - 20 or BELOW, font() == 2 and 16 or 10
    print(n, OX + 2, y, 7)
    print(r, OX + FW - 2 - text_width(r), y, 7)
    spr(40, OX + FW - 8 - text_width(r) - CW, y + h // 2 - CH // 2)
  else
    local w = CW * 2
    plaque(n, OX, OY, w, CH)
    plaque(r, OX + FW - w, OY, w, CH)
  end
  font(0)
  if macro then
    if clock % 60 < 40 then prompt("Ⓧ solution") end
  elseif state == "crash" then
    if tick > 60 then prompt(#log > 0 and "Ⓑ back  Ⓐ restart" or "Ⓐ restart") end
  elseif state == "wait" and #log > 0 then prompt("Ⓑ back  Ⓨ restart")
  elseif state == "wait" then prompt((BELOW or BIG) and "Ⓧ solution  START levels" or "Ⓧ solution") end
end

local function leaving(i)                          -- returns false when car i is through the gate. Clips a leaving car at the far side of the gate.
  if state ~= "out" or i > passed then return true end
  if i < passed then return false end
  local x, y, d = OX + gx * CW, OY + gy * CH, D[1]
  if d == 0 then clip(x, 0, SCREEN_W - x, SCREEN_H) elseif d == 1 then clip(0, y, SCREEN_W, SCREEN_H - y)
  elseif d == 2 then clip(0, 0, x + CW, SCREEN_H) else clip(0, 0, SCREEN_W, y + CH) end
  return true
end

local function train()
  local n = #X
  for i = n, 2, -1 do
    if leaving(i) then
      local x, y = at(i)
      spr(T_CAR + D[i] * 20 + K[i], x, y)
      clip()
    end
  end
  local x, y = at(1)
  if state == "crash" then
    local f = tick // 10
    if f > 9 then f = 7 + (f - 7) % 3 end
    spr(T_CRASH + f, x, y)
  elseif leaving(1) then
    sheet(3)
    spr(clock // 7 % 3 * 4 + D[1], x - EM, y - EM)
    sheet(0)
    clip()
  end
  if state == "wait" and clock % 50 < 34 then
    for d = 0, 3 do
      local cx, cy = X[1] + DX[d], Y[1] + DY[d]
      local c = g[cy * GW + cx]
      if c < WALL then
        local px, py = OX + cx * CW + CW // 2, OY + cy * CH + CH // 2
        if c > 0 then circfill(px, py, CW // 3 + 1, 0) end
        local s = CW // 5
        trifill(px + DX[d] * s, py + DY[d] * s, px - DX[d] * s // 2 + DY[d] * s, py - DY[d] * s // 2 + DX[d] * s,
          px - DX[d] * s // 2 - DY[d] * s, py - DY[d] * s // 2 - DX[d] * s, 7)
      end
    end
  end
end

local function clouds()
  for p in all(puffs) do
    local r = (1 + p.a / 11) * CW / 20 * p.k
    if p.a < 34 then circfill(p.x, p.y, r, 0) end
    if p.a < 38 or p.a % 2 == 0 then circ(p.x, p.y, r, 7) end
  end
end

local function credits()
  if lev ~= 0 then return end
  local s = "Miroslav Němeček 1993"
  font(BIG and 2 or 0)
  local x = at(1)
  if Y[1] == 9 and mpos < 22 then clip(0, 0, x, SCREEN_H) end
  print(s, OX + (FW - text_width(s)) // 2, OY + 9 * CH + (CH - (BIG and 16 or 10)) // 2, 7)
  clip()
  font(0)
end

local function field()
  sheet(1)
  sspr(0, phase() * FH, FW, FH, OX, OY)
  sheet(0)
  spr(T_GATE + gopen, OX + gx * CW, OY + gy * CH)
  if state == "title" then credits() end
  train()
  if toast > 0 then
    local r = (45 - toast) % 15
    local x, y = OX + gx * CW, OY + gy * CH
    rect(x - r - 1, y - r - 1, x + CW + r, y + CH + r, 0)
    rect(x - r, y - r, x + CW + r - 1, y + CH + r - 1, 7)
  end
  clouds()
end

local function preview(p)
  target(2)
  rectfill(0, 0, GW * p, GH * p, 0)
  for i = 0, GW * GH - 1 do
    local c = ord(cells, cur * GW * GH + i + 1)
    local x, y = i % GW * p, i // GW * p
    if c == 35 then rectfill(x, y, x + p - 1, y + p - 1, 7)
    elseif c == 64 then rect(x, y, x + p - 1, y + p - 1, 7)
    elseif c == 36 then rectfill(x, y + 1, x + p - 2, y + p - 2, 7) pset(x + 2, y + 2, 0)
    elseif c > 64 then
      if p > 5 then circ(x + p // 2, y + p // 2, p // 2 - 2, 7) else pset(x + p // 2, y + p // 2, 7) end
    end
  end
  target()
  shown = cur
end

local function list()
  local h = mid(12, (SCREEN_H - 8) // 10, 26)
  local rows = 5 * h
  local p = min((SCREEN_H - rows - 8) // GH, (SCREEN_W - 8) // GW, 14)
  local w = min(40, (SCREEN_W - 2) // 10)
  local x0 = (SCREEN_W - 10 * w) // 2
  local y0 = SCREEN_H - rows - 1
  if p >= 4 then
    if shown ~= cur then preview(p) end
    sheet(2)
    local px, py = (SCREEN_W - GW * p) // 2, (y0 - GH * p) // 2
    sspr(0, 0, GW * p, GH * p, px, py)
    sheet(0)
    if px > 60 then
      print("Ⓐ play", px + GW * p + 10, py + GH * p - 22, 7)
      print("Ⓑ back", px + GW * p + 10, py + GH * p - 10, 7)
      font(2)
      local s = tostr(cur)
      text_scaled(s, px - 14 - text_width(s) * 2, py + GH * p // 2 - 16, 2, 7)
      font(0)
    end
  end
  for i = 1, 50 do
    local x, y = x0 + (i - 1) % 10 * w, y0 + (i - 1) // 10 * h
    local s = tostr(i)
    local tx, ty = x + (w - text_width(s) + 1) // 2, y + (h - 9) // 2
    if dget(i) == 1 then rectfill(x + 1, y + 1, x + w - 2, y + h - 2, 7) print(s, tx, ty, 0)
    else print(s, tx, ty, 7) end
    if i == cur then
      rect(x - 1, y - 1, x + w, y + h, 7) rect(x, y, x + w - 1, y + h - 1, 7) rect(x + 1, y + 1, x + w - 2, y + h - 2, 0)
    end
  end
end

local function bricks()
  local a, b = 0, GW
  if curtain < 1 then b = flr(curtain * GW) elseif curtain >= 2 then a = flr((curtain - 2) * GW) end
  sheet(1)
  if b > a then sspr(a * CW, 3 * FH, (b - a) * CW, FH, OX + a * CW, OY) end
  sheet(0)
  if curtain >= 1 and curtain < 2 then
    font(2)
    local s = tostr(lev)
    local w = text_width(s) * 2 + 24
    local x, y = (SCREEN_W - w) // 2, OY + FH // 2 - 24
    rectfill(x, y, x + w, y + 48, 0) rect(x + 2, y + 2, x + w - 2, y + 46, 7)
    text_scaled(s, x + 13, y + 9, 2, 7)
    font(0)
  end
end

local function ending()
  sheet(1)
  sspr(0, 3 * FH, FW, FH, OX, OY)
  sheet(0)
  local w, h = min(200, SCREEN_W - 4), 60
  local x, y = (SCREEN_W - w) // 2, OY + (FH - h) // 2
  rectfill(x, y, x + w, y + h, 0) rect(x + 2, y + 2, x + w - 2, y + h - 2, 7)
  textbox("CONGRATULATIONS!\nYou became absolute\nwinner of the game!", x + 4, y + 15, w - 8, "center", 7)
end

function _draw()
  cls(0)
  if ROOM and state ~= "select" then
    for y = 2, SCREEN_H - 12, SCREEN_H - 14 do
      for x = 3, SCREEN_W - 3, 8 do rectfill(x, y, x + 2, y + 9, 7) end
      for r = 2, 6, 4 do rectfill(0, y + r, SCREEN_W - 1, y + r + 1, 0) line(0, y + r, SCREEN_W - 1, y + r, 7) end
    end
  end
  if state == "select" then list()
  elseif state == "end" then ending()
  else
    field()
    if state == "title" then
      prompt("Ⓐ play  START levels")
    else hud() end
  end
  if curtain then bricks() end
end

function _init()
  for s in all{{32, 32}, {24, 24}, {20, 20}, {14, 14}, {12, 12}} do
    if s[1] * GW <= SCREEN_W and s[2] * GH <= SCREEN_H then CW, CH = s[1], s[2] break end
  end
  FW, FH, BIG = CW * GW, CH * GH, CH >= 18
  OX = (SCREEN_W - FW) // 2
  local free, row = SCREEN_H - FH, BIG and 20 or 14
  if free >= row then
    OY = (free - row) // 2
    BELOW = OY + FH + 3
    if free >= 80 then ROOM, OY, BELOW = true, free // 2, free // 2 + FH + 4 end
  else OY = free // 2 end
  sheet(1, FW, FH * 4)
  sheet(2, GW * 14, GH * 14)
  sheet(0, data("t" .. CW), 20 * CW, 9 * CH, CW, CH)
  local b = data("e" .. CW)
  local e = flr(sqrt(#b / 3) + .5)                 -- 12 tiles of e x e pixels, two bits a pixel, rows of whole bytes
  EM = (e - CW) // 2
  sheet(3, b, 12 * e, e, e, e)
  sheet(0)
  b = data("levels")
  cells = b:sub(1, #b)
  moves = {}
  local i = 0
  b = data("moves")
  for m in all(split(b:sub(1, #b - 1), "\n", false)) do moves[i] = m i += 1 end
  page(3)
  load_level(0)
  build()
  state, macro, mpos = "title", moves[0], 1
end
