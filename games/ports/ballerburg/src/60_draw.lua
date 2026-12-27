KING_IMG = sprite{
"..#...#...#..",
"..##.###.##..",
"..#########..",
"..#ooooooo#..",
"..#o##o##o#..",
"..#oo#o#oo#..",
".##ooooooo##.",
".#o###o###o#.",
".#o##ooo##o#.",
".#o#######o#.",
"..#o#####o#..",
"...#o###o#...",
"..##oo#oo##..",
".####ooo####.",
".###########.",
".###########."}
SHOUT_IMG = sprite{"###o###", "##ooo##", "#ooooo#", "##ooo##"}
SEAT_IMG = sprite{
".#.............#.",
"###...........###",
".#.............#.",
".#.............#.",
".#.............#.",
".#.............#.",
".#.............#.",
".#.............#.",
".#.............#.",
"###...........###",
"###...........###",
".#.............#.",
".#.............#.",
"#################",
"#################",
".#.............#."}
GUN_ICON = sprite{".........##", ".......####", ".....#####.", "..######...", ".#######...", "##.##.##...", "#..##..#...", "##....##...", ".######...."}
MINE_ICON = sprite{"...###...", "..#.#.#..", "..#####..", "..#.#.#..", "...###...", "...#.#...", "..#####..", "..#...#..", ".#######.", ".#.....#."}
FLAG_ICON = sprite{"#####....", "########.", "######...", "#........", "#........", "#........", "#........", "#........"}
SACK_ICON = sprite{"..#.#..", "...#...", "..###..", ".#####.", "#######", "#######", ".#####."}
BARREL_ICON = sprite{".#####.", "#.....#", "#######", "#.....#", "#######", "#.....#", ".#####."}
BALL_ICON = sprite{"..##...", ".####..", ".####..", "..##...", "..##.##", ".######", ".######", "..##.##"}
STONE_ICON = sprite{"####.####", "####.####", ".........", "##.####.#", "##.####.#", ".........", "####.####", "####.####"}
MAN_ICON = sprite{"..##..", "..##..", ".####.", "######", ".####.", ".#..#.", ".#..#."}
ICONS = {STONE_ICON, MINE_ICON, GUN_ICON, FLAG_ICON, BARREL_ICON, BALL_ICON}

function box(x, y, w, h)
  rectfill(x, y, x + w - 1, y + h - 1, 0)
  rect(x, y, x + w - 1, y + h - 1, 7) rect(x + 2, y + 2, x + w - 3, y + h - 3, 7) rect(x + 1, y + 1, x + w - 2, y + h - 2, 7)
end
function centered(s, x, y) print(s, x - text_width(s) \ 2, y, 7) end
function white(s, x, y) drawmode("paper") print(s, x, y) drawmode() end

local function barrel(x, y, a, dir, back, front, half, c)
  local cx, cy = cos(a / 360) * dir, sin(a / 360)
  local nx, ny = -cy * half, cx * half
  polyfill({x - cx * back + nx, y - cy * back + ny, x + cx * front + nx, y + cy * front + ny, x + cx * front - nx, y + cy * front - ny, x - cx * back - nx, y - cy * back - ny}, c)
end
MAN_IMG = sprite{"..#..", ".###.", "..#..", ".###.", "#.#.#", "..#..", ".#.#.", "#...#"}
FIG = {0,0,15,20,30,20,20,15,10,0,10,-30,18,-18,20,-5,24,-6,20,-25,10,-40,0,-45,-10,-40,-20,-25,-24,-6,-20,-5,-18,-18,-10,-30,-10,0,-20,15,-30,20,-15,20}
function draw_gun(g, n)
  local x, y = axle(g, n)
  local dir = n == 0 and 1 or -1
  sprite_outline(true) spr(MAN_IMG, n == 0 and g.x or g.x + 8, g.y - 7) sprite_outline(false)
  barrel(x, y - 1, g.ang, dir, 3, 8, 2.6, 0)
  barrel(x, y - 1, g.ang, dir, 2, 7, 1.5, 7)
  circfill(x, y, 2, 7) pset(x, y, 0)
end
function draw_king(n)
  if dead[n] then return end
  local c = CASTLES[castle[n]].king
  local x, y = rect_at(n, c[1], c[2], 19, 19)
  spr(SEAT_IMG, x + 1, y + 3)
  spr(KING_IMG, x + 3, y + 2)
  if bubble and bubble.n == n and frame() % 12 < 7 then spr(SHOUT_IMG, x + 6, y + 9) end
end

function pennant(x, y, len)
  local s = wind > 0 and 1 or -1
  local a = min(1.57, s * wind / 15) / 6.2832
  local dx, dy = s * -sin(a) * len, cos(a) * len
  return x + dx, y + dy
end
function draw_flag(n)
  local fl = flag[n]
  if not fl then return end
  line(fl.x, fl.y, fl.x, fl.y - 11, 7)
  if n == me then
    local tx, ty = pennant(fl.x, fl.y - 9, 8)
    if frame() % 20 < 10 then ty += 1 end
    trifill(fl.x, fl.y - 11, fl.x, fl.y - 7, tx, ty, 7)
  end
end

function draw_world()
  camera(camx, 0)
  sheet(WORLD) sspr(0, 0, W, H, 0, 0)
  for n = 0, 1 do
    draw_king(n) draw_flag(n)
    for g in all(guns[n]) do if g.alive then draw_gun(g, n) end end
  end
  local t = trail[me]
  if t and mode ~= "menu" and not over then for i = 1, #t - 1, 2 do rectfill(t[i], t[i + 1], t[i] + 1, t[i + 1] + 1, 7) end end
  if ball then
    circfill(ball.x, ball.y, 3, 0) circfill(ball.x, ball.y, 2, 7)
    if ball.y < -2 then trifill(ball.x - 4, 8, ball.x + 4, 8, ball.x, 2, 7) end
  end
  for s in all(stones) do
    if s.s == 0 then pset(s.x, s.y, 7) else rectfill(s.x, s.y, s.x + s.s, s.y + 1, 7) end
  end
  drawmode("xor") for l in all(lines) do line(l[1], l[2], l[3], l[4]) end drawmode()
end

function say(n, text) bubble = {n = n, text = text, t = 150} end
function draw_bubble()
  if not bubble then return end
  local n = bubble.n
  local w = 96
  local h, rows = textbox_size(bubble.text, w)
  while w > 48 do                             -- Use the narrowest box that keeps the row count, to balance the line lengths.
    local _, r = textbox_size(bubble.text, w - 6)
    if r > rows then break end
    w -= 6
  end
  h += 8
  local c = CASTLES[castle[n]]
  local kx = side_x(n, c.king[1] + 9) - camx
  if kx < 0 or kx >= SCREEN_W then return end
  local top = by[n] - 21 - c.king[2]
  local x = mid(2, kx - (n == 0 and 26 or w - 16), SCREEN_W - w - 12)
  local y = max(2, by[n] - 84 - h)
  if mode == "turn" then y = max(y, 74) end
  y = min(y, top - h - 6)
  trifill(kx - 5, y + h - 1, kx + 7, y + h - 1, kx + 1, top + 3, 0)
  line(kx - 6, y + h, kx, top + 3, 7) line(kx + 8, y + h, kx + 2, top + 3, 7)
  rrectfill(x, y, w + 10, h, 4, 0) rrect(x, y, w + 10, h, 4, 7) rrect(x + 1, y + 1, w + 8, h - 2, 3, 7)
  rectfill(kx - 4, y + h - 2, kx + 6, y + h, 0)
  textbox(bubble.text, x + 5, y + 4, w, "center", 7)
end

PW, PH = 134, 66
function draw_panel()
  local n = me
  local x, y = n == 0 and 3 or SCREEN_W - PW - 3, 3
  local g = guns[n][sel[n]]
  box(x, y, PW, PH)
  rectfill(x + 3, y + 3, x + PW - 4, y + 13, 7)
  white(name_of(n), x + 6, y + 4)
  local s = "round " .. turn \ 2 + 1 .. "/" .. ROUNDS white(s, x + PW - 6 - text_width(s), y + 4)
  local dir = n == 0 and 1 or -1
  local cx, cy = x + 30 + 2 * dir, y + 53
  if g and g.alive then
    clip(x + 4, y + 15, 52, PH - 19)
    local last = last_shot[n]
    if last and last.ang ~= g.ang then
      local c0, s0 = cos(last.ang / 360) * dir, sin(last.ang / 360)
      for i = 9, 30, 3 do pset(cx + c0 * i, cy - 3 + s0 * i, 7) end
    end
    local fig, mx = {}, cx - 17 * dir
    for i = 1, #FIG, 2 do fig[i] = mx + FIG[i] * 0.4 fig[i + 1] = y + 53 + FIG[i + 1] * 0.4 end
    polyfill(fig, 7) circfill(mx, y + 32, 5, 7)
    barrel(cx, cy - 3, g.ang, dir, 8, 21, 5.6, 0) barrel(cx, cy - 3, g.ang, dir, 7, 20, 4.5, 7)
    circfill(cx, cy, 8, 0) circ(cx, cy, 8, 7) circ(cx, cy, 7, 7)
    for i = 0, 3 do local a = i / 8 - g.ang / 720 line(cx - cos(a) * 7, cy - sin(a) * 7, cx + cos(a) * 7, cy + sin(a) * 7, 7) end
    circfill(cx, cy, 2, 7)
    line(x + 4, y + 62, x + 55, y + 62, 7)
    clip()
    font(2)
    trifill(x + 58, y + 23, x + 64, y + 23, x + 61, y + 20, 7) trifill(x + 58, y + 26, x + 64, y + 26, x + 61, y + 29, 7) print(g.ang .. "°", x + 68, y + 16, 7)
    trifill(x + 60, y + 37, x + 60, y + 43, x + 57, y + 40, 7) trifill(x + 62, y + 37, x + 62, y + 43, x + 65, y + 40, 7) print(g.pow, x + 68, y + 32, 7)
    font(0)
    spr(BARREL_ICON, x + 88, y + 37)
    for i = 5, 20 do
      local bx = x + 58 + (i - 5) * 3
      if i <= g.pow then rectfill(bx, y + 52, bx + 1, y + 59, 7) else rectfill(bx, y + 58, bx + 1, y + 59, 7) end
      if last and last.pow == i then trifill(bx - 2, y + 48, bx + 3, y + 48, bx, y + 50, 7) end
    end
  else textbox("no gun", x + 6, y + 30, 90, "center", 7) end
  line(x + 107, y + 14, x + 107, y + PH - 4, 7)
  local px = x + 119
  if flag[n] then
    local s = tostr(abs(wind))
    print(s, px - text_width(s) \ 2, y + 52, 7)
    line(px, y + 50, px, y + 21, 7) line(px + 1, y + 50, px + 1, y + 21, 7)
    local tx, ty = pennant(px, y + 25, 11)
    trifill(px, y + 21, px, y + 29, tx, ty, 7)
  else font(2) print("?", px - 4, y + 26, 7) font(0) end
end

function strip(s)
  local w = text_width(s) + 8
  local x = (SCREEN_W - w) \ 2
  rectfill(x, H - 12, x + w - 1, H - 1, 0)
  print(s, x + 4, H - 11, 7)
end

function draw_market()
  local n = me
  local w, h = 188, 134
  local x, y = (SCREEN_W - w) \ 2, max(2, (H - h) \ 2 - 14)
  box(x, y, w, h)
  rectfill(x + 3, y + 3, x + w - 4, y + 14, 7)
  white("MARKET", x + 7, y + 4)
  local s = tostr(gold[n])
  local gx = x + w - 8 - text_width(s)
  white(s, gx, y + 4) drawmode("paper") spr(SACK_ICON, gx - 10, y + 5) drawmode()
  local have = {"", mine_count(n), gun_count(n) .. "/" .. #guns[n], flag[n] and 1 or 0, powder[n], balls[n]}
  local gain = {"20", "+1", "+1", "+1", "+30", "+2"}
  for i = 1, 8 do
    local ry = y + 17 + (i - 1) * 14
    if i == 8 then ry += 1 line(x + 3, ry - 2, x + w - 4, ry - 2, 7) end
    if i <= 6 then
      local ok = can_buy(n, i)
      spr(ICONS[i], x + 16, ry + 2)
      print(GOODS[i], x + 32, ry + 1, 7)
      print(have[i], x + 98 - text_width(tostr(have[i])), ry + 1, 7)
      print(gain[i], x + 110, ry + 1, 7)
      local p = tostr(price[i]) print(p, x + w - 10 - text_width(p), ry + 1, 7) spr(SACK_ICON, x + w - 40, ry + 2)
      if not ok then line(x + 108, ry + 5, x + w - 8, ry + 5, 7) line(x + 108, ry + 6, x + w - 8, ry + 6, 7) end
    elseif i == 7 then
      spr(MAN_ICON, x + 17, ry + 2)
      print("People " .. people[n], x + 32, ry + 1, 7)
      print("taxes ◄" .. tax[n] .. "%►", x + w - 10 - text_width("taxes ◄" .. tax[n] .. "%►"), ry + 1, 7)
    else print("End the round without a shot", x + 14, ry + 1, 7) end
    if i == row then
      trifill(x + 6, ry + 2, x + 6, ry + 10, x + 11, ry + 6, 7)
      drawmode("xor") rectfill(x + 5, ry, x + w - 6, ry + 11, 7) drawmode()
    end
  end
end

function draw_menu()
  local big = H >= 200 and 3 or 2
  local s = "BALLERBURG"
  text_outline(s, (SCREEN_W - text_width(s) * big) \ 2, 2, 7, big, big)
  if H >= 200 and SCREEN_W >= 300 then text_outline("Eckhard Kruse 1987", (SCREEN_W - 108) \ 2, 32, 7) end
  local w, h = min(128, SCREEN_W \ 2 - 4), 40
  for n = 0, 1 do
    local x, y = n == 0 and 3 or SCREEN_W - w - 3, big == 3 and 46 or 24
    local c = CASTLES[castle[n]]
    if n == side then box(x, y, w, h) else rectfill(x, y, x + w - 1, y + h - 1, 0) rect(x, y, x + w - 1, y + h - 1, 7) end
    if n == side then rectfill(x + 3, y + 3, x + w - 4, y + 13, 7) white(name_of(n), x + 7, y + 4) else print(name_of(n), x + 7, y + 4, 7) end
    print(who[n] == 0 and "a person" or "aims: " .. COMPUTERS[who[n]][2], x + 7, y + 15, 7)
    print("castle " .. castle[n] .. "/6", x + 7, y + 26, 7)
    if n == side then print("▲▼", x + w - 20, y + 26, 7) end
  end
  strip(SCREEN_W >= 300 and "◄► side  ▲▼ castle  Ⓧ who plays  Ⓐ start" or "◄► ▲▼ castle Ⓧ who Ⓐ start")
end

function draw_resume()
  local w, h = 210, 52
  local x, y = (SCREEN_W - w) \ 2, 14
  box(x, y, w, h)
  font(2) centered(name_of(0) .. " - " .. name_of(1), x + w \ 2, y + 7) font(0)
  centered("round " .. turn \ 2 + 1 .. "/" .. ROUNDS, x + w \ 2, y + 24)
  centered("Ⓐ continue   Ⓑ new game", x + w \ 2, y + 37)
end

function draw_over()
  local w, h = 210, 52
  local x, y = (SCREEN_W - w) \ 2, 14
  box(x, y, w, h)
  local l = over.loser
  local s = name_of(1 - l) .. " has won!"
  font(2) centered(s, x + w \ 2, y + 7) font(0)
  local t = over.why == "king" and name_of(l) .. "'s King was hit." or over.why == "people" and name_of(l) .. " has no people left." or name_of(l) .. "'s King gave up."
  if over.why == "rounds" then t = "Last round. Riches: " .. over.worth[1 - l] .. " to " .. over.worth[l] end
  centered(t, x + w \ 2, y + 24)
  centered("Ⓐ new game", x + w \ 2, y + 37)
end
