function sprite_from(t, k)
  local w, r = ord(t, 1) - 48, {}
  local n = (w + 4) // 5
  for y = 0, (#t - 1) // n - 1 do
    local v, o = 0, {}
    for i = 2 + y * n, 1 + y * n + n do v = v * 32 + ord(t, i) - 48 end
    for x = w - 1, 0, -1 do o[w - x] = string.rep(v >> x & 1 == 1 and "#" or ".", k) end
    for _ = 1, k do r[#r + 1] = table.concat(o) end
  end
  return sprite(r)
end
function sprites(t)
  local r = {}
  for g in string.gmatch(t, "[^|]+") do r[#r + 1] = sprite_from(g, K) end
  return r
end

function layout()
  SW, SH = width(), height()
  K = SW >= 640 and SH >= 400 and 2 or 1
  CW = SW < 300 and 29 or SW * 9 // 80
  G = min((SW - 8 * CW) // 7, 8)
  X0 = (SW - 8 * CW - 7 * G) // 2
  EDGE = G > 2 and 2 or 0                          -- The cursor is 3 lines thick: 2 lines lie outside the card, or all 3 inside when the gap between cards is 2 pixels or less.
  -- Index sizes, largest first: minimum visible card rows, rank sprites, suit sprites.
  LV = {}
  for l in all({{18, G_R18, G_S17}, {16, G_R16, G_S15}, {12, G_R12, G_S11}, {7, G_R7, G_S7}, {5, G_R5, G_S5}}) do
    local R, S = sprites(l[2]), sprites(l[3])
    if R[10].w + S[1].w + 4 <= CW then add(LV, {l[1] * K + (l[1] > 5 and 2 or 1), R, S, l[1] > 5 and 2 or 1}) end
  end
  FULL = LV[1][1]
  PIP, FACE = sprites(G_S27), sprites(G_FACE)
  CH = CW * 4 // 3
  TY = 2
  TH = SH < 200 and FULL + 2 or max(CH - 16, FULL + 2)
  GHOST = sprites(TH > 40 and G_S27 or G_S15)
  BY = TY + TH + (SH < 200 and 3 or 4)
  ROOM = SH - BY - 2
  KX = SW // 2
  KING = SW - 8 * CW > 32 * K and TH >= 31 * K + 11
  if not KING and SW - 8 * CW < 32 then KX = SW end
end

function pile_x(p)
  if p > 8 then return X0 + (p - 9) * (CW + G) end
  if p < 5 then return X0 + (p - 1) * CW end
  return SW - X0 - (9 - p) * CW
end

-- HS: visible rows at the target. LS: index size. DL: frames before the card leaves.
X, Y, TX, TY_, HS, LS, DL, HOV = {}, {}, {}, {}, {}, {}, {}, {}
for v = 0, 51 do X[v], Y[v], DL[v] = 0, 0, 0 end

function level(rows)
  for i = 1, #LV do if LV[i][1] <= rows then return i end end
  return #LV
end

function column(m)
  if m < 2 then return 0, min(CH, ROOM) end
  local full = FULL
  local top = mid(full, (ROOM - CH) // 6, full + 10)
  local s = min(top, (ROOM - full) // (m - 1))
  if s < LV[#LV - 1][1] then s = (ROOM - 12 * K) // (m - 1) end
  if s >= full then s = max(full, min(top, (ROOM - CH) // (m - 1))) end
  return s, min(CH, ROOM - (m - 1) * s)
end

function place(V, h, n)
  for p = 1, 16 do
    local A = V[p]
    local m, x = #A, pile_x(p)
    if p < 9 then
      for i = 1, m do
        local v = A[i]
        TX[v], TY_[v], HS[v], LS[v], HOV[v] = x, TY, TH, 1, false
      end
    else
      local s, last = column(m)
      local l, y = level(s), BY
      for i = 1, m do
        local v = A[i]
        TX[v], TY_[v], HS[v], LS[v], HOV[v] = x, y, i == m and last or s, i == m and level(last) or l, false
        y = y + s
      end
    end
    if p == h then
      for i = m - n + 1, m do
        local v = A[i]
        HOV[v] = true
        TX[v], TY_[v] = min(TX[v] + 3, SW - CW - EDGE), min(TY_[v] + 3, SH - max(HS[v], FULL + 1) - EDGE)
      end
    end
  end
  VIEW, HP, HN = V, h, n
  moving, need = true, true
end

-- tween() is not used here: the target can change in flight, and tween() takes a fixed number of frames.
function fly()
  local any = false
  for v = 0, 51 do
    local d = DL[v]
    if d > 0 then
      DL[v] = d - 1
      any = true
      if d == 1 and TY_[v] == TY then snd_home(v) end
    else
      local x, y, tx, ty = X[v], Y[v], TX[v], TY_[v]
      if x ~= tx or y ~= ty then
        local dx, dy = tx - x, ty - y
        if abs(dx) + abs(dy) < 3 then X[v], Y[v] = tx, ty
        else X[v], Y[v] = x + dx * 0.34, y + dy * 0.34 end
        any = true
      end
    end
  end
  moving, need = any, true
end

function card(v, x, y, h, l)
  x, y = flr(x + 0.5), flr(y + 0.5)
  local x1, y1 = x + CW - 1, y + h - 1
  local L = LV[l]
  local R, S = L[2][(v >> 2) + 1], L[3][(v & 3) + 1]
  rectfill(x, y, x1, y1, 0)
  rect(x, y, x1, y1, 7)
  spr(R, x + (R.w < 19 and 3 or 2), y + L[4])
  spr(S, x1 - 1 - S.w, y + L[4])
  local rest = h - FULL
  if rest > 28 * K and l == 1 then
    local r = v >> 2
    local f = r > 9 and rest > 33 * K and CW > 34 and FACE[r - 9] or CW > 34 and PIP[(v & 3) + 1] or S
    spr(f, x + (CW - f.w) // 2, y + FULL + (rest - f.h) // 2, v & 1 == 1)
  end
  pset(x, y, 0)
  pset(x1, y, 0)
  pset(x, y1, 0)
  pset(x1, y1, 0)
end

function strip(v, x, y, h, l)
  local x1, y1 = x + CW - 1, y + h + 1
  local L = LV[l]
  local S = L[3][(v & 3) + 1]
  rectfill(x + 1, y + 1, x1 - 1, y1, 0)
  rect(x, y, x1, y1, 7)
  local R = L[2][(v >> 2) + 1]
  spr(R, x + (R.w < 19 and 3 or 2), y + L[4])
  spr(S, x1 - 1 - S.w, y + L[4])
  pset(x, y, 0)
  pset(x1, y, 0)
end

function outline(x, y, h, dotted)
  local x1, y1, o, i = x + CW - 1, y + h - 1, EDGE, 2 - EDGE
  if dotted then fillp(0x5a5a) i = i - 1 end
  rectfill(x - o, y - 1, x1 + o, y, 7)             -- The top edge is thinner than the sides to keep the indexes of this card and the card under it whole.
  rectfill(x - o, y1 - i, x1 + o, y1 + o, 7)
  rectfill(x - o, y - 1, x + i, y1 + o, 7)
  rectfill(x1 - i, y - 1, x1 + o, y1 + o, 7)
  fillp()
end

function spot(p)
  local A = VIEW[p]
  local n = #A
  if p == HP then n = n - HN end
  local v = A[n]
  if v then return pile_x(p), TY_[v], HS[v] < FULL and p == HP and HS[v] or max(HS[v], FULL) end
  return pile_x(p), p < 9 and TY or BY, p < 9 and TH or min(CH, ROOM)
end

function draw_king()
  if KX == SW then return end
  if not KING then
    local s = tostr(deal_no)
    print(s, KX, TY + TH // 2 - 4, 7, "center")
    return
  end
  local x, y = KX - FACE[3].w // 2, TY
  local left = focus_x() < KX
  spr(FACE[3], x, y, left)
  if sad then
    rectfill(KX - 5 * K, y + 15 * K, KX + 5 * K, y + 17 * K - 1, 0)
    rectfill(KX - 5 * K, y + 16 * K, KX - 2 * K, y + 17 * K - 1, 7)
    rectfill(KX + 2 * K, y + 16 * K, KX + 5 * K, y + 17 * K - 1, 7)
    rectfill(KX - 3 * K, y + 24 * K, KX - 2 * K, y + 26 * K, 0)
    rectfill(KX + 3 * K, y + 24 * K, KX + 4 * K, y + 26 * K, 0)
  end
  local s = tostr(deal_no)
  print(s, KX, TY + TH - 10, 7, "center")
end

function draw_table()
  cls(0)
  for p = 1, 4 do rect(pile_x(p), TY, pile_x(p) + CW - 1, TY + TH - 1, 7) end
  for p = 5, 8 do
    local g, x = GHOST[p - 4], pile_x(p)
    if #VIEW[p] < 2 then
      dither(0.5)
      spr(g, x + (CW - g.w) // 2, TY + (TH - g.h) // 2)
      dither()
    end
    rect(x, TY, x + CW - 1, TY + TH - 1, 7)
  end
  draw_king()
  local out, wait = {}, {}
  for p = 1, 16 do
    local A = VIEW[p]
    local m = #A
    if p > 4 and p < 9 then
      for i = m, 1, -1 do
        local v = A[i]
        if DL[v] > 0 then wait[#wait + 1] = v
        elseif X[v] ~= TX[v] or Y[v] ~= TY_[v] or HOV[v] then out[#out + 1] = v
        else card(v, X[v], Y[v], TH, 1) break end
      end
    else
      if m == 0 and p > 8 then
        fillp(0x5a5a)
        rect(pile_x(p), BY, pile_x(p) + CW - 1, BY + min(CH, ROOM) - 1, 7)
        fillp()
      end
      for i = 1, m do
        local v = A[i]
        if DL[v] > 0 then wait[#wait + 1] = v
        elseif X[v] ~= TX[v] or Y[v] ~= TY_[v] or HOV[v] then out[#out + 1] = v
        elseif i < m then strip(v, X[v], Y[v], HS[v], LS[v])
        else card(v, X[v], Y[v], HS[v], LS[v]) end
      end
    end
  end
  for i = 2, #wait do                              -- A card that leaves later is drawn under the others. This insertion sort keeps the order of equal delays, unlike table.sort.
    local v, j = wait[i], i - 1
    while j > 0 and DL[wait[j]] < DL[v] do wait[j + 1] = wait[j] j = j - 1 end
    wait[j + 1] = v
  end
  for i = 1, #wait do
    local v, u = wait[i], wait[i + 1]
    if not u or X[u] ~= X[v] or Y[u] ~= Y[v] then card(v, X[v], Y[v], max(HS[v], FULL + 2), 1) end
  end
  if held then for d in all(held.to) do if d ~= held.to[held.i] then local x, y, h = spot(d.b) outline(x, y, h, true) end end end
  for i = 1, #out do local v = out[i] card(v, X[v], Y[v], max(HS[v], FULL + 1), 1) end
  if held then
    local A = VIEW[HP]
    local a, b = A[#A - HN + 1], A[#A]
    outline(flr(X[a] + 0.5), flr(Y[a] + 0.5), flr(Y[b] - Y[a] + 0.5) + max(HS[b], FULL + 1))
  elseif not moving and state == "play" and #P[cur] > 0 then
    outline(spot(cur))
  end
end

function balloon(a, b)
  local big = TH > 40
  font(big and 2 or 0)
  local lh = big and 17 or 10
  local x, y = pile_x(5) + 1, TY
  local w, h = SW - X0 - x, max(TH, b and 2 * lh + 6 or 0)
  if KING then x = x + 4 w = w - 4 end
  rectfill(x - 5, y, x + w, y + h - 1, 0)
  rrect(x, y, w, h, 4, 7)
  rrect(x + 1, y + 1, w - 2, h - 2, 3, 7)
  if KING then
    rectfill(x, y + h // 2 - 3, x + 1, y + h // 2 + 3, 0)
    line(x + 1, y + h // 2 - 4, x - 5, y + h // 2, 7)
    line(x + 1, y + h // 2 + 4, x - 5, y + h // 2, 7)
  end
  y = y + (h - (b and 2 or 1) * lh) // 2 + 1
  print(a, x + w // 2, y, 7, "center")
  if b then print(b, x + w // 2, y + lh, 7, "center") end
  font(0)
end
