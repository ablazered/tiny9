-- name: Crazy Eights
-- id: crazy-eights
-- how: Match top card's suit or rank
--   8 is wild: pick a suit
--   No match: Ⓑ draws
--   Drawn card fits: play or pass
--   First to 100 points wins
-- controls: left/right=pick card A=play or choose suit B=draw or pass
-- screen: min 384x168
-- hook: every 8 played opens a big suit chooser, and the chosen suit sits in a solid box on the table for both sides to see

TARGET = 100
RANKS = split("A,2,3,4,5,6,7,8,9,10,J,Q,K", ",", false)
SUITN = {"HEARTS", "DIAMONDS", "CLUBS", "SPADES"}
state, tt, best, fly, msg = "title", 0, 0, nil, ""
stock, discard, hand, cpu = {}, {}, {}, {}

function layout()
  SW, SH = width(), height()
  local cx = SW // 2
  CH = min(60, (SH - 82) // 3)
  CW = CH * 34 // 48
  K = max(1, CW // 17)
  CY = 14
  PY = CY + CH + 6
  LY = PY + CH + 6
  MY = LY + 14
  HY = SH - CH - 6
  DX, PX, BX, BW = cx - 90, cx - 10, cx + 56, 2 * CW + 2
end

function burst(k, n)
  emit(k, PX + CW / 2, PY + CH / 2, n)
  if k == "sparks" then shake(2, 6) end
end
function fade(k, f) transition(k, 20, f) end

-- A card is suit * 16 + rank.
function value(c)
  local r = c % 16
  return r == 8 and 50 or r >= 11 and 10 or r
end
function cname(c) return RANKS[c % 16] .. " of " .. SUITN[c // 16] end
function playable(c) return c % 16 == 8 or c // 16 == cur_suit or c % 16 == discard[#discard] % 16 end

function scan(h, s)
  local p, v, n = 0, 0, 0
  for c in all(h) do
    if playable(c) then p += 1 end
    v += value(c)
    if c % 16 ~= 8 and c // 16 == s then n += 1 end
  end
  return p, v, n
end

function draw_one(h)
  if #stock == 0 and #discard > 1 then
    stock, discard = discard, {deli(discard)}
    shuffle(stock)
  end
  local c = deli(stock)
  if c and h then add(h, c) end
  return c
end

function start_round()
  rnum += 1
  stock, discard, hand, cpu = {}, {}, {}, {}
  for s = 1, 4 do
    for r = 1, 13 do add(stock, s * 16 + r) end
  end
  shuffle(stock)
  for i = 1, 7 do
    draw_one(hand)
    draw_one(cpu)
  end
  table.sort(hand)
  local st = draw_one()
  add(discard, st)
  cur_suit, called8 = st // 16, false
  turn = rnum % 2 == 1 and "you" or "cpu"
  sel, drew, consec, cpu_t, round_t, fly = 1, false, 0, 0, 0, nil
  msg = "Start: " .. cname(st)
  state = "play"
end

function new_match()
  py, pc, rnum = 0, 0, 0
  start_round()
end

function finish(w, gain, blocked)
  rwin, rgain, rblock = w, gain or 0, blocked or false
  if w == "you" then py += rgain end
  if w == "cpu" then pc += rgain end
  if py > best then
    best = py
    dset(0, best)
  end
  round_t, state = 0, "round"
  if w == "you" then
    sfx("win")
    popup("+" .. rgain, SW - 30, 28, 40, 1)
  elseif w == "cpu" then
    sfx("lose")
    shake(3, 8)
  end
  if py >= TARGET or pc >= TARGET then
    state, over_t = "over", 0
    jingle(py >= TARGET and "win" or "lose")
  end
end

function pass_turn(next)
  turn, cpu_t = next, 0
  if #stock == 0 and consec >= 2 then
    local hv, cv = select(2, scan(hand)), select(2, scan(cpu))
    if hv < cv then return finish("you", cv - hv, true) end
    if cv < hv then return finish("cpu", hv - cv, true) end
    return finish(nil, 0, true)
  end
end

function you_play(i)
  local c = hand[i]
  if not playable(c) then
    msg = "No match: Ⓑ draws"
    sfx("blip")
    return
  end
  del(hand, c)
  add(discard, c)
  drew, consec, sel = false, 0, min(sel, #hand)
  burst("dust", 6)
  sfx("click")
  if #hand == 0 then return finish("you", select(2, scan(cpu))) end
  if c % 16 == 8 then
    state, suit_sel, msg = "suit", cur_suit, "An 8! Choose a suit"
    burst("sparks", 8)
    return
  end
  cur_suit, called8, msg = c // 16, false, "You play " .. cname(c)
  pass_turn("cpu")
end

function human_draw()
  if drew then
    drew, msg = false, "You pass."
    consec += 1
    pass_turn("cpu")
  elseif scan(hand) > 0 then
    msg = "You have a match"
    sfx("blip")
  else
    local c = draw_one(hand)
    if c then
      consec = 0
      table.sort(hand)
      sfx("pickup")
      if playable(c) then
        drew = true
        for i = 1, #hand do
          if hand[i] == c then sel = i end
        end
        msg = "Drew " .. cname(c) .. ": play or Ⓑ"
        return
      end
      msg = "Drew " .. cname(c) .. ". No match."
    else
      consec += 1
      msg = "Pile empty: you pass"
    end
    pass_turn("cpu")
  end
end

function cpu_step()
  local pick, bs = nil, -1
  for c in all(cpu) do
    if playable(c) then
      local sc = c % 16 == 8 and 0 or (select(3, scan(cpu, c // 16)) * 3 + value(c) / 10)
      if sc > bs then pick, bs = c, sc end
    end
  end
  if pick then
    del(cpu, pick)
    add(discard, pick)
    fly, consec, sel = {c = pick, t = 0}, 0, min(sel, #hand)
    sfx("click")
    if #cpu == 0 then return finish("cpu", select(2, scan(hand))) end
    if pick % 16 == 8 then
      local bn = -1
      for s = 1, 4 do
        local n = select(3, scan(cpu, s))
        if n > bn then cur_suit, bn = s, n end
      end
      called8 = true
      msg = "CPU calls " .. SUITN[cur_suit]
      burst("sparks", 8)
    else
      cur_suit, called8, msg = pick // 16, false, "CPU plays " .. cname(pick)
    end
    pass_turn("you")
  else
    local c = draw_one(cpu)
    if c then
      consec = 0
      if playable(c) then
        msg, cpu_t = "CPU draws a card.", 0
        return
      end
      msg, turn = "CPU draws and passes.", "you"
    else
      consec += 1
      msg = "CPU passes."
      pass_turn("you")
    end
  end
end

function _init()
  layout()
  best = dget(0)
  title_t = 0
end

function _update()
  tt += 1
  if fly then
    fly.t += 1
    if fly.t >= 12 then
      popup("+1", PX + CW, PY, 28, 1)
      burst("dust", 5)
      fly = nil
    end
  end
  local go = btnp(4) and not transitioning()
  if state == "title" then
    title_t += 1
    if title_t > 20 and go then
      jingle("start")
      fade("iris", new_match)
    end
  elseif state == "round" then
    round_t += 1
    if round_t > 20 and go then fade("wipe", start_round) end
  elseif state == "over" then
    over_t += 1
    if over_t > 15 and go then fade("fade", new_match) end
  elseif state == "suit" then
    suit_sel = mid(1, suit_sel + (btnp(1) and 1 or 0) - (btnp(0) and 1 or 0), 4)
    if btnp(4) then
      cur_suit, called8, msg, state = suit_sel, true, "You call " .. SUITN[suit_sel], "play"
      sfx("powerup")
      pass_turn("cpu")
    end
  elseif turn == "you" then
    sel = mid(1, sel + (btnp(1) and 1 or 0) - (btnp(0) and 1 or 0), #hand)
    if btnp(4) and #hand > 0 then you_play(sel) end
    if btnp(5) and turn == "you" and state == "play" then human_draw() end
  elseif fly == nil then
    cpu_t += 1
    if cpu_t >= 24 then
      cpu_t = 0
      cpu_step()
    end
  end
end

function ctext(s, y)
  print(s, SW // 2, y, 7, "center")
end

function pip(s, x, y, k, c)
  if s == 1 then
    circfill(x - 2 * k, y - k, 2 * k, c)
    circfill(x + 2 * k, y - k, 2 * k, c)
    trifill(x - 4 * k, y, x + 4 * k, y, x, y + 5 * k, c)
  elseif s == 2 then
    polyfill({x, y - 5 * k, x + 4 * k, y, x, y + 5 * k, x - 4 * k, y}, c)
  else
    if s == 3 then circfill(x, y - 2 * k, 2 * k, c) else trifill(x - 4 * k, y + k, x + 4 * k, y + k, x, y - 5 * k, c) end
    circfill(x - 2 * k, y + 2 * k, 2 * k, c)
    circfill(x + 2 * k, y + 2 * k, 2 * k, c)
    rectfill(x - k, y + k, x + k, y + 5 * k, c)
  end
end

function draw_card(c, x, y)
  rectfill(x, y, x + CW - 1, y + CH - 1, 0)
  rect(x, y, x + CW - 1, y + CH - 1, 7)
  print(RANKS[c % 16], x + 3, y + 3, 7)
  pip(c // 16, x + CW // 2, y + max(CH * 27 // 48, 13 + 5 * K), K, 7)   -- The minimum y keeps the pip below the rank on small cards.
end

function draw_back(x, y, w, h)
  rectfill(x, y, x + w - 1, y + h - 1, 0)
  rect(x, y, x + w - 1, y + h - 1, 7)
  rect(x + 2, y + 2, x + w - 3, y + h - 3, 7)
  for k = y + 5, y + h - 6, 4 do line(x + 4, k, x + w - 5, k, 7) end
end

function draw_table()
  print("CPU " .. pc, 8, 4, 7)
  print("YOU " .. py, SW - 8, 4, 7, "right")
  ctext("ROUND " .. rnum .. "  FIRST TO " .. TARGET, 4)
  local n = #cpu
  local sp = n > 1 and min(22 * CW / 34, (SW - 80) / (n - 1)) or 0
  local x0 = (SW - (CW + (n - 1) * sp)) / 2
  for i = 1, n do draw_back(x0 + (i - 1) * sp, CY, CW, CH) end
  if #stock > 0 then draw_back(DX, PY, CW, CH) else rect(DX, PY, DX + CW - 1, PY + CH - 1, 7) end
  print("DRAW " .. #stock, DX - 6, LY, 7)
  print("PLAYED", PX - 4, LY, 7)
  if #discard > 0 and fly == nil then draw_card(discard[#discard], PX, PY) end
  rectfill(BX, PY, BX + BW - 1, PY + CH - 1, called8 and 7 or 0)
  rect(BX, PY, BX + BW - 1, PY + CH - 1, 7)
  pip(cur_suit, BX + BW // 2, PY + CH // 2, K + 1, called8 and 0 or 7)
  local nm = SUITN[cur_suit]
  print(nm, BX + BW // 2, LY, 7, "center")
  if msg ~= "" then ctext(msg, MY) end
  ctext(turn == "you" and "YOUR TURN" or "CPU IS THINKING", MY + 12)
  local m = #hand
  if m > 0 then
    sp = m > 1 and min(CW + 3, (SW - 60) / (m - 1)) or 0
    x0 = (SW - (CW + (m - 1) * sp)) / 2
    for i = 1, m do
      if i ~= sel then draw_card(hand[i], x0 + (i - 1) * sp, HY) end
    end
    local sx = x0 + (sel - 1) * sp
    rectfill(sx - 2, HY - 6, sx + CW + 1, HY + CH - 3, 0)
    rect(sx - 2, HY - 6, sx + CW + 1, HY + CH - 3, 7)
    draw_card(hand[sel], sx, HY - 4)
    if turn == "you" and state == "play" then trifill(sx + CW / 2 - 5, HY - 14, sx + CW / 2 + 5, HY - 14, sx + CW / 2, HY - 8, 7) end
  end
end

function panel(lines, prompt, ready)
  local lh = SH < 200 and 12 or 16
  local h = lh * (#lines + 1) + 22
  local w = 240
  local x, y = (SW - w) // 2, max(2, min((SH - h) // 2, HY - 12 - h))
  rectfill(0, 0, SW - 1, HY - 10, 0)
  rectfill(x, y, x + w - 1, y + h - 1, 0)
  rect(x, y, x + w - 1, y + h - 1, 7)
  y += 10
  for i, s in ipairs(lines) do ctext(s, y + (i - 1) * lh) end
  if ready and tt % 30 < 20 then ctext(prompt, y + #lines * lh + 4) end
  return y, lh
end

function _draw()
  cls(0)
  if state == "title" then
    local q = SH / 240
    local name, sc = "CRAZY EIGHTS", SH >= 200 and 3 or 2
    text_scaled(name, (SW - sc * text_width(name)) // 2, flr(34 * q), sc, 7)
    local ys, gap = {12, 2, 2, 12}, CW + 4
    local x0 = (SW - (CW + 3 * gap)) / 2
    for i, c in ipairs{24, 49, 77, 37} do
      draw_card(c, x0 + (i - 1) * gap, flr(110 * q) + ys[i] + sin(tt / 45 + i * 0.25) * 6)
    end
    ctext("BEST " .. best, flr(178 * q))
    if title_t > 20 and tt % 30 < 20 then ctext("PRESS A", flr(206 * q)) end
    return
  end
  draw_table()
  if fly then
    local p = fly.t / 12
    local x, y = lerp(SW / 2, PX, p), lerp(CY, PY, p)
    if fly.t < 4 then rectfill(x - 4, y - 4, x + CW + 3, y + CH + 3, 7) end
    draw_card(fly.c, x, y)
  end
  if state == "suit" then
    local y, lh = panel(SH < 200 and {"CHOOSE A SUIT", "", "", "", "", "◄ ► pick  Ⓐ call"} or {"CHOOSE A SUIT", "", "", "", "◄ ► pick  Ⓐ call"})
    local k = 4
    for s = 1, 4 do
      local x, yy = SW / 2 + (s - 2.5) * 50, y + (9 + (SH < 200 and 5 or 4) * lh) // 2
      pip(s, x, yy, k, 7)
      if s == suit_sel and tt % 8 < 5 then
        rect(x - 5.5 * k, yy - 5.5 * k - 1, x + 5.5 * k, yy + 6 * k, 7)
        rect(x - 5.5 * k + 1, yy - 5.5 * k, x + 5.5 * k - 1, yy + 6 * k - 1, 7)
      end
    end
  end
  if state == "round" then
    panel({rwin == "you" and "YOU WON THE ROUND" or rwin == "cpu" and "CPU WON THE ROUND" or "NOBODY SCORES",
      rblock and "blocked: lowest wins" or "went out",
      "+" .. rgain .. " points", "YOU " .. py .. "   CPU " .. pc}, "Ⓐ next round", round_t > 20)
  end
  if state == "over" then
    panel({py >= TARGET and "YOU WIN THE MATCH!" or "CPU WINS THE MATCH", "YOU " .. py .. "   CPU " .. pc, "BEST " .. best}, "Ⓐ play again", over_t > 15)
  end
end
