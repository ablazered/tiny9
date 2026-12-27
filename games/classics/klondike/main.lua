-- name: Klondike
-- id: klondike
-- how: Columns: down, alternating colors
--   Foundations: A to K, one suit
--   Empty column: K only
--   Hollow suits are red
--   Ⓐ twice: card to a foundation
--   Ⓧ to a foundation, Ⓨ undo
--   START: new deal, draw 1/3
-- controls: dpad=cursor a=take/put b=cancel x=foundation y=undo start=menu
-- screen: min 128x64

-- piles: 1 stock, 2 waste, 3..6 foundations, 7..13 columns; a card is its id 0..51 (suit id // 13, rank id % 13, A = 0),
-- plus 64 when it lies face up. Suits 0 spades, 1 hearts, 2 clubs, 3 diamonds: odd suits are red and drawn hollow.
-- the glyphs, drawn in art/glyphs.py (which writes these lines): RANKS A..K, then 0, 1 and a colon for the numbers on 128x64,
-- SUITS5 for 128x64, SUITS9 for larger screens. A glyph is its width, then each row as base-32 digits from '0'
RANKS = "325755|361247|361216|355711|374616|334757|371222|375757|375716|5GEEEG|311152|325563|355655|375557|326227|101010"
SUITS5 = "54>O4>|5:EA:4|54KK4>|54:A:4"
SUITS9 = "90@1H3L7N?O?O6F0@3L|966998A814224180@00|91H3L3L=K?O?O<C0@3L|90@182442814224180@"

function mk(t, s)
  local w, r = tonum(sub(t, 1, 1)), {}
  local n = (w + 4) // 5
  for y = 0, (#t - 1) // n - 1 do
    local v, o = 0, ""
    for i = 2 + y * n, 1 + y * n + n do v = v * 32 + ord(t, i) - 48 end
    for x = w - 1, 0, -1 do o ..= string.rep(v >> x & 1 == 1 and "#" or ".", s) end
    for _ = 1, s do add(r, o) end
  end
  return sprite(r)
end
function glyphs(t, s)
  local r = {}
  for g in all(split(t, "|", false)) do add(r, mk(g, s)) end
  return r
end

function layout()
  SW, SH = width(), height()
  tiny = SH < 100
  K = tiny and 1 or 2
  G = tiny and 2 or max(3, SW // 100)
  CW = (SW - G) // 7 - G
  X0 = (SW - 7 * CW - 6 * G) // 2
  CH = tiny and 12 or min(CW * 4 // 3, SH * 2 // 7)
  TY = tiny and 1 or G
  TH = tiny and 10 or CH
  BY = TY + TH + (tiny and 1 or G)
  F, D = 7 * K, 2 * K
  RK = glyphs(RANKS, K)
  SU = glyphs(tiny and SUITS5 or SUITS9, 1)
  PIP = not tiny and glyphs(SUITS9, 2)
end

-- The 128x64 boards have no sound, and the sound part of the engine does not fit in their Lua memory.
function snd(n) if not tiny then sfx(n) end end

function rk(v) return v % 64 % 13 end
function su(v) return v % 64 // 13 end
function top(p) return P[p][#P[p]] end
function nup(p)
  local n, A = 0, P[p]
  while n < #A and A[#A - n] >= 64 do n += 1 end
  return n
end
function colx(p) return X0 + ((p > 6 and p - 7) or (p > 2 and p) or p - 1) * (CW + G) end
function fanx() return draw_n == 1 and 0 or tiny and 2 or CW // 4 end

function fits(v, b, n)
  local t = top(b)
  if b > 6 then
    if not t then return rk(v) == 12 end
    return t >= 64 and su(t) % 2 ~= su(v) % 2 and rk(t) == rk(v) + 1
  end
  if b < 3 or n > 1 then return false end
  if not t then return rk(v) == 0 end
  return su(t) == su(v) and rk(t) + 1 == rk(v)
end

function tr(a, b, n, fl)
  local A, B = P[a], P[b]
  local s = #A - n
  for i = 1, n do add(B, fl and A[#A + 1 - i] ~ 64 or A[s + i]) end
  for i = 1, n do deli(A) end
end

-- Undo entry: a + 16 b + 256 n, +8192 for stock and waste (flip), +16384 if the card below is turned up. The old points follow.
function mv(a, b, n)
  local fl = a < 3 and b < 3
  add(U, a + b * 16 + n * 256 + (fl and 8192 or 0))
  add(U, pts)
  tr(a, b, n, fl)
  local d = 0
  if b > 6 then d = a == 2 and 5 or a < 7 and -15 or 0 end
  if b > 2 and b < 7 then d = 10 end
  if a == 2 and b == 1 and draw_n == 1 then d = -100 end
  local t = top(a)
  if a > 6 and t and t < 64 then
    P[a][#P[a]] = t + 64
    U[#U - 1] += 16384
    d += 5
  end
  pts = max(0, pts + d)
  -- Undo keeps the last 200 moves. A longer history runs out of Lua memory on 128x64.
  if #U > 400 then
    deli(U, 1)
    deli(U, 1)
  end
  -- A saved time of 0 means a game without a move.
  going, tm = true, max(1, tm)
  hold, dep = 0, 1
  if #P[3] + #P[4] + #P[5] + #P[6] == 52 then win_start() else store() end
end

function undo()
  hold = 0
  if #U == 0 then return snd("blip") end
  pts = deli(U)
  local u = deli(U)
  local a, b, n = u % 16, u // 16 % 16, u // 256 % 32
  if u & 16384 ~= 0 then P[a][#P[a]] -= 64 end
  tr(b, a, n, u & 8192 ~= 0)
  dep = 1
  store()
  snd("click")
end

function draw_stock()
  if #P[1] > 0 then
    mv(1, 2, min(draw_n, #P[1]))
  elseif #P[2] > 0 then
    mv(2, 1, #P[2])
  end
end

function home(a)
  local t = top(a)
  if a == 1 or a > 2 and a < 7 or not t or t < 64 then return false end
  for f = 3, 6 do
    if fits(t, f, 1) then
      mv(a, f, 1)
      snd("coin")
      return true
    end
  end
  return false
end

function finish()
  played += 1
  dset(5, played)
  going = false
end

function deal(n)
  draw_n = n
  if going then finish() end
  srand((played + 1) * 977 + tt)
  local d = {}
  for i = 0, 51 do d[i + 1] = i end
  shuffle(d)
  P = {}
  for p = 1, 13 do P[p] = {} end
  for r = 1, 7 do
    for c = r, 7 do
      add(P[6 + c], deli(d) + (c == r and 64 or 0))
    end
  end
  P[1] = d
  U, pts, tm, going, hold, cur, dep = {}, 0, 0, false, 0, 7, 1
  store()
end

-- save: slot 0 a game in progress, 1 draw 1 or 3, 2 points, 3 time, 4 wins, 5 finished games, 6 best score; the piles lie
-- The piles are saved after the 64 slots, from byte 256: the length of serialize(P), then the text.
function store()
  save_put(256, string.pack("<s2", serialize(P)))
  dset(0, 1)
  dset(1, draw_n)
  dset(2, pts)
  dset(3, tm)
end

function restore()
  P = deserialize(save_get(258, string.unpack("<I2", save_get(256, 2))) or "")
  local n, seen = 0, {}
  for p = 1, 13 do
    if not (P and P[p]) then return false end
    for v in all(P[p]) do
      if v % 64 > 51 or seen[v % 64] then return false end
      seen[v % 64] = true
      n += 1
    end
  end
  draw_n, pts, tm = dget(1) == 3 and 3 or 1, dget(2), dget(3)
  U, going, hold, cur, dep = {}, tm > 0, 0, 7, 1
  return n == 52
end

function score() return max(0, pts - tm // 300 * 2) end
function elapsed() return tm // 1800 .. ":" .. sub("0" .. tm // 30 % 60, -2) end

function _init()
  tt, wins, played, best, draw_n = 0, dget(4), dget(5), dget(6), 1
  layout()
  -- 128x64: garbage collection at 30 % growth keeps the peak inside the Lua memory of the board.
  if tiny then collectgarbage("incremental", 130) end
  loaded = dget(0) == 1 and restore()
  if not loaded then deal(1) end
  state, mi = "menu", 1
end

-- The screen is not cleared, so the cards jumping off the foundations leave their trace.
function win_start()
  secs = max(1, tm // 30)
  bonus = secs >= 30 and 700000 // secs or 0
  final = score() + bonus
  wins += 1
  dset(4, wins)
  finish()
  if final > best then
    best = final
    dset(6, best)
  end
  dset(0, 0)
  state, wf, fv, clean = "win", 6, nil, true
  snd("win")
end

function win_step()
  if not fv then
    local f
    for i = 0, 3 do
      f = 3 + (wf - 3 + i) % 4
      if #P[f] > 0 then break end
    end
    if #P[f] == 0 then
      state = "over"
      return
    end
    wf = 3 + (f - 2) % 4
    fv, fx, fy, fdx, fdy = deli(P[f]), colx(f), TY, (rndi(2) * 2 - 1) * (2 + rndi(3)) * K, -rndi(3) * K
  end
  fdy += K / 2
  fx += fdx
  fy = max(0, fy + fdy)
  if fy > SH - CH then
    fy = SH - CH
    fdy = -fdy * 3 // 4
  end
  if fx < 0 or fx > SW - CW then fv = nil end
end

function axis(a, b) return (btnp(b) and 1 or 0) - (btnp(a) and 1 or 0) end

function _update()
  tt += 1
  if state == "menu" then
    local m = mid(1, mi + axis(2, 3), 3)
    if m ~= mi then mi, ask = m, nil end
    if btnp(4) and mi > 1 and going and ask ~= mi then
      ask = mi
    elseif btnp(4) then
      if mi > 1 then deal(mi * 2 - 3) end
      loaded, state, ask = true, "play", nil
      snd("select")
    elseif btnp(8) or btnp(5) then
      state = "play"
    end
    return
  end
  if state == "win" then
    for _ = 1, 4 do if state == "win" then win_step() end end
    if btnp(4) or btnp(8) then state = "over" end
    return
  end
  if state == "over" then
    if btnp(4) or btnp(8) then
      state, mi = btnp(8) and "menu" or "play", 1
      deal(draw_n)
    end
    return
  end
  if going then tm += 1 end
  if btnp(8) then
    store()
    state, mi = "menu", 1
    return
  end
  local h = axis(0, 1)
  if cur > 6 then
    cur = 7 + (cur - 7 + h) % 7
  else
    cur = 1 + (cur - 1 + h) % 6
  end
  if h ~= 0 then dep = 1 end
  if btnp(2) then
    if cur > 6 and hold == 0 and dep < nup(cur) then
      dep += 1
    elseif cur > 6 then
      cur = ({1, 2, 2, 3, 4, 5, 6})[cur - 6]
    end
  end
  if btnp(3) then
    if cur > 6 then
      dep = max(1, dep - 1)
    else
      cur, dep = ({7, 8, 10, 11, 12, 13})[cur], 1
    end
  end
  if btnp(4) then
    if hold == 0 then
      if cur == 1 then
        draw_stock()
        snd("click")
      elseif top(cur) then
        hold, hn, pickt, dep = cur, cur > 6 and dep or 1, tt, 1
      end
    elseif cur == hold then
      if not (tt - pickt < 12 and home(hold)) then
        if tt - pickt < 12 then hint, hv = tt + 24, top(hold) end
        hold = 0
      end
    else
      local A = P[hold]
      if (hold < 3 or hold > 6 or cur > 6) and fits(A[#A - hn + 1], cur, hn) then
        mv(hold, cur, hn)
        snd("click")
      else
        hold = 0
        snd("blip")
      end
    end
  end
  if state ~= "play" then return end
  if btnp(5) then hold = 0 end
  if btnp(6) then
    hold = 0
    local ok = home(cur)
    for a = 2, 13 do if not ok then ok = home(a) end end
    if not ok then snd("blip") end
  end
  if btnp(7) then undo() end
  dep = mid(1, dep, max(1, nup(cur)))
end

function card(v, x, y, h)
  local x1, y1 = x + CW - 1, y + h - 1
  if v >= 64 then
    local r, s = rk(v), su(v)
    rectfill(x, y, x1, y1, 0)
    rect(x, y, x1, y1, 7)
    spr(RK[r + 1], x + 1 + K, y + 1 + K)
    spr(SU[s + 1], x1 - K - SU[1].w, y + 1 + K)
    if PIP and h >= CH then
      local px, py = x + CW // 2 - 9, y + (h + F) // 2 - 9
      spr(PIP[s + 1], px, py)
      if r > 9 then rect(px - 4, py - 4, px + 21, py + 21, 7) end
    end
  else
    rectfill(x, y, x1, y1, 7)
    if h > 2 then rect(x + 1, y + 1, x1 - 1, y1 - 1, 0) end
    if not tiny and h > 6 then
      fillp(0x5a5a)
      rectfill(x + 3, y + 3, x1 - 3, y1 - 3, 0)
      fillp()
    end
  end
  pset(x, y, 0)
  pset(x1, y, 0)
  pset(x, y1, 0)
  pset(x1, y1, 0)
end

function slot(x, y, h) rect(x, y, x + CW - 1, y + h - 1, 7) end

YS = {}
function ys(p)
  local A = P[p]
  local m, u = #A, nup(p)
  local sel = cur == p and m - dep + 1 or 0
  local room = SH - 3 - BY - CH
  local d, f, s = D, F, F
  if (m - u) * d + max(0, u - 1) * f > room then
    d = K
    local keys, rest = 0, 0
    for i = m - u + 1, m - 1 do
      if i == m - u + 1 or i == sel then keys += 1 else rest += 1 end
    end
    s = rest > 0 and mid(1, (room - (m - u) * d - keys * f) // rest, f) or f
  end
  local y = BY
  for i = 1, m do
    YS[i] = y
    y += A[i] < 64 and d or (i == m - u + 1 or i == sel) and f or s
  end
  return m, sel
end

-- Draws a number in 3x5 glyphs, right-aligned at x. On 128x64 the smallest font of print() is 6x10.
function num(s, x, y)
  x -= 4 * #s
  for i = 1, #s do
    local c = sub(s, i, i)
    spr(RK[c == ":" and 16 or c == "0" and 14 or c == "1" and 15 or tonum(c)], x, y)
    x += c == ":" and 2 or 4
  end
end

function draw_table()
  local H = {}
  if hold > 0 then for i = 1, hn do add(H, deli(P[hold])) end end
  local FX = fanx()
  local x = colx(1)
  if #P[1] > 0 then card(0, x, TY, TH) else slot(x, TY, TH) end
  x = colx(2)
  local w = #P[2]
  if w == 0 then slot(x, TY, TH) end
  local fan = min(w, FX > 0 and 3 or 1)
  for i = 1, fan do card(P[2][w - fan + i], x + (i - 1) * FX, TY, TH) end
  for f = 3, 6 do
    if top(f) then card(top(f), colx(f), TY, TH) else slot(colx(f), TY, TH) end
  end
  if hint and tt < hint and tt % 8 < 4 then
    local g
    for f = 3, 6 do
      local t = top(f)
      if t and su(t) == su(hv) or not t and not g then g = f end
    end
    drawmode("xor")
    rectfill(colx(g) + 1, TY + 1, colx(g) + CW - 2, TY + TH - 2, 7)
    drawmode()
  end
  local sx, s, c = X0 + 3 * CW + 2 * G, tostr(score()), elapsed()
  if tiny then
    num(s, sx + 2, 0)
    num(c, sx + 4, 6)
  else
    print(s, sx, TY + TH - 21, 7, "right")
    print(c, sx, TY + TH - 10, 7, "right")
  end
  local cx0, cy0, cy1
  for p = 7, 13 do
    local m, sel = ys(p)
    x = colx(p)
    if m == 0 then slot(x, BY, CH) end
    for i = 1, m do card(P[p][i], x, YS[i], i == m and CH or YS[i + 1] - YS[i] + 1) end
    if cur == p then cx0, cy0, cy1 = x, m > 0 and YS[sel] or BY, (m > 0 and YS[m] or BY) + CH - 1 end
  end
  if cur < 7 then cx0, cy0, cy1 = colx(cur) + (cur == 2 and max(0, fan - 1) * FX or 0), TY, TY + TH - 1 end
  for k = 1, K do rect(cx0 - k, cy0 - k, cx0 + CW - 1 + k, cy1 + k, 7) end
  local st = min(F, (SH - CH - BY) // max(1, #H))
  local y = min(cy0 + F, SH - CH - (#H - 1) * st)
  for i = #H, 1, -1 do
    card(H[i], cx0 + 2 * K, y, CH)
    y += st
    add(P[hold], H[i])
  end
end

function panel(lines, hi)
  local w, h = 0, #lines * 10 + 4
  for l in all(lines) do w = max(w, text_width(l)) end
  w = min(SW, w + 12)
  local x, y = (SW - w) // 2, (SH - h) // 2
  rectfill(x, y, x + w - 1, y + h - 1, 0)
  rect(x, y, x + w - 1, y + h - 1, 7)
  for i, l in ipairs(lines) do
    local ly = y + 3 + (i - 1) * 10
    if i == hi then rectfill(x + 2, ly - 1, x + w - 3, ly + 8, 7) end
    print(l, SW // 2, ly, i == hi and 0 or 7, "center")
  end
end

function _draw()
  if state == "win" then
    if clean then
      cls(0)
      draw_table()
      clean = false
    end
    if fv then card(fv, fx, flr(fy), CH) end
    return
  end
  if state == "over" then
    panel({"Solved in " .. elapsed(), "Score " .. final, bonus > 0 and "Time bonus " .. bonus or "", "A: new deal"}, 0)
    return
  end
  cls(0)
  draw_table()
  if state == "menu" then
    local l = {"KLONDIKE", loaded and "Continue" or "Play", "New deal: draw 1", "New deal: draw 3"}
    if played > 0 then add(l, "Won " .. wins .. " of " .. played .. (tiny and "" or ", best " .. best)) end
    if ask then l[ask + 1] = "Press A again" end
    panel(l, mi + 1)
  end
end
