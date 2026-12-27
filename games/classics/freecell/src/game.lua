function snd_put() sfx{wave = "noise", freq = 2400, ms = 28, vol = 0.22} sfx{wave = "tri", freq = 190, ms = 40, vol = 0.35} end
function snd_lift() sfx{wave = "tri", freq = 420, slide = 160, ms = 45, vol = 0.3} end
function snd_no() sfx{wave = "tri", freq = 150, ms = 90, vol = 0.4} end
function snd_home(v) sfx{wave = "tri", freq = 392 * 2 ^ ((v >> 2) / 12), ms = 110, vol = 0.4, release = 60} end

-- Every move is saved, so that after a restart undo can go back to the initial deal.
function save_head() save_put(0, string.pack("<I4I2I2I2", 0x31434646, deal_no, #hist, wins)) end
function save_move() save_put(12 + #hist * 2, string.pack("<I2", hist[#hist])) save_head() end
LOAD_MAX = 4000                                    -- maximum number of moves replayed in one frame
function load_save()
  local s = save_get(0, 10)
  if not s or #s < 10 then return false end
  local id, no, n, w = string.unpack("<I4I2I2I2", s)
  if id ~= 0x31434646 then return false end
  wins = w
  start(no, true)
  local t = n > 0 and save_get(14, min(n, LOAD_MAX) * 2) or ""
  for i = 1, #t // 2 do
    local m = string.unpack("<I2", t, i * 2 - 1)
    local a, b, k = (m >> 8) + 1, (m >> 4 & 15) + 1, m & 15
    local f = a <= 16 and k > 0 and fits(P, a, b) or 0
    if f == 0 or f ~= k and not (f > k and #P[b] == 0) then break end
    apply(m)
  end
  return true
end

function start(no, quiet)
  deal_no = no
  P, hist, autos, plans, dead = deal_piles(no), {}, {}, {}, {}
  held, cur, sad, say, asked, stuck, state = nil, 9, false, nil, false, false, "play"
  solve_stop()
  thinking, tries = false, 0
  place(P)
  for r = 1, 7 do
    for p = 9, 16 do
      local v = P[p][r]
      if v then
        X[v], Y[v], DL[v] = SW // 2 - CW // 2, TY, quiet and 0 or 1 + ((r - 1) * 8 + p - 9)
      end
    end
  end
  if quiet then return end
  dealing = 60
  save_head()
end

function rest()
  for v = 0, 51 do X[v], Y[v], DL[v] = TX[v], TY_[v], 0 end
  moving, need, dealing = false, true, 0
end

function apply(m)
  transfer(P, (m >> 8) + 1, (m >> 4 & 15) + 1, m & 15)
  local t = {}
  while true do
    local a, b = auto_from(P)
    if not a then break end
    transfer(P, a, b, 1)
    t[#t + 1] = a * 16 + b
  end
  hist[#hist + 1] = m
  autos[#hist] = t
  return t
end

function won() return #P[5] + #P[6] + #P[7] + #P[8] == 52 end

function any_move()
  for a = 1, 16 do for b = 1, 16 do if fits(P, a, b) > 0 then return true end end end
  return false
end

function after_change()
  held = nil
  if #P[cur] == 0 or cur > 4 and cur < 9 then cur = near(cur, cur > 8) or near(cur, true) or near(cur, false) or 9 end
  local n = #hist
  sad, say, asked, stuck = false, nil, false, false
  if won() then
    plans[n] = nil
  elseif not any_move() then
    stuck, sad, say, dead[n] = true, true, {"No moves left", "Ⓨ undo"}, true
  end
  solve_stop()
  thinking, tries = false, 0
end

function do_move(m)
  local n = #hist
  local pl = plans[n]
  local t = apply(m)
  if pl and pl[1][pl[2]] == m then plans[n + 1] = {pl[1], pl[2] + 1} else plans[n + 1] = nil end
  dead[n + 1] = dead[n]
  for i, q in ipairs(t) do
    local H = P[q & 15]
    DL[H[#H]] = 0
  end
  local seen = {}
  for i = #t, 1, -1 do                             -- cards for the same home cell leave in rank order, lowest first
    local h = t[i] & 15
    seen[h] = (seen[h] or 0) + 1
    DL[P[h][#P[h] - seen[h] + 1]] = 6 + i * (#t > 12 and 4 or 7)
  end
  if won() then wins = wins + 1 end
  save_move()
  cur = (m >> 8) + 1
  if #P[cur] == 0 then cur = (m >> 4 & 15) + 1 end
  place(P)
  after_change()
  snd_put()
end

function undo()
  local n = #hist
  if n == 0 then return snd_no() end
  local m, t = hist[n], autos[n]
  for i = #t, 1, -1 do transfer(P, t[i] & 15, t[i] >> 4, 1) end
  transfer(P, (m >> 4 & 15) + 1, (m >> 8) + 1, m & 15)
  hist[n], autos[n], plans[n], dead[n] = nil, nil, nil, nil
  save_head()
  for v = 0, 51 do DL[v] = 0 end
  cur = (m >> 8) + 1
  place(P)
  after_change()
  snd_lift()
end

function near(p, columns)
  local best, bd
  for q = columns and 9 or 1, columns and 16 or 4 do
    if #P[q] > 0 then
      local d = abs(pile_x(q) - pile_x(p))
      if not bd or d < bd then best, bd = q, d end
    end
  end
  return best
end

function step(c, d)
  if d == BTN_UP then return c > 8 and near(c, false) or c end
  if d == BTN_DOWN then return c < 9 and near(c, true) or c end
  local lo, n = c > 8 and 9 or 1, c > 8 and 8 or 4
  local s = d == BTN_LEFT and n - 1 or 1
  local q = c
  repeat q = lo + (q - lo + s) % n until q == c or #P[q] > 0
  return q
end

function places(a)
  local to, best, bs = {}, nil, -1
  local cell
  for b = 1, 16 do
    local k = fits(P, a, b)
    if b < 5 and k > 0 then if cell then k = 0 else cell = b end end
    if b > 8 and #P[b] == 0 and a > 8 then k = min(k, #P[a] - 1) end     -- moving a whole column to an empty column changes nothing
    if k > 0 then
      local s = b < 5 and 100 or b < 9 and 1000 or #P[b] == 0 and (a < 5 and 50 or 20) or 500 + k * 9
      s = s - abs(pile_x(a) - pile_x(b)) / SW
      to[#to + 1] = {b = b, k = k, most = k}
      if s > bs then best, bs = #to, s end
    end
  end
  return to, best
end

function show_held()
  local V, d = {}, held.to[held.i]
  for p = 1, 16 do V[p] = P[p] end
  for p in all({held.a, d.b}) do
    local A = {}
    for i = 1, #P[p] do A[i] = P[p][i] end
    V[p] = A
  end
  transfer(V, held.a, d.b, d.k)
  place(V, d.b, d.k)
end

function lift(a, b, k)
  local to, i = places(a)
  asked = false
  if #to == 0 then
    local v = P[a][#P[a]]
    if v then X[v] = TX[v] + 5 moving = true end
    return snd_no()
  end
  if b then for j, d in ipairs(to) do if d.b == b then i, d.k = j, k end end end
  cur, held = a, {a = a, to = to, i = i}
  show_held()
  snd_lift()
end

function step_held(h, d)
  local n, x = #h.to, h.to[h.i]
  if d == BTN_LEFT then return (h.i - 2) % n + 1 end
  if d == BTN_RIGHT then return h.i % n + 1 end
  if x.b > 8 and x.most > 1 and #P[x.b] == 0 then
    local k = x.k + (d == BTN_UP and -1 or 1)
    if k > 0 and k <= x.most then return h.i, k end
  end
  local best, bd = h.i, nil
  for i = 1, n do
    local b = h.to[i].b
    if (b < 9) == (d == BTN_UP) and (b < 9) ~= (x.b < 9) then
      local w = abs(pile_x(b) - pile_x(x.b))
      if not bd or w < bd then best, bd = i, w end
    end
  end
  return best
end

function hint()
  asked = false
  local n = #hist
  local pl = plans[n]
  if pl then
    local m = pl[1][pl[2]]
    lift((m >> 8) + 1, (m >> 4 & 15) + 1, m & 15)
  elseif dead[n] then
    local k = n
    while k > 0 and not plans[k] do k = k - 1 end
    sad, say, need = true, {"No way to win", dead[0] and "with this deal" or plans[k] and "from here. Ⓨ x " .. n - k or "from here. Ⓨ undo"}, true
    snd_no()
  elseif tries > #WEIGHTS then
    say, need = {"I see no way yet"}, true
  else
    asked, need = true, true
  end
end

WEIGHTS = {{1, 1, 7, 3, 11, 7, 4}, {6, 3, 2, 0, 11, 10, 2}, {0, 3, 2, 1, 10, 4, 2}}
speed = 2
function think()
  local n = #hist
  if plans[n] or dead[n] or tries > #WEIGHTS or state ~= "play" then return end
  if not thinking then
    tries = tries + 1
    local w = WEIGHTS[tries]
    if not w then
      if asked then hint() end
      return
    end
    W_HOME, W_ORDER, W_BREAK, W_BLOCK, W_CELL, W_EMPTY, W_DEPTH = table.unpack(w)
    solve_start(P)
    thinking = true
    return
  end
  local use = stat(1)
  speed = mid(1, speed + (use < 0.6 and 1 or use > 0.8 and -1 or 0), 60)
  local r = solve_step(speed)
  if r == nil then return end
  thinking = false
  if r == false then dead[n] = true elseif r ~= "?" then plans[n] = {r, 1} end
  if asked and r ~= "?" then hint() end
end

function focus_x()
  if held then return pile_x(held.to[held.i].b) + CW // 2 end
  return pile_x(cur) + CW // 2
end

function new_number()
  local n
  repeat n = rndi(32000) + 1 until n ~= 11982 and n ~= deal_no      -- 11982 is the one deal of the 32000 without a solution
  return n
end

MENU = {"Continue", "New deal", "Same deal again", "Deal number"}
function menu_update()
  local d = (btnp(BTN_DOWN, 18, 6) and 1 or 0) - (btnp(BTN_UP, 18, 6) and 1 or 0)
  if d ~= 0 then mi, sure, need = (mi - 1 + d) % #MENU + 1, false, true end
  if btnp(BTN_B, -1) or btnp(BTN_START, -1) then state, need = "play", true return end
  if not btnp(BTN_A, -1) then return end
  need = true
  if mi == 1 then state = "play" return end
  if mi == 4 then
    typing = kbd_open("Deal 1-32000", "", 5, KBD_DIGITS)
    return
  end
  if #hist > 0 and not won() and not sure then sure = true return end
  start(mi == 2 and new_number() or deal_no)
end

function play_update()
  local press = btnp(BTN_A, -1) or btnp(BTN_B, -1) or btnp(BTN_X, -1) or btnp(BTN_Y, -1) or btnp(BTN_START, -1)
  if say and (press or btnp(BTN_LEFT) or btnp(BTN_RIGHT) or btnp(BTN_UP) or btnp(BTN_DOWN)) and not stuck then say, sad, need = nil, false, true end
  if btnp(BTN_START, -1) then
    held = nil
    place(P)
    state, mi, sure = "menu", 1, false
    return
  end
  if press and dealing > 0 then rest() end
  for d = BTN_LEFT, BTN_DOWN do
    if btnp(d, 18, 6) then
      if held then
        local i, k = step_held(held, d)
        if i ~= held.i or k then
          held.i = i
          if k then held.to[i].k = k end
          show_held()
        end
      else
        cur, need = step(cur, d), true
      end
    end
  end
  if btnp(BTN_A, -1) then
    if held then
      local d = held.to[held.i]
      do_move((held.a - 1) * 256 + (d.b - 1) * 16 + d.k)
    else
      lift(cur)
    end
  elseif btnp(BTN_B, -1) or btnp(BTN_Y, -1) and held then
    if held then held = nil place(P) snd_put() end
    asked, need = false, true
  elseif btnp(BTN_Y, -1) then
    undo()
  elseif btnp(BTN_X, -1) then
    if held then held = nil place(P) end
    hint()
  end
end

function _init()
  tt, wins, dealing, state = 0, 0, 0, "play"
  layout()
  texticons()
  if K == 2 then set_fps(30) end
  if load_save() then
    place(P)
    rest()
    after_change()
  else
    start(FIRST_DEAL)
    say = {SW < 300 and "Ⓐ lift, put down" or "Ⓐ lift, Ⓐ put down", "Ⓧ hint   Ⓨ undo"}
  end
end

function _update60()
  tt = tt + 1
  if typing then
    local r = kbd()
    if r == nil then return end
    typing, need = false, true
    local n = r and tonum(r)
    if n and n >= 1 and n <= 32000 then start(flr(n)) elseif r and r ~= "" then state, say = "play", {"Deals 1 to 32000"} end
    return
  end
  if moving then
    fly()
    if dealing > 0 and dealing % 4 == 0 then sfx{wave = "noise", freq = 3000, ms = 14, vol = 0.14} end
  end
  dealing = max(0, dealing - 1)
  if state == "menu" then return menu_update() end
  if state == "won" then
    if btnp(BTN_A, -1) then start(new_number()) elseif btnp(BTN_START, -1) then state, mi, sure, need = "menu", 2, false, true end
    if tt % 40 == 0 and tt - wt < 600 then emit("confetti", 20 + rnd(SW - 40), 10, 14) end
    need = need or tt - wt < 700
    return
  end
  if won() then
    if not moving then
      state, wt, need = "won", tt, true
      jingle("win")
    end
    return
  end
  play_update()
  if not moving and not need then think() end
  if asked and tt % 20 == 0 then need = true end
end

function menu_draw()
  local big = CW > 40
  font(big and 2 or 0)
  local lh, w = big and 20 or 13, 0
  local l = {}
  for i, s in ipairs(MENU) do
    if i == 4 then s = "Deal number " .. deal_no end
    if i == mi and sure then s = "Press Ⓐ again" end
    l[i] = s
    w = max(w, text_width(s))
  end
  w = w + 28
  local h = #l * lh + 8 + (wins > 0 and 14 or 0)
  local x, y = (SW - w) // 2, (SH - h) // 2
  rectfill(x - 3, y - 3, x + w + 2, y + h + 2, 0)
  rect(x - 1, y - 1, x + w, y + h, 7)
  rect(x, y, x + w - 1, y + h - 1, 7)
  for i, s in ipairs(l) do
    local ly = y + 4 + (i - 1) * lh
    if i == mi then rectfill(x + 3, ly, x + w - 4, ly + lh - 1, 7) end
    print(s, x + w // 2, ly + 2, i == mi and 0 or 7, "center")
  end
  font(0)
  if wins > 0 then
    local s = "Deals won: " .. wins
    print(s, x + w // 2, y + h - 14, 7, "center")
  end
end

function won_draw()
  cls(0)
  local k = SH < 200 and 3 or 4
  local bob = flr(abs(sin((tt - wt) / 60)) * 5)
  rspr(FACE[3], SW // 2, 8 + 31 * k // 2 + 5 - bob, 0, (tt - wt) // 60 % 2 == 0 and k / K or {-k / K, k / K})
  local x, y = SW // 2 - k // 2, 13 + 23 * k - bob
  rectfill(x - 4 * k, y, x + 5 * k - 1, y + k - 1, 0)
  rectfill(x - 5 * k, y - k, x - 4 * k - 1, y - 1, 0)
  rectfill(x + 5 * k, y - k, x + 6 * k - 1, y - 1, 0)
  y = 8 + 31 * k + 12
  font(2)
  for s in all({"Deal " .. deal_no .. " solved", #hist .. " moves", "Ⓐ new deal"}) do
    print(s, SW // 2, y, 7, "center")
    y = y + (SH < 200 and 16 or 22)
  end
  font(0)
end

function _draw()
  if not need then return end
  need = false
  if state == "won" then return won_draw() end
  draw_table()
  if state == "menu" then menu_draw()
  elseif asked then balloon(sub("Thinking...", 1, 8 + tt // 20 % 4) .. sub("   ", 1, 3 - tt // 20 % 4))
  elseif held and HP > 8 and held.to[held.i].most > 1 and #P[HP] == 0 then balloon(held.to[held.i].k .. " of " .. held.to[held.i].most .. " cards", "↕ fewer, more")
  elseif say and not held and dealing == 0 then balloon(say[1], say[2]) end
end
