gold, powder, balls, people, tax, by, castle, guns, sel, flag, mines, dead = {}, {}, {}, {}, {}, {}, {[0] = 1, 2}, {[0] = {}, {}}, {}, {}, {[0] = {}, {}}, {}
who = {[0] = 0, 3}                            -- 0 is a person, 1 to 7 are computer players.
visits, streak, seen, last_line, trail, last_shot = {}, {}, {}, {}, {}, {}
NAMES = {[0] = "Hugo", "Emil"}
COMPUTERS = {{"Tölpel", "any stone"}, {"Dummel", "gold, stores"}, {"Brubbel", "gold, guns"}, {"Wusel", "everything"}, {"Brösel", "guns"}, {"Toffel", "mines, guns"}, {"Rüpel", "only the King"}}
GOODS = {"Stones", "Mine", "Gun", "Flag", "Powder", "Balls"}
START_PRICE = {200, 500, 400, 150, 50, 50}
MIN_PRICE = {98, 347, 302, 102, 30, 29}
MAX_PRICE = {302, 707, 498, 200, 89, 91}
PRICE_STEP = {10, 50, 50, 20, 10, 10}
ROUNDS = 50

function name_of(n) return who[n] == 0 and NAMES[n] or COMPUTERS[who[n]][1] end

function new_match()
  wind, turn, over, price = rndi(60) - 30, 0, nil, {}
  for n = 0, 1 do tax[n], visits[n], streak[n], seen[n], last_line[n], trail[n], last_shot[n], dead[n] = 20, 0, 0, false, nil, nil, nil, false end
  for i = 1, 6 do price[i] = START_PRICE[i] * (95 + rndi(11)) \ 100 end
end

function begin_turn()
  me = turn % 2
  seen[me] = false
  wind = idiv(wind * 9, 10) + rndi(12) - 6
  if not guns[me][sel[me]].alive then next_gun() end
end
function next_gun()
  local g = guns[me]
  for i = 1, #g do
    local k = (sel[me] - 1 + i) % #g + 1
    if g[k].alive then sel[me] = k return end
  end
end

function end_turn()
  local n = me
  if not seen[n] then streak[n] = 0 end
  local j = tax[n]
  gold[n] += idiv(people[n] * (j > 65 and 130 - j or j), 150 - rndi(50))
  people[n] = people[n] * (95 + rndi(11)) \ 100 + idiv((21 - j + rndi(9)) * (8 + rndi(5)), 20)
  if people[n] < 0 then people[n] = 0 over = over or {loser = n, why = "people"} end
  for i = 0, 4 do if mines[n][i] then gold[n] += 40 + rndi(31) end end
  for i = 1, 6 do
    price[i] = mid(MIN_PRICE[i], price[i] + PRICE_STEP[i] * rndi(99) \ 98 - PRICE_STEP[i] \ 2, MAX_PRICE[i])
  end
  gold[n] = max(0, gold[n])
  draw_store(n, 1)
  turn += 1
  local e = turn % 2
  if not over and gun_count(e) == 0 and gun_count(n) > 0 and people[e] < CASTLES[castle[e]].start[4] and gold[e] < price[3] \ 3 and mine_count(e) == 0 then
    over = {loser = e, why = "gave up"}
  end
  if not over and turn \ 2 >= ROUNDS then
    local a, b = worth(0), worth(1)
    over = {loser = b < a and 1 or 0, why = "rounds", worth = {[0] = a, b}}
  end
end
function worth(n)
  return gold[n] + powder[n] * price[5] \ 30 + balls[n] * price[6] \ 2 + (flag[n] and price[4] or 0) + people[n] * 4 + mine_count(n) * price[2] + gun_count(n) * price[3]
end

function free_gun_place(n)
  sheet(WORLD)
  for i, g in ipairs(guns[n]) do
    if not g.alive then
      local ok, c = true, CASTLES[castle[n]].guns[i]
      for a = 1, 6 do if sget(side_x(n, c[1] + 3 + a), by[n] - c[2] - a) == 7 then ok = false end end
      if ok then return i end
    end
  end
end
function can_buy(n, i)
  if gold[n] < price[i] then return false end
  if i == 2 then local t = mine_count(n) return t < 5 and CASTLES[castle[n]].ow + t * 30 <= 265 end
  if i == 3 then return free_gun_place(n) ~= nil end
  if i == 4 then return not flag[n] end
  return true
end
function buy(n, i)
  gold[n] -= price[i]
  if i == 2 then build_mine(n)
  elseif i == 3 then local k = free_gun_place(n) guns[n][k] = new_gun(n, CASTLES[castle[n]].guns[k]) sel[n] = k
  elseif i == 4 then local c = CASTLES[castle[n]].flag flag[n] = {x = side_x(n, c[1]), y = by[n] - c[2]}
  elseif i == 5 then powder[n] += 30
  elseif i == 6 then balls[n] += 2 end
  draw_stores(n)
end

function audience(n)
  local line
  if rndi(20) == 0 or seen[n] or streak[n] > 9 then line = KING[15]
  else
    local k, t, c = gun_count(n), mine_count(n), CASTLES[castle[n]]
    local s = {rndi(2) == 1 and 0 or 10, rndi(2) == 1 and 12 or 6}
    if rndi(2) == 1 then add(s, 14) end
    if gold[n] > price[2] and t < 3 then add(s, 5) end
    if tax[n] > 40 and people[n] < c.start[4] or tax[n] > 70 then add(s, 3) end
    if not flag[n] then add(s, 9) end
    if gold[n] > c.start[1] and people[n] > c.start[4] and k > 1 then s[2] = t < 2 and 1 or 2 end
    if t > 2 then add(s, 2) end
    if k < 1 and gold[n] < price[3] then add(s, 4) end
    if streak[n] > 4 then add(s, 7) add(s, 7) add(s, 7) end
    if streak[n] > 6 or rndi(8) == 0 and visits[n] > 8 then add(s, 8) add(s, 8) end
    if turn < 4 then s = {s[1], 11, 11, 11} end
    local j
    repeat
      j = rnd(s)
      if j == last_line[n] then add(s, 13) add(s, 13) end
    until j ~= last_line[n]
    last_line[n] = j
    line = split(KING[j], "#", false)
    line = #line > 1 and line[1] .. visits[n] .. line[2] or KING[j]
  end
  seen[n] = true visits[n] += 1 streak[n] = min(streak[n] + 1, 15)
  say(n, line)
end

function computer_turn(n)
  local w, e = who[n] - 1, 1 - n
  tax[n] = 16
  if powder[n] < 20 and gold[n] >= price[5] then powder[n] += 30 gold[n] -= price[5] end
  if balls[n] == 0 and gold[n] >= price[6] then balls[n] += 2 gold[n] -= price[6] end
  if gun_count(n) == 0 and gold[n] >= price[3] then guns[n][1] = new_gun(n, CASTLES[castle[n]].guns[1]) gold[n] -= price[3] end
  if w > 2 and gold[n] >= price[2] and not (mines[n][0] and mines[n][1] and mines[n][2]) then gold[n] -= price[2] build_mine(n) end
  draw_stores(n)
  if gun_count(n) == 0 or powder[n] < 20 or balls[n] == 0 then return nil end
  local i
  repeat i = rndi(1, #guns[n]) until guns[n][i].alive

  local c, tx, ty = CASTLES[castle[e]], nil, by[e]
  tx = side_x(e, rndi(edge(e)))
  local function at_king() tx = side_x(e, c.king[1] + 9) ty = by[e] - c.king[2] - 4 end
  local function at_gun()
    if gun_count(e) > 0 then
      local k repeat k = rndi(1, #guns[e]) until guns[e][k].alive
      tx, ty = guns[e][k].x + 6, guns[e][k].y
    end
  end
  local function at_store(s) local r = c[STORES[s].key] tx = side_x(e, r[1] + r[3] * STORES[s].cw / 2) ty = by[e] - r[2] end
  local function at_gold() if gold[e] > 100 then at_store(1) end end
  local function at_stores() if balls[e] > 0 or powder[e] > 19 then at_store(2 + rndi(2)) end end
  local function at_mine() for k = 0, 4 do local m = mines[e][k] if m then tx, ty = m.x + 9, m.y - 7 return end end end
  local t = rndi(100)
  if w > 0 then at_king() end
  if w == 1 then if t < 30 then at_gold() end if t > 60 then at_stores() end
  elseif w == 2 then at_gun() if t < 90 then at_gold() end
  elseif w == 3 then
    if t < 50 then at_gun() elseif t < 70 then at_gold() elseif t < 90 then at_stores() end
    if rndi(3) == 0 then at_mine() end
  elseif w == 4 then at_gun()
  elseif w == 5 then at_gun() if t < 90 then at_mine() end end

  local g = guns[n][i]
  local mx, my = muzzle(g, n)
  t = 49 - difficulty() * 16
  local y, x = (my - ty) / U, abs((mx - tx) / U - t \ 2 + rndi(t))
  local wd, vx, vy, x2 = n == 1 and -wind or wind, 0.5, 0.0, -1.0
  while vx < 7 and (x2 < x or vy / 3.5 > vx) do
    vx += 0.4
    local v, k, half = vx, 0, idiv(wd, 2)
    x2 = 0
    while v > 0 and x2 < x do x2 += v v += (half - v) / 5000 k += 1 end
    vy = y / k + 0.5 * GRAV * k
    yield()
  end
  local a = atan2(vx, -vy) if a > 0.5 then a -= 1 end
  return i, n == 1 and -vx or vx, vy, flr(a * 360), flr(4 * vx / cos(a) - 1.6)
end

function muzzle(g, n) return g.x + (n == 0 and 11.6 or 0.4), g.y - 8 end      -- The muzzle is one pixel out and up because the walls are rounded to screen pixels.
function shot_speed(g, n)
  local v = 0.4 + 0.25 * g.pow
  return v * cos(g.ang / 360) * (n == 0 and 1 or -1), -v * sin(g.ang / 360)
end
