sheet(1, 400, 240) sheet(2, 400, 240) sheet(3, 400, 240) sheet(0)
base_floor = nil
cur_bg, old_bg, room_dirty, pan = 1, 2, true, nil

function wall_bricks()
  local x0, y0, x1, y1 = FX0 - 16, FY0 - 16, FX1 + 15, FY1 + 15
  local style = WALLSTYLE[FLOORS[FLOOR.n].tex] or 1
  rectfill(x0, y0, x1, y1, 7)
  rectfill(FX0, FY0, FX1 - 1, FY1 - 1, 0)
  if style == 1 then
    for y = y0 + 3, y1, 6 do line(x0, y, x1, y, 0) end
    for y = y0, y1, 6 do
      local off = (flr((y - y0) / 6) % 2) * 6
      for x = x0 + off, x1, 12 do line(x, y, x, y + 2, 0) end
    end
  elseif style == 2 then
    local saved = rnd_state()
    srand(FLOOR.n * 13)
    for i = 1, 90 do
      local side, x, y = i % 4
      if side == 0 then x, y = x0 + rnd(x1 - x0), y0 + rnd(14)
      elseif side == 1 then x, y = x0 + rnd(x1 - x0), y1 - rnd(14)
      elseif side == 2 then x, y = x0 + rnd(14), y0 + rnd(y1 - y0)
      else x, y = x1 - rnd(14), y0 + rnd(y1 - y0) end
      oval(x - 3, y - 2, x + 3, y + 2, 0)
    end
    rnd_restore(saved)
  else
    for x = x0, x1, 8 do line(x, y0, x, y0 + 15, 0) line(x, y1 - 15, x, y1, 0) end
    for y = y0, y1, 8 do line(x0, y, x0 + 15, y, 0) line(x1 - 15, y, x1, y, 0) end
    for x = x0 + 30, x1 - 30, 60 do circfill(x, y0 + 7, 4, 0) pset(x - 2, y0 + 7, 7) pset(x + 2, y0 + 7, 7) end
  end
  rect(FX0 - 2, FY0 - 2, FX1 + 1, FY1 + 1, 0)
  rect(FX0 - 1, FY0 - 1, FX1, FY1, 7)
  dither(0.25) rectfill(FX0, FY0, FX1 - 1, FY0 + 5, 7) rectfill(FX0, FY0, FX0 + 3, FY1 - 1, 7) rectfill(FX1 - 4, FY0, FX1 - 1, FY1 - 1, 7) dither()
  line(x0, y0, FX0 - 2, FY0 - 2, 0) line(x1, y0, FX1 + 1, FY0 - 2, 0)
  line(x0, y1, FX0 - 2, FY1 + 1, 0) line(x1, y1, FX1 + 1, FY1 + 1, 0)
end
FLOORTEX = {}
function FLOORTEX.base(x, y, i)
  local h = (i * 37 + x * 13 + y * 7) % 11
  if h == 0 then line(x + 4 + i % 9, y + 9 + i % 7, x + 7 + i % 9 + i % 4, y + 9 + i % 7, 7) end
end
function FLOORTEX.cave(x, y, i)
  if i % 3 == 0 then circ(x + 6 + i % 9, y + 8 + i % 7, 1, 7) end
  if i % 5 == 1 then pset(x + 18, y + 5, 7) pset(x + 3, y + 19, 7) end
end
function FLOORTEX.depth(x, y, i)
  if ((x + y) / 24) % 2 == 0 then line(x, y + 23, x + 23, y + 23, 7) line(x + 23, y, x + 23, y + 23, 7) end
  if i % 4 == 0 then line(x + 3, y + 3, x + 6, y + 3, 7) end
end
function FLOORTEX.womb(x, y, i)
  if i % 3 ~= 0 then if i % 5 == 1 then circ(x + 12, y + 12, 2, 7) end return end
  local yy = y + 6 + (i % 3) * 5
  for k = 0, 22, 4 do line(x + k, yy + flr(sin(k / 16 + i / 5) * 2), x + k + 4, yy + flr(sin((k + 4) / 16 + i / 5) * 2), 7) end
end
function FLOORTEX.sheol(x, y, i) if i % 2 == 0 then line(x + 2, y + 12, x + 21, y + 12, 7) end if i % 9 == 0 then circ(x + 12, y + 12, 3, 7) end end
function FLOORTEX.cath(x, y, i) if i % 4 == 0 then line(x + 12, y + 6, x + 12, y + 18, 7) line(x + 8, y + 10, x + 16, y + 10, 7) end if ((x + y) / 24) % 2 == 0 then pset(x, y, 7) end end
function FLOORTEX.dark(x, y, i) if i % 3 == 0 then line(x, y + 23, x + 23, y, 7) end end
function FLOORTEX.chest(x, y, i) rect(x + 1, y + 1, x + 22, y + 22, 7) if i % 2 == 0 then rect(x + 5, y + 5, x + 18, y + 18, 7) end end

DOORKIND = {treasure = "treasure", boss = "boss", shop = "shop", curse = "curse", devil = "devil", angel = "angel"}
WALLSTYLE = {base = 1, cath = 1, chest = 1, cave = 2, womb = 2, depth = 3, sheol = 3, dark = 3}   -- 1 = bricks, 2 = stones, 3 = square stones with skulls
function draw_door(d)
  local n, secret = door_state(d)
  if not n then return end
  local kind = secret and "secret" or DOORKIND[n.type] or (ROOM.type ~= "secret" and DOORKIND[ROOM.type]) or "plain"
  local open = ROOM.cleared or secret
  local dd = DOORS[d]
  local vert = dd[1] == 0
  local x0, y0, x1, y1
  if d == 1 then x0, y0, x1, y1 = 188, FY0 - 16, 211, FY0 - 1
  elseif d == 3 then x0, y0, x1, y1 = 188, FY1, 211, FY1 + 15
  elseif d == 4 then x0, y0, x1, y1 = FX0 - 16, CY - 12, FX0 - 1, CY + 11
  else x0, y0, x1, y1 = FX1, CY - 12, FX1 + 15, CY + 11 end
  local fx0, fy0, fx1, fy1 = x0 - (vert and 5 or 0), y0 - (vert and 0 or 5), x1 + (vert and 5 or 0), y1 + (vert and 0 or 5)
  if d == 1 then fy1 += 4 elseif d == 3 then fy0 -= 4 elseif d == 4 then fx1 += 4 else fx0 -= 4 end
  rectfill(fx0, fy0, fx1, fy1, 7)
  rect(fx0 + 1, fy0 + 1, fx1 - 1, fy1 - 1, 0)
  if kind == "secret" then
    rectfill(fx0, fy0, fx1, fy1, 0)
    for i = 0, 5 do
      local t = i / 6
      if vert then line(x0 + t * 24, d == 1 and y1 or y0, x0 + t * 24 + 2, d == 1 and y1 + 4 or y0 - 4, 7)
      else line(d == 4 and x1 or x0, y0 + t * 24, d == 4 and x1 + 4 or x0 - 4, y0 + t * 24 + 2, 7) end
    end
    return
  end
  rectfill(x0 + 2, y0 + 2, x1 - 2, y1 - 2, 0)
  dither(0.5) rectfill(x0 + 3, y0 + 3, x1 - 3, y1 - 3, 7) dither()
  local ex, ey = d == 2 and x0 or d == 4 and x1 or 0, d == 1 and y1 or d == 3 and y0 or 0
  local ox, oy = -dd[1], -dd[2]
  if kind == "treasure" then
    for i = 0, 6 do
      if vert then pset(fx0 + 2 + i * 5, d == 1 and fy1 - 2 or fy0 + 2, 0) else pset(d == 4 and fx1 - 2 or fx0 + 2, fy0 + 2 + i * 5, 0) end
    end
    if vert then
      local yy = d == 1 and y0 + 1 or y1 - 1
      trifill(x0 + 3, yy, x0 + 8, yy, x0 + 5, d == 1 and yy + 6 or yy - 6, 7)
      trifill(x0 + 9, yy, x0 + 15, yy, x0 + 12, d == 1 and yy + 8 or yy - 8, 7)
      trifill(x0 + 16, yy, x0 + 21, yy, x0 + 18, d == 1 and yy + 6 or yy - 6, 7)
    else
      local xx = d == 4 and x0 + 1 or x1 - 1
      trifill(xx, y0 + 3, xx, y0 + 8, d == 4 and xx + 6 or xx - 6, y0 + 5, 7)
      trifill(xx, y0 + 9, xx, y0 + 15, d == 4 and xx + 8 or xx - 8, y0 + 12, 7)
      trifill(xx, y0 + 16, xx, y0 + 21, d == 4 and xx + 6 or xx - 6, y0 + 18, 7)
    end
  elseif kind == "boss" or kind == "devil" or kind == "curse" then
    for i = 0, 3 do
      if vert then
        local yy = d == 1 and y1 or y0
        trifill(x0 + 2 + i * 5, yy, x0 + 6 + i * 5, yy, x0 + 4 + i * 5, d == 1 and yy - 6 or yy + 6, 7)
      else
        local xx = d == 4 and x1 or x0
        trifill(xx, y0 + 2 + i * 5, xx, y0 + 6 + i * 5, d == 4 and xx - 6 or xx + 6, y0 + 4 + i * 5, 7)
      end
    end
    if kind == "devil" then rect(fx0 - 2, fy0 - 2, fx1 + 2, fy1 + 2, 7) end
    if kind == "curse" then
      for i = 0, 4 do
        if vert then local xx = fx0 + 2 + i * 8 trifill(xx - 2, fy0 + 1, xx + 2, fy0 + 1, xx, fy0 - 4, 7) trifill(xx - 2, fy1 - 1, xx + 2, fy1 - 1, xx, fy1 + 4, 7)
        else local yy = fy0 + 2 + i * 8 trifill(fx0 + 1, yy - 2, fx0 + 1, yy + 2, fx0 - 4, yy, 7) trifill(fx1 - 1, yy - 2, fx1 - 1, yy + 2, fx1 + 4, yy, 7) end
      end
    end
  elseif kind == "angel" then
    rectfill(x0 + 2, y0 + 2, x1 - 2, y1 - 2, 0)
    local mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    oval(mx - 7, my - 3, mx + 7, my + 3, 7)
  elseif kind == "shop" then
    circ((x0 + x1) / 2, (y0 + y1) / 2, 4, 7)
  end
  if not open then
    for i = 1, 4 do
      if vert then rectfill(x0 + i * 5 - 1, y0 + 1, x0 + i * 5, y1 - 1, 7) else rectfill(x0 + 1, y0 + i * 5 - 1, x1 - 1, y0 + i * 5, 7) end
    end
  end
  if n.locked then
    local mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    rectfill(mx - 6, my - 5, mx + 6, my + 6, 7) rect(mx - 4, my - 9, mx + 4, my - 5, 7) rectfill(mx - 1, my - 1, mx + 1, my + 3, 0)
    dspr("hud_key", dd[3] - dd[1] * 22 - dd[2] * 16, dd[4] - dd[2] * 22 + dd[1] * 16)
  end
end
OBJ = {"rock", "tinted_rock", "poop", "fire_1", "spikes", "pit", "block", "skull_pot"}
function draw_floor_base()         -- drawn once per floor into sheet 3
  local tex = FLOORTEX[FLOORS[FLOOR.n].tex] or FLOORTEX.base
  cls(0)
  wall_bricks()
  for ty = 0, 6 do for tx = 0, 12 do
    local i = ty * 13 + tx
    tex(FX0 + tx * T, FY0 + ty * T, (i * 7 + FLOOR.n * 3) % 23)
  end end
end
function draw_room_bg()
  sheet(3) sspr(0, 0, PLAN_W, PLAN_H, 0, 0) sheet(0)
  if ROOM.type == "start" and FLOOR.n == 1 then draw_tutorial() end
  if ROOM.type == "devil" then hatchbox(FX0, FY0, FX1, FY1, 6) rectfill(FX0 + 40, FY0 + 30, FX1 - 40, FY1 - 20, 0) end
  for s in all(ROOM.splats) do
    if s.s == 0 then dither(0.5) ovalfill(s.x - 5, s.y - 2, s.x + 5, s.y + 2, 7) dither()
    elseif s.s == 2 then
      circ(s.x, s.y, 9, 7)
      for i = 0, 5 do local a = (i + s.v) / 6 line(s.x + cos(a) * 9, s.y + sin(a) * 9, s.x + cos(a + 0.04) * 15, s.y + sin(a + 0.04) * 15, 7) end
    else
      local r = 3 + s.s * 2
      dither(0.5) ovalfill(s.x - r - 2, s.y - r + 2, s.x + r + 2, s.y + r - 1, 7) dither()
      circfill(s.x + r, s.y - 1, 1, 7) circfill(s.x - r - 1, s.y + 2, 1, 7) pset(s.x + 2, s.y + r + 1, 7)
    end
  end
  for ty = 0, 6 do for tx = 0, 12 do
    local i = ty * 13 + tx
    local v = ROOM.g[i]
    if v > 0 and v ~= 4 then
      local x, y = tile_c(tx, ty)
      if v == 1 or v == 2 then draw_rock(x - 12, y - 12, v == 2)
      elseif v == 3 then draw_poop(x - 12, y - 12, ROOM.gh[i])
      elseif v == 6 then rectfill(x - 12, y - 12, x + 11, y + 11, 7)
      else dspr(OBJ[v], x, y) end
    end
  end end
  for d = 1, 4 do draw_door(d) end
end
function draw_rock(x, y, tinted)
  polyfill({x + 3, y + 10, x + 7, y + 4, x + 15, y + 3, x + 21, y + 8, x + 22, y + 18, x + 17, y + 22, x + 6, y + 22, x + 2, y + 17}, 7)
  polyfill({x + 5, y + 10, x + 8, y + 6, x + 15, y + 5, x + 19, y + 9, x + 20, y + 13, x + 5, y + 13}, 0)
  for yy = y + 15, y + 20, 2 do line(x + 4, yy, x + 20, yy, 0) end
  line(x + 11, y + 6, x + 13, y + 10, 7) line(x + 13, y + 10, x + 11, y + 13, 7)
  line(x + 2, y + 23, x + 22, y + 23, 7)
  if tinted then for i = 0, 3 do rectfill(x + 5 + i * 4, y + 14 + (i % 2) * 3, x + 6 + i * 4, y + 15 + (i % 2) * 3, 0) end end
end
function draw_poop(x, y, n)
  n = mid(1, n, 4)
  local w = 4 + n * 2
  rrectfill(x + 12 - w, y + 22 - n * 4, w * 2, n * 4, 3, 7)
  if n >= 2 then rrectfill(x + 12 - w + 3, y + 22 - n * 4 - 4, w * 2 - 6, 5, 2, 7) end
  if n >= 3 then circfill(x + 12, y + 22 - n * 4 - 6, 2, 7) end
  line(x + 12 - w + 2, y + 22 - n * 2, x + 12 + w - 2, y + 22 - n * 2, 0)
end
function draw_tutorial()
  local x, y = 100, CY
  rect(x - 4, y - 14, x + 4, y + 14, 7) rect(x - 14, y - 4, x + 14, y + 4, 7)
  line(x - 2, y - 10, x, y - 12, 7) line(x + 2, y - 10, x, y - 12, 7)
  line(x - 2, y + 10, x, y + 12, 7) line(x + 2, y + 10, x, y + 12, 7)
  line(x - 10, y - 2, x - 12, y, 7) line(x - 10, y + 2, x - 12, y, 7)
  line(x + 10, y - 2, x + 12, y, 7) line(x + 10, y + 2, x + 12, y, 7)
  local bx, by = 300, CY
  for i, d in ipairs(DIRV) do
    local cx, cy = bx + d[1] * 13, by + d[2] * 13
    circ(cx, cy, 6, 7)
    line(cx - d[2] * 3 - d[1] * 2, cy - d[1] * 3 - d[2] * 2, cx + d[1] * 3, cy + d[2] * 3, 7)
    line(cx + d[2] * 3 - d[1] * 2, cy + d[1] * 3 - d[2] * 2, cx + d[1] * 3, cy + d[2] * 3, 7)
  end
  circfill(bx, by, 2, 7)
  dspr("hud_bomb", 182, 202) print("SELECT", 192, 198, 7)
end
function ensure_bg()
  if base_floor ~= FLOOR then
    target(3) draw_floor_base() target()
    base_floor = FLOOR
    return
  end
  if room_dirty then
    target(cur_bg) draw_room_bg() target()
    room_dirty = false
  end
end

function shadow(x, y, w)
  dither(0.5) ovalfill(x - w, y - 2, x + w, y + 2, 7) dither()
end
local function price_tag(s, x, y)
  local w = text_width(s)
  rectfill_wh(x - w // 2 - 1, y, w + 2, 10, 0) print(s, x, y, 7, "center")
end
function draw_pickups()
  for pk in all(ROOM.pick) do
    local x, y = pk.x, pk.y
    if pk.k == "pedestal" then
      dspr_b("pedestal", x, y + 8)
      if pk.item then
        local k = pk.item.k
        if FLOOR.curse == "blind" and not pk.price then k = "?" end
        local bob = flr(sin(tick / 40) * 2 + 0.5)
        shadow(x, y - 4, 6)
        dspr(k, x, y - 18 + bob)
      end
      if pk.price and pk.price > 0 and pk.item then
        local s = tostr(P.f.sale and flr(pk.price / 2) or pk.price) .. "¢"
        price_tag(s, x, y + 10)
      end
      if pk.heartprice and pk.item then
        for i = 1, pk.heartprice do dspr("hud_heart", x - (pk.heartprice - 1) * 8 + (i - 1) * 16, y + 16) end
      end
    else
      local k = pk.k
      if k == "trinket" then k = TRINKETS[pk.id][1] end
      shadow(x, y + 7, 5)
      dspr(k, x, y)
      if pk.price and pk.price > 0 then
        local s = pk.price .. "¢"
        price_tag(s, x, y + 10)
      end
    end
  end
  for pr in all(ROOM.props) do
    local k = pr.k
    if k == "light_beam" then
      for i = 0, 3 do line(pr.x - 12 + i * 8 + flr(sin(tick / 30 + i / 4) * 2), FY0, pr.x - 12 + i * 8, pr.y + 8, 7) end
      dspr_b("light_beam", pr.x, pr.y + 10)
    elseif k == "trapdoor" then
      dspr("trapdoor", pr.x, pr.y)
    else
      local yy = pr.y
      if k == "beggar" or k == "shopkeeper" then yy += flr(sin(tick / 50) + 0.5) end
      shadow(pr.x, pr.y + 12, 10)
      dspr(k, pr.x + ((pr.spin or 0) > 0 and (tick % 2) or 0), yy)
      if pr.spin and pr.spin > 0 then pr.spin -= 1 end
    end
  end
  for b in all(BOMBS) do
    local fl = b.t < 15 and b.t % 4 < 2
    shadow(b.x, b.y + 8, 7)
    dspr("bomb_lit", b.x, b.y - (b.t % 10 < 5 and 1 or 0), false, fl)
  end
  for c in all(CREEP) do dither(0.25) ovalfill(c.x - c.r, c.y - c.r / 2, c.x + c.r, c.y + c.r / 2, 7) dither() end
end
function draw_fires()
  for ty = 0, 6 do for tx = 0, 12 do
    if ROOM.g[ty * 13 + tx] == 4 then
      local x, y = tile_c(tx, ty)
      dspr((tick + tx * 5) % 12 < 6 and "fire_1" or "fire_2", x, y)
    end
  end end
end
function enemy_key(e)
  local k = e.k
  if (k == "host" or k == "red_host") and e.st == 1 then return k .. "_open", false end
  if k == "knight" and (e.dir == 2 or e.dir == 4) then return "knight_side", e.dir == 2 end
  if has_art(k .. "_2") and (e.t % 10) < 5 then return k .. "_2", P.x > e.x and e.d.air end
  return k, e.d and e.d.air and P.x > e.x
end
function draw_enemies()
  for e in all(ENEMIES) do
    if e.boss then draw_boss(e)
    elseif e.under then
      dither(0.5) ovalfill(e.x - 8, e.y + 2, e.x + 8, e.y + 7, 7) dither()
      if e.t % 20 < 10 then pset(e.x - 3, e.y, 7) pset(e.x + 4, e.y + 1, 7) end
    elseif e.spawnt > 0 then
      if e.spawnt % 4 < 2 then dspr(e.k, e.x, e.y) end
    else
      local k, fx = enemy_key(e)
      local yy = e.y + e.z
      if e.d.air or e.z < 0 then shadow(e.x, e.y + e.r, e.r * 0.6) yy -= 4 + flr(sin(e.t / 24) * 2) end
      if e.d.bob then yy += flr(sin(e.t / 30) * 2 + 0.5) end
      local fl = e.flash > 0 or (e.warn and e.warn > 0 and e.warn % 4 < 2) or (e.k == "globin_goo" and (e.regen or 99) < 40 and e.t % 6 < 3)
      dspr(k, e.x, yy, fx, fl)
      if e.poison > 0 and e.t % 10 < 5 then pset(e.x, yy - e.r - 3, 7) end
      if e.feart > 0 then print("!", e.x - 2, yy - e.r - 12, 7) end
    end
  end
end
function draw_boss(e)
  local b = e.b
  if b.final == "mom" then
    if e.part == "foot" then
      local k = mid(0, (e.ft - 6) / 40, 1)
      if e.ft < 46 then
        dither(0.5) ovalfill(e.x - 6 - k * 22, e.y + 10 - k * 6, e.x + 6 + k * 22, e.y + 10 + k * 6, 7) dither()
        if e.ft > 30 then dspr_b("mom_foot", e.x, e.y + 14 - (46 - e.ft) * 9, false, e.flash > 0) end
      else
        dspr_b("mom_foot", e.x, e.y + 14 - max(0, e.ft - 76) * 6, false, e.flash > 0)
      end
    elseif e.part == "eye" or e.part == "hand" then
      local d = DOORS[e.door]
      dturn(e.part == "eye" and "mom_eye" or "mom_hand", e.x - d[1] * 4, e.y - d[2] * 4, e.door, e.flash > 0)
    end
    return
  end
  if b.worm then
    for i = #e.segs, 1, -1 do
      local s = e.segs[i]
      if not e.under then shadow(s.x, s.y + 12, 9) dspr_s(b.seg, s.x, s.y, BOSS_SCALE, false, e.flash > 0) end
    end
    if e.under then
      dither(0.5) ovalfill(e.x - 12, e.y, e.x + 12, e.y + 8, 7) dither()
    else shadow(e.x, e.y + 12, 9) dspr_s(b.art, e.x, e.y, BOSS_SCALE, e.dir == 2, e.flash > 0) end
    return
  end
  local yy = e.y + (e.z or 0)
  if (e.z or 0) < 0 or b.air or b.mover == "float" then shadow(e.x, e.y + e.r, e.r * 0.8 * (1 + (e.z or 0) / 200)) end
  if b.mover == "float" then yy -= 6 + flr(sin(e.t / 40) * 3) end
  if e.under and e.act and e.act.m ~= "bighop" then return end
  local fl = e.flash > 0 or (e.wind and e.wind > 0 and e.wind % 4 < 2)
  local fx = (b.mover == "float" or b.mover == "chase") and P.x > e.x
  if b.k == "war" or b.k == "famine" or b.k == "conquest" or b.k == "death" or b.k == "pestilence" then fx = (e.vx or 0) > 0 or (e.act and e.act.vx and e.act.vx > 0) end
  if not ((e.z or 0) < 0 or b.air or b.mover == "float") then shadow(e.x, e.y + e.r * 0.8, e.r * 0.9) end
  dspr_s(b.art, e.x, yy, BOSS_SCALE, fx, fl)
end
function draw_player()
  local p = P
  if p.inv > 0 and p.inv % 6 >= 3 and state == "play" then return end
  local x, y = flr(p.x), flr(p.y)
  shadow(x, y + 6, 8)
  if flying(p) then y -= 4 + flr(sin(tick / 30) * 2) end
  local hk = p.lazarus and has_art("lazarus_down") and "lazarus" or p.k
  if p.hold > 0 then
    dspr_b("body_1", x, y + 6)
    line(x - 8, y - 4, x - 12, y - 18, 7) line(x + 8, y - 4, x + 12, y - 18, 7)
    line(x - 7, y - 4, x - 11, y - 18, 7) line(x + 7, y - 4, x + 11, y - 18, 7)
    dspr_b(hk .. "_down", x, y - 2)
    dspr(p.holdk, x, y - 48)
    return
  end
  local moving = abs(p.vx) + abs(p.vy) > 0.4
  dspr_b((moving and flr(tick / 6) % 2 == 1) and "body_2" or "body_1", x, y + 6)
  local blink = tick % 90 < 4 or (p.cry or 0) > 2 or p.charge > 4
  local f, flip = p.face, p.face == 4
  local suf = f == 1 and "_up" or (f == 2 or f == 4) and (blink and "_sideb" or "_side") or (blink and "_shoot" or "_down")
  if not has_art(hk .. suf) then suf = (f == 2 or f == 4) and "_side" or f == 1 and "_up" or "_down" end
  local hurt = p.inv > 32
  dspr_b(hk .. suf, x, y - 2, flip, hurt or (p.shield > 0 and tick % 8 < 4))
  local hx, hy = x - 13, y - 24
  if f ~= 1 then
    local k = (tick + p.ci * 13) % 46
    if k < 12 and not blink then
      local tx = f == 3 and (k < 6 and hx + 8 or hx + 17) or (flip and hx + 9 or hx + 16)
      rectfill(tx, hy + 15 + k, tx + 1, hy + 16 + k, 7)
    end
  end
  local pf = p.f
  if pf.brim then trifill(hx + 4, hy + 4, hx + 9, hy + 3, hx + 3, hy - 4, 7) trifill(hx + 16, hy + 3, hx + 21, hy + 4, hx + 22, hy - 4, 7) end
  if p.has.the_halo then oval(hx + 4, hy - 13, hx + 21, hy - 8, 7) end
  if p.has.crickets_head then trifill(hx + 2, hy + 6, hx + 8, hy + 2, hx + 1, hy - 3, 7) trifill(hx + 17, hy + 2, hx + 23, hy + 6, hx + 24, hy - 3, 7) end
  if pf.homing then line(hx + 18, hy + 2, hx + 22, hy - 6, 7) ovalfill(hx + 20, hy - 10, hx + 25, hy - 5, 7) end
  if pf.guppylook then line(x - 8, hy - 2, x - 12, hy - 8, 7) line(x + 8, hy - 2, x + 12, hy - 8, 7) end
  if f ~= 1 then
    if pf.big and f == 3 then ovalfill(hx + 5, hy + 7, hx + 20, hy + 14, 0) oval(hx + 5, hy + 7, hx + 20, hy + 14, 7) circfill(hx + 12, hy + 10, 3, 7) pset(hx + 11, hy + 9, 0) end
    if pf.triple and f == 3 then rectfill(hx + 11, hy + 3, hx + 14, hy + 6, 7) end
    if pf.quad and f == 3 then rectfill(hx + 4, hy + 4, hx + 6, hy + 6, 7) rectfill(hx + 19, hy + 4, hx + 21, hy + 6, 7) end
    if pf.tech then line(hx + 3, hy + 9, hx + 22, hy + 9, 7) end
    if pf.pierce then line(hx - 2, hy + 2, hx + 27, hy + 14, 7) end
  end
  if p.charge > 0 then
    local full = p.delay * 3 + 6
    local w = flr(min(1, p.charge / full) * 20)
    rect(x - 11, y - 34, x + 11, y - 30, 7) rectfill(x - 10, y - 33, x - 10 + w, y - 31, 7)
    if p.charge >= full and tick % 6 < 3 then circ(x, y - 14, 16, 7) end
  end
  if p.shield > 0 then circ(x, y - 12, 20 + tick % 3, 7) end
end
function draw_familiars()
  for f in all(P.fam) do
    local k = f.k
    if k == "orbfly" then k = "forever_alone" elseif k == "orbmeat" then k = "cube_of_meat" elseif k == "orbangel" then k = "guardian_angel" elseif k == "orbdagger" then k = "sacrificial_dagger" elseif k == "orbfar" then k = "distant_admiration" end
    dspr(k, f.x, f.y + flr(sin(f.t / 30) * 2))
  end
  for b in all(BLUES) do dspr(b.bird and "dead_bird" or "fly", b.x, b.y, false, not b.bird) end
  if P.f.knife and KNIFE.x then dturn("moms_knife", KNIFE.x, KNIFE.y, KNIFE.dir) end
end
function draw_shots()
  for t in all(TEARS) do
    local s = (t.big and 1.5 or 1) * (t.size or 1)
    local y = t.y - t.z
    if t.bob then dspr("bobs_rotten_head", t.x, y)
    elseif t.fetus then dspr("bomb_lit", t.x, y)
    else
      local r = flr(4 * s + 0.5)
      shadow(t.x, t.y + 2, r - 1)
      circfill(t.x, y, r + 1, 0) circ(t.x, y, r, 7) pset(t.x - r / 3, y - r / 3, 7)
    end
  end
  for t in all(ETEARS) do
    local r = t.big and 6 or 4
    circfill(t.x, t.y, r + 1, 0) circfill(t.x, t.y, r, 7) pset(t.x - 1, t.y - 2, 0)
  end
  for g in all(SPLASH) do
    local r = g.r + 7 - g.t
    circ(g.x, g.y, r, 7)
    for i = 0, 3 do pset(g.x + cos(i / 4 + 0.125) * (r + 3), g.y + sin(i / 4 + 0.125) * (r + 3), 7) end
  end
  for L in all(LASERS) do
    if L.warn and L.warn > 0 then
      if L.warn % 4 < 2 then line(L.x0, L.y0, L.x1, L.y1, 7) end
    else
      local w = L.w
      local wob = L.brim and flr(sin(tick / 6) * 1.5) or 0
      local dx, dy = L.x1 - L.x0, L.y1 - L.y0
      local ux, uy = unit(dx, dy)
      local nx, ny = -uy * (w + wob), ux * (w + wob)
      polyfill({L.x0 + nx, L.y0 + ny, L.x1 + nx, L.y1 + ny, L.x1 - nx, L.y1 - ny, L.x0 - nx, L.y0 - ny}, 7)
      line(L.x0, L.y0, L.x1, L.y1, 0)
      circfill(L.x1, L.y1, w + 3, 7)
    end
  end
  for s in all(STOMPS) do
    local k = min(1, s.t / 40)
    if s.t < 40 then
      if s.beam then circ(s.x, s.y, 16 - k * 6, 7) if s.t % 6 < 3 then circ(s.x, s.y, 4, 7) end
      else dither(0.5) ovalfill(s.x - 6 - k * 16, s.y - 2 - k * 5, s.x + 6 + k * 16, s.y + 2 + k * 5, 7) dither() end
    else
      if s.beam then
        rectfill(s.x - 10, FY0, s.x + 10, s.y + 6, 7) rectfill(s.x - 6, FY0, s.x + 6, s.y + 2, 0)
        for i = -6, 6, 4 do line(s.x + i, FY0, s.x + i, s.y, 7) end
      else dspr_b(s.card and "mom_foot" or "dll_foot", s.x, s.y + 8) end
    end
  end
  for b in all(BOOMS) do boom(b.x, b.y, flr(b.age / 4) + 1, b.s) end
end
function boom(x, y, k, s)
  s = s or 1
  if k == 1 then circfill(x, y, 6 * s, 7)
  elseif k == 2 then
    local p = {}
    for i = 0, 15 do local r = (i % 2 == 0 and 22 or 9) * s add(p, x + cos(i / 16) * r) add(p, y + sin(i / 16) * r) end
    polyfill(p, 7) circfill(x, y, 4 * s, 0)
  elseif k == 3 then
    circfill(x, y, 19 * s, 7) circfill(x, y, 9 * s, 0)
    for i = 0, 7 do rectfill(x + cos(i / 8) * 27 * s, y + sin(i / 8) * 27 * s, x + cos(i / 8) * 27 * s + 2, y + sin(i / 8) * 27 * s + 2, 7) end
  elseif k == 4 then
    circ(x, y, 22 * s, 7) circ(x, y, 21 * s, 7)
    for i = 0, 7 do line(x + cos(i / 8 + 0.06) * 26 * s, y + sin(i / 8 + 0.06) * 26 * s, x + cos(i / 8 + 0.06) * 33 * s, y + sin(i / 8 + 0.06) * 33 * s, 7) end
  elseif k == 5 then
    dither(0.5) circfill(x, y, 18 * s, 7) dither()
  elseif k == 6 then
    dither(0.25) circfill(x, y - 4 * s, 14 * s, 7) dither()
  end
end

function draw_hearts(x0, y0, per)
  local p = P
  local i = 0
  local dx, dy = per > 3 and 14 or 13, per > 3 and 13 or 12
  local function at() local x, y = x0 + (i % per) * dx, y0 + flr(i / per) * dy i += 1 return x, y end
  if FLOOR.curse == "unknown" then local x, y = at() rectfill(x - 6, y - 6, x + 6, y + 6, 0) print("?", x - 2, y - 4, 7) return 1 end
  for h = 1, p.maxhp / 2 do
    local x, y = at()
    local v = p.hp - (h - 1) * 2
    dspr(v >= 2 and "hud_heart" or v == 1 and "hud_heart_half" or "hud_heart_empty", x, y)
  end
  local n = #p.spirit
  for h = 1, ceil(n / 2) do
    local x, y = at()
    local k = p.spirit[h * 2 - 1]
    local half = h * 2 > n
    if k == "b" then dspr("hud_black", x, y) else dspr(half and "hud_soul_half" or "hud_soul", x, y) end
  end
  return ceil(i / per)
end
function draw_hud(ox, oy)
  local p = P
  local bh, bm, bk = 0, 0, nil
  for e in all(BOSSE or {}) do bh += max(0, e.hp) bm += e.maxhp bk = bk or e.b end
  if state ~= "play" then bm = 0 end
  local cx, by
  if not SMALL then
    camera(-ox, -oy)
    rectfill(0, 0, PLAN_W - 1, 39, 0)
    draw_active(2, 2)
    draw_hearts(43, 7, 6)
    local cs = {{"hud_coin", p.coins, 43}, {"hud_bomb", p.bombs, 76}, {"hud_key", p.keys, 109}}
    for c in all(cs) do dspr(c[1], c[3], 32) print(string.format("%02d", c[2]), c[3] + 7, 28, 7) end
    if bm > 0 then
      local nm = bk.name
      print(nm, 230, 4, 7, "center")
      rect(159, 17, 301, 27, 7) rectfill(160, 18, 160 + flr(140 * bh / bm), 26, 7)
      circfill(150, 22, 5, 7) rectfill(147, 25, 153, 28, 7) pset(148, 22, 0) pset(152, 22, 0) line(148, 27, 152, 27, 0)
    else
      local nm = FLOOR.name
      print(nm, 230, 6, 7, "center")
      if FLOOR.curse and STREAK.t <= 0 then local cn = CURSENAME[FLOOR.curse] print(cn, 230, 20, 7, "center") end
    end
    draw_minimap(320, 2, 7, 5)
    if p.trinket then dspr(TRINKETS[p.trinket][1], 14, 222) end
    if p.pocket then dspr(p.pocket.kind == "card" and "card" or "pill_" .. p.pocket.id, 386, 222) end
    if POCKETMSG.t > 0 then local s = POCKETMSG.s rectfill(372 - text_width(s), 226, 372, 237, 0) print(s, 372, 228, 7, "right") end
    camera()
    cx, by = ox + 200, oy + 64
  else
    camera(-HUDX, 0)
    rectfill(0, 0, SW - HUDX - 1, SH - 1, 0)
    draw_active(1, 1)
    local n = draw_hearts(6, 36, 3)
    local y = 36 + n * 12
    local cs = {{"hud_coin", p.coins}, {"hud_bomb", p.bombs}, {"hud_key", p.keys}}
    for i, c in ipairs(cs) do dspr(c[1], 6, y + 4 + (i - 1) * 11) print(string.format("%02d", c[2]), 14, y + (i - 1) * 11, 7) end
    y += 34
    if bm > 0 then
      local h = SH - y - 26
      rect(32, y - 1, 38, y + h, 7) rectfill(33, y + h - flr((h - 2) * bh / bm) - 1, 37, y + h - 1, 7)
    end
    if FLOOR.curse ~= "lost" then draw_minimap(2, y, bm > 0 and 4 or 5, 4) end
    if p.trinket then dspr(TRINKETS[p.trinket][1], 10, SH - 12) end
    if p.pocket then dspr(p.pocket.kind == "card" and "card" or "pill_" .. p.pocket.id, 30, SH - 12) end
    camera()
    if POCKETMSG.t > 0 then local s = POCKETMSG.s rectfill(ROOMW - 4 - text_width(s), SH - 14, ROOMW - 2, SH - 3, 0) print(s, ROOMW - 3, SH - 12, 7, "right") end
    cx, by = ROOMW / 2, 22
  end
  if STREAK.t > 0 then draw_banner(cx, by) end
  if unlock_msg and unlock_msg.t > 0 then
    local c = CHARS[unlock_msg.ci]
    local x, y = cx - 80, by + 132
    rectfill(x, y, x + 160, y + 40, 0) rect(x, y, x + 160, y + 40, 7) rect(x + 2, y + 2, x + 158, y + 38, 7)
    dspr(c.k .. "_down", x + 26, y + 20)
    print(c.name, x + 48, y + 10, 7) print("unlocked!", x + 48, y + 22, 7)
  end
end
function draw_active(x, y)
  local p = P
  rect(x, y, x + 25, y + 25, 7)
  if not p.act then return end
  local it = ITEM[p.act]
  if not (p.ach >= it.ch and tick % 30 < 3) then dspr(it.k, x + 13, y + 13) end
  if it.ch > 0 then
    rect(x + 27, y, x + 31, y + 25, 7)
    local h = flr(24 * p.ach / it.ch)
    if h > 0 then rectfill(x + 28, y + 25 - h, x + 30, y + 24, 7) end
    for i = 1, it.ch - 1 do pset(x + 29, y + 25 - flr(24 * i / it.ch), 0) end
    if p.ach >= it.ch and tick % 30 < 15 then rect(x - 1, y - 1, x + 26, y + 26, 7) end
  end
end
function draw_banner(cx, y)
  local b, t = STREAK, STREAK.t
  if b.kind == "floor" then
    font(2)
    local w = text_width(b.a) + 40
    rectfill(cx - w / 2, y + 6, cx + w / 2, y + 36, 0)
    rect(cx - w / 2, y + 6, cx + w / 2, y + 36, 7) rect(cx + 2 - w / 2, y + 8, cx - 2 + w / 2, y + 34, 7)
    print(b.a, cx, y + 14, 7, "center") font(0)
    return
  end
  local k = min(1, (b.t0 - t) / 6, t / 6)
  local w = (SMALL and ROOMW - 24 or 360) * k
  rectfill(cx - w / 2, y, cx + w / 2, y + 38, 7)
  trifill(cx - w / 2, y, cx - 10 - w / 2, y + 19, cx - w / 2, y + 38, 7)
  trifill(cx + w / 2, y, cx + 10 + w / 2, y + 19, cx + w / 2, y + 38, 7)
  if k >= 1 then
    color(0)
    if b.b ~= "" then
      font(2) print(b.a, cx, y + 4, 0, "center") font(0)
      print(b.b, cx, y + 24, 0, "center")
    else
      font(2) print(b.a, cx, y + 11, 0, "center") font(0)
    end
    color(7)
  end
end
MAPICON = {treasure = sprite{"#.#.#", "#####", "#####"}, shop = sprite{".###.", "##o##", ".###."}, boss = sprite{".###.", "#o#o#", ".###."},
  devil = sprite{"#...#", ".###.", ".###."}, angel = sprite{".###.", "#...#", ".###."}, secret = sprite{"#.#.#", ".#.#.", "#.#.#"},
  supersecret = sprite{"#.#.#", ".#.#.", "#.#.#"}, curse = sprite{"#.#.#", ".###.", "..#.."}, arcade = sprite{"##.##", "#####", ".#.#."},
  library = sprite{"#####", "#.#.#", "#####"}, sacrifice = sprite{"..#..", "#####", "..#.."}}
function draw_minimap(x0, y0, cols, rows)
  local cw, ch = 11, 6
  if cols < 7 then cw = 7 end
  rect(x0 - 2, y0 - 1, x0 + cols * cw, y0 + rows * ch + 1, 7)
  local ox = (ROOM.x >= 0 and ROOM.x or FLOOR_LAST_X or 4) - flr(cols / 2)
  local oy = (ROOM.y >= 0 and ROOM.y or FLOOR_LAST_Y or 3) - flr(rows / 2)
  for r in all(FLOOR.rooms) do
    local gx, gy = r.x - ox, r.y - oy
    if (r.seen and not r.hidden or r.visited) and gx >= 0 and gx < cols and gy >= 0 and gy < rows then
      local px, py = x0 + gx * cw, y0 + 1 + gy * ch
      if r == ROOM then rectfill(px, py, px + cw - 2, py + ch - 2, 7)
      elseif r.visited then rect(px, py, px + cw - 2, py + ch - 2, 7) rectfill(px + 2, py + 2, px + cw - 4, py + ch - 4, 7)
      else rect(px, py, px + cw - 2, py + ch - 2, 7) end
      local ic = MAPICON[r.type]
      if ic and (r.seen or r.iconed) and cw > 7 then rectfill(px + 2, py, px + 8, py + 4, 0) spr(ic, px + 3, py + 1)
      elseif ic and (r.seen or r.iconed) and r ~= ROOM then rectfill(px + 2, py + 1, px + 4, py + 3, 7) end
    end
  end
end
