-- Positions are in screen pixels, speeds in original units. One original pixel is U screen pixels.
U = 0.625
GRAV = 0.02
WORLD, WALLS, ROCK, TMP = 1, 2, 3, 0                -- WALLS: bricks above, roof tiles below, 112x80 each

function side_x(n, x) return n == 0 and x or W - 1 - x end
function rect_at(n, x, y, w, h) return n == 0 and x or W - x - w, by[n] - y - h + 1 end
function edge(n) return CASTLES[castle[n]].w end

function make_textures()
  sheet(WALLS, 112, 160) target(WALLS) cls(7)
  for r = 0, 19 do
    local y = 79 - r * 4
    line(0, y - 3, 111, y - 3, 0)
    for x = (r % 2) * 4 + 2, 111, 8 do line(x, y - 2, x, y, 0) end
  end
  for r = 0, 26 do
    for x = (r % 2) * 2, 111, 4 do rectfill(x, 158 - r * 3, x, 159 - r * 3, 0) end
  end
  sheet(ROCK, W, H) target(ROCK) cls(7)
  for y = 1, H - 1, 2 do
    for x = rndi(8), W - 1, 8 do pset(x, y, 0) end
  end
  target()
end

local function flat(shape, n)
  local p = {}
  for i = 1, #shape, 2 do p[i] = n == 0 and shape[i] or 111 - shape[i] p[i + 1] = 79 - shape[i + 1] end
  return p
end

local function wall(n, shape, texture)
  local p = flat(shape, n)
  sheet(TMP, 112, 80) target(TMP) cls(0) polyfill(p, 7) poly(p, 7)
  target() sheet(TMP) sheetop("and", 0, texture, 112, 80, 0, 0, WALLS)
  target(TMP) poly(p, 7)
  target(WORLD) sheet(TMP) sspr(0, 0, 112, 80, n == 0 and 0 or W - 112, by[n] - 79)
  target()
end

function draw_king_room(n)
  local c = CASTLES[castle[n]].king
  local x, y = rect_at(n, c[1], c[2], 19, 19)
  target(WORLD) rectfill(x, y, x + 18, y + 18, 0) target()
end

STORES = {
  {key = "gold", per = 150, cw = 4, ch = 7, img = sprite{"#.#.", ".#..", "###.", "###.", "###.", "###."}},
  {key = "powder", per = 30, cw = 6, ch = 7, img = sprite{".###..", "#...#.", "#####.", "#...#.", "#####.", ".###.."}},
  {key = "balls", per = 1, cw = 4, ch = 4, img = sprite{"###.", "###.", "###."}},
}
function draw_store(n, k)
  local s = STORES[k] local r = CASTLES[castle[n]][s.key]
  local own = ({gold, powder, balls})[k]
  local count, room = (own[n] + s.per - 1) \ s.per, r[3] * r[4]
  if count > room then own[n] = room * s.per count = room end
  local w, h = r[3] * s.cw + 1, r[4] * s.ch + 1
  local x, y = rect_at(n, r[1], r[2], w, h)
  target(WORLD) rectfill(x, y, x + w - 1, y + h - 1, 0)
  for i = 0, count - 1 do
    local cx = i % r[3] if n == 1 then cx = r[3] - 1 - cx end
    spr(s.img, x + 1 + cx * s.cw, y + h - (i \ r[3] + 1) * s.ch)
  end
  target()
end
function draw_stores(n) for k = 1, 3 do draw_store(n, k) end end

function build_castle(n)
  local c = CASTLES[castle[n]]
  gold[n], powder[n], balls[n], people[n] = unpack(c.start)
  for p in all(c.walls) do wall(n, p, 0) end
  for p in all(c.roofs) do wall(n, p, 80) end
  draw_king_room(n) draw_stores(n)
  guns[n] = {}
  for i, g in ipairs(c.guns) do guns[n][i] = new_gun(n, g) end
  sel[n] = 1
  flag[n] = {x = side_x(n, c.flag[1]), y = by[n] - c.flag[2]}
  mines[n] = {} dead[n] = false
end
function new_gun(n, g)
  return {x = n == 0 and g[1] or W - g[1] - 13, y = by[n] - g[2], ang = 45, pow = 12, alive = true}
end

-- build_world calls step between the parts, so the mountain grows over a few frames after a castle change.
function build_world(step)
  guns, flag, dead = {[0] = {}, {}}, {}, {[0] = true, true}
  sheet(WORLD, W, H)
  local k = H < 240 and H / 240 or 1
  for n = 0, 1 do by[n] = H - max(14, flr((24 + rndi(80) \ 4 * 4) * 0.6 * k)) end
  local e0, e1, low = edge(0), W - 1 - edge(1), min(by[0], by[1])
  local x1, x2, v1, v2, y, from = 0.0, W - 1.0, 2, 2, H, nil
  local function rows(last)
    while x1 < x2 and y > last do
      y -= 1
      sheetop("fill", flr(x1), y, flr(x2) - flr(x1) + 1, 1)
      if y == by[0] then x1 = e0 end
      if y == by[1] then x2 = e1 end
      if x1 > 0 then v1 = mid(0, v1 + rndi(5) - 2, 7) x1 += v1 / 4 / k end
      if x2 < W - 1 then v2 = mid(0, v2 + rndi(5) - 2, 7) x2 -= v2 / 4 / k end
    end
  end
  rows(low)
  sheetop("and", 0, low, W, H - low, 0, low, ROCK)
  if step then step() end
  for n = 0, 1 do build_castle(n) if step then step() end end
  while x1 < x2 and y > 15 do
    local below = y
    sheet(WORLD) rows(max(15, y - 10))
    sheetop("and", e0, y, e1 - e0 + 1, below - y, e0, y, ROCK)
    if step then step() end
  end
end

function axle(g, n) return g.x + (n == 0 and 8 or 4), g.y - 2 end

function solid(x, y, skip)
  x, y = flr(x), flr(y)
  if x < 0 or x >= W or y >= H or y < 0 then return false end
  sheet(WORLD)
  if sget(x, y) == 7 then return true end
  for n = 0, 1 do
    for g in all(guns[n]) do
      if g.alive and g ~= skip and y <= g.y and y >= g.y - 8 and x >= g.x and x < g.x + 13 then
        local cx, cy = axle(g, n)
        if (x - cx) * (x - cx) + (y - cy) * (y - cy) < 7 then return true end
        local along = (x - cx) * (n == 0 and 1 or -1)
        if along > 0 and abs(along - (cy - 1 - y)) < 2 then return true end
        if abs(x - g.x - (n == 0 and 1 or 11)) < 2 then return true end
      end
    end
    local fl = flag[n]
    if fl and x == fl.x and y <= fl.y and y > fl.y - 11 then return true end
    if not dead[n] then
      local c = CASTLES[castle[n]].king
      local kx, ky = rect_at(n, c[1], c[2], 19, 19)
      if x > kx + 2 and x < kx + 16 and y > ky + 2 and y < ky + 19 then return true end
    end
  end
  return false
end

function build_mine(n)
  local t = 0
  for i = 0, 4 do if not mines[n][i] then t = i break end end
  local ox = edge(n) + 12 + 19 * t
  local xl = n == 0 and ox or W - ox - 19
  local xa, xb = side_x(n, ox), side_x(n, ox + 18)
  sheet(WORLD)
  local y, foot, clear = H - 13, 0, false
  repeat
    while sget(xa, y) == 7 and sget(xb, y) == 7 do y -= 1 end
    foot = y
    local i = 0 clear = true
    while i < 30 do
      if sget(xa, y) == 7 and sget(xb, y) == 7 then clear = false break end
      i += 1 y -= 1
    end
  until clear or y < 1
  target(WORLD) rectfill(xl, foot - 52, xl + 18, foot, 0)
  local cx, top = xl + 9, foot - 22
  for d = 0, 1 do
    line(xl + 1 + d, foot, cx - 2 + d, top, 7) line(xl + 17 - d, foot, cx + 2 - d, top, 7)
  end
  line(xl + 3, foot - 7, xl + 15, foot - 7, 7) line(xl + 5, foot - 14, xl + 13, foot - 14, 7)
  line(xl + 3, foot - 7, xl + 13, foot - 14, 7) line(xl + 15, foot - 7, xl + 5, foot - 14, 7)
  circfill(cx, top, 5, 0) circ(cx, top, 5, 7) circ(cx, top, 4, 7)
  line(cx - 4, top, cx + 4, top, 7) line(cx, top - 4, cx, top + 4, 7)
  line(xl, foot, xl + 18, foot, 7)
  target()
  mines[n][t] = {x = xl, y = foot}
end
function mine_count(n) local c = 0 for i = 0, 4 do if mines[n][i] then c += 1 end end return c end
function gun_count(n) local c = 0 for g in all(guns[n]) do if g.alive then c += 1 end end return c end
