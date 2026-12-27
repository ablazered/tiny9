function new_player(ci)
  local c = CHARS[ci]
  local p = {ci = ci, k = c.k, name = c.name, x = 200, y = 160, vx = 0, vy = 0, face = 3, sdir = 3,
    dmg = 3.5, dmul = c.dmul or 1, delay = 10, range = 22 + (c.range or 0), ss = 7, spd = 2.7 + (c.spd or 0), luck = 0,
    maxhp = c.hp, hp = c.hp, spirit = {}, coins = c.coins or 0, bombs = c.bombs or 0, keys = c.keys or 0,
    f = {}, fam = {}, items = {}, has = {}, lives = 0, inv = 0, cd = 0, charge = 0, act = nil, ach = 0, pocket = nil,
    trinket = nil, devil = 0, deals = 0, hold = 0, holdk = nil, stun = 0, shield = 0, wizard = 0, hurt_floor = false,
    lost = c.lost, guppy = 0, kills = 0, tmp_dmg = 0, tmp_flight = 0, tmp_homing = 0, lust = 0, lazarus = false}
  for i = 1, (c.soul or 0) do add(p.spirit, "s") end
  for i = 1, (c.black or 0) do add(p.spirit, "b") end
  return p
end
function give_start(p)
  local c = CHARS[p.ci]
  if c.random then
    p.dmg += rnd(2) - 0.5 p.spd += rnd(0.8) - 0.3 p.delay += flr(rnd(5)) - 2 p.range += flr(rnd(10)) - 4
    p.coins, p.bombs, p.keys = flr(rnd(5)), flr(rnd(3)), flr(rnd(2))
    local acts, pass = {}, {}
    for it in all(ITEMS) do if it.act then add(acts, it) elseif it.pool ~= "x" and it.fx then add(pass, it) end end
    take_item(pick(acts), true) take_item(pick(pass), true)
    return
  end
  for k in all(c.items or {}) do
    if ITEM[k] then take_item(ITEM[k], true)
    elseif k == "flightw" then flag(p, "flight")
    elseif k == "spectralw" then flag(p, "spectral")
    elseif k == "bloody_lust" then flag(p, "lust")
    elseif k == "rags" then flag(p, "rags") end
  end
  if c.k == "azazel" then p.f.brimshort = 1 end
  if c.act and (not c.needd6 or dget(9) > 0) then take_item(ITEM[c.act], true) end
  if c.pill then p.pocket = {kind = "pill", id = flr(rnd(6)) + 1} end
end
function eff_dmg(p)
  local d = (p.dmg + p.tmp_dmg) * p.dmul
  if p.f.whore and p.hp <= 2 then d += 1.5 end
  if p.lust > 0 then d += p.lust * 0.5 end
  return max(0.5, d)
end
function flying(p) return p.f.flight or p.tmp_flight > 0 end
function total_halves(p) return p.hp + #p.spirit end

function take_item(it, silent, ped)
  local p = P
  add(p.items, it.k)
  p.has[it.k] = true
  if it.act then
    -- A dropped active item can be taken again only after Isaac steps off the pedestal. Otherwise the two items swap forever.
    if p.act and not silent then
      if ped then ped.item, ped.price, ped.heartprice, ped.away = ITEM[p.act], nil, nil, true else spawn_pedestal(ITEM[p.act], p.x + 24, p.y, 0) end
    end
    p.act, p.ach = it.k, it.ch
  end
  if it.fx then it.fx(p) end
  if it.guppy then
    p.guppy += 1
    if p.guppy == 3 then flag(p, "guppylook") streak("Guppy!", "", 90) end
  end
  if p.k == "isaac" and it.k == "the_d6" then end
  if not silent then
    p.hold, p.holdk = 40, it.k
    emit("sparks", p.x, p.y - 40, 16, {spread = 1, speed = 3}) emit("confetti", p.x, p.y - 40, 12) flash(2) shake(2, 6)
    streak(it.name, it.quote, 100)
    jingle("pickup") sfx{wave = "tri", freq = 523, slide = 1046, ms = 300, vol = 0.5}
  end
  check_unlocks()
end

function room_at(x, y) return FLOOR.grid[y * 9 + x] end
function nbrs(x, y)
  local n = 0
  for d in all(DOORS) do if room_at(x + d[1], y + d[2]) then n += 1 end end
  return n
end
function gen_floor(n)
  for try = 1, 200 do
    if gen_try(n) then return end
  end
end
function new_room(x, y, typ)
  local r = {x = x, y = y, type = typ, seen = false, visited = false, cleared = false, pick = {}, props = {}, splats = {}}
  FLOOR.grid[y * 9 + x] = r
  add(FLOOR.rooms, r)
  return r
end
function gen_try(n)
  local def = FLOORS[n]
  FLOOR = {n = n, def = def, grid = {}, rooms = {}, sx = 4, sy = 3, name = (rnd(1) < 0.4 and def.alt) or def.name}
  local target = min(20, 5 + flr(min(n, 8) * 10 / 3) + flr(rnd(2)))
  if n >= 9 then target = 14 end
  local start = new_room(4, 3, "start")
  start.dist = 0
  local q = {start}
  local qi = 1
  while #FLOOR.rooms < target do
    if qi > #q then
      if #FLOOR.rooms < target then return false end
      break
    end
    local r = q[qi]
    qi += 1
    for d in all(shuffle_t({1, 2, 3, 4})) do
      local dd = DOORS[d]
      local nx, ny = r.x + dd[1], r.y + dd[2]
      if #FLOOR.rooms < target and nx >= 0 and nx < 9 and ny >= 0 and ny < 8 and not room_at(nx, ny)
        and nbrs(nx, ny) <= 1 and rnd(1) < 0.5 then
        local nr = new_room(nx, ny, "normal")
        nr.dist = r.dist + 1
        add(q, nr)
      end
    end
    if qi > #q and #FLOOR.rooms < target then add(q, pick(FLOOR.rooms)) end
  end
  local dead = {}
  for r in all(FLOOR.rooms) do if r.type ~= "start" and nbrs(r.x, r.y) == 1 then add(dead, r) end end
  if #dead < 3 then return false end
  table.sort(dead, function(a, b) return a.dist > b.dist end)
  dead[1].type = "boss"
  if dead[1].dist < 2 then return false end
  local rest = {}
  for i = 2, #dead do add(rest, dead[i]) end
  shuffle_t(rest)
  local specials = {"treasure", "shop"}
  if n <= 8 then
    if rnd(1) < 0.5 then add(specials, "curse") end
    if rnd(1) < 0.4 then add(specials, "arcade") end
    if rnd(1) < 0.3 then add(specials, "sacrifice") end
    if rnd(1) < 0.25 then add(specials, "library") end
  else
    specials = {"treasure", "curse"}
  end
  for i, s in ipairs(specials) do
    if rest[i] then
      rest[i].type = s
      if (s == "treasure" or s == "shop") and n >= 2 or s == "library" then rest[i].locked = true end
    end
  end
  if n >= 9 and not rest[1] then return false end
  local best, bn = nil, 0
  for y = 0, 7 do for x = 0, 8 do
    if not room_at(x, y) then
      local c, bad = 0, false
      for d in all(DOORS) do
        local r = room_at(x + d[1], y + d[2])
        if r then c += 1 if r.type == "boss" then bad = true end end
      end
      if not bad and c > bn then best, bn = {x, y}, c end
    end
  end end
  if best then local sr = new_room(best[1], best[2], "secret") sr.hidden = true end
  local ss
  for y = 0, 7 do for x = 0, 8 do
    if not room_at(x, y) and nbrs(x, y) == 1 then
      for d in all(DOORS) do
        local r = room_at(x + d[1], y + d[2])
        if r and r.type == "normal" and (not ss or r.dist > ss[3]) then ss = {x, y, r.dist} end
      end
    end
  end end
  if ss then local sr = new_room(ss[1], ss[2], "supersecret") sr.hidden = true end
  FLOOR.curse = nil
  if n >= 2 and rnd(1) < 0.25 then FLOOR.curse = pick({"lost", "unknown", "blind"}) end
  return true
end

DOORTILE = {6, 3 * 13 + 12, 6 * 13 + 6, 3 * 13}
TCODE = {["."] = 0, r = 1, x = 2, p = 3, f = 4, s = 5, o = 6, b = 7, u = 8}
function build_room(r)
  local n, ch = FLOOR.n, FLOORS[FLOOR.n].ch
  local L
  if r.type == "normal" then
    L = LAYOUTS[flr(rnd(#LAYOUTS)) + 1]
    if n == 1 and r.dist == 1 then L = LAYOUTS[pick({1, 2, 5, 7})] end
  elseif r.type == "boss" then L = (rnd(1) < 0.5) and CORNERS or EMPTY
  elseif r.type == "secret" or r.type == "supersecret" then L = CORNERS
  elseif r.type == "start" then L = EMPTY
  else L = (r.type == "treasure" and ch >= 2) and FIRES or EMPTY end
  r.g, r.gh, r.spawns = {}, {}, {}
  for y = 0, 6 do
    local row = L[y + 1]
    for x = 0, 12 do
      local c = sub(row, x + 1, x + 1)
      local v = TCODE[c] or 0
      if c == "r" and rnd(1) < 0.04 then v = 2 end
      if c == "x" then v = (rnd(1) < 0.5) and 2 or 1 end
      if c == "e" then add(r.spawns, {x, y}) end
      if v == 6 and n == 1 then v = 1 end
      r.g[y * 13 + x] = v
      r.gh[y * 13 + x] = (v == 3 or v == 4) and 4 or 1
    end
  end
  for i in all(DOORTILE) do r.g[i] = 0 end
  if r.type == "start" and n == 1 then
  elseif r.type == "treasure" then
    spawn_pedestal_in(r, pick_item("t"), 200, 130, 0)
  elseif r.type == "shop" then
    local goods = {{"item", 15}, {"heart_full", 3}, {"bomb_pickup", 5}, {"key", 5}, {"soul_heart", 5}, {"card", 5}, {"pill_1", 5}}
    local xs = {104, 152, 200, 248, 296}
    for i = 1, 5 do
      local g = (i == 3) and goods[1] or goods[flr(rnd(#goods - 1)) + 2]
      if g[1] == "item" then spawn_pedestal_in(r, pick_item("s"), xs[i], 140, 15)
      else add(r.pick, {k = g[1], x = xs[i], y = 140, vx = 0, vy = 0, price = g[2], id = flr(rnd(22)) + 1}) end
    end
    add(r.props, {k = "shopkeeper", x = 152, y = 82, hp = 1}) add(r.props, {k = "shopkeeper", x = 248, y = 82, hp = 1})
  elseif r.type == "secret" then
    if rnd(1) < 0.3 then spawn_pedestal_in(r, pick_item("g"), 200, 130, 0)
    else for i = 1, 3 do add(r.pick, {k = pick({"coin", "nickel", "bomb_pickup", "key", "heart_full", "soul_heart"}), x = 160 + i * 20, y = CY, vx = 0, vy = 0}) end end
  elseif r.type == "supersecret" then
    spawn_pedestal_in(r, pick_item(rnd(1) < 0.5 and "b" or "d"), 200, 130, 0)
  elseif r.type == "curse" then
    if rnd(1) < 0.5 then add(r.pick, {k = "red_chest", x = 200, y = CY, vx = 0, vy = 0})
    else spawn_pedestal_in(r, pick_item("d"), 200, 130, 0) r.pick[#r.pick].heartprice = 1 end
  elseif r.type == "arcade" then
    add(r.props, {k = "slot_machine", x = 140, y = 100, hp = 3}) add(r.props, {k = "blood_bank", x = 260, y = 100, hp = 3})
    add(r.props, {k = "beggar", x = 200, y = 160, hp = 1})
  elseif r.type == "library" then
    local books = {"the_bible", "book_of_belial", "necronomicon", "anarchist_cookbook", "book_of_shadows"}
    shuffle_t(books)
    spawn_pedestal_in(r, ITEM[books[1]], 160, 130, 0) spawn_pedestal_in(r, ITEM[books[2]], 240, 130, 0)
    r.choice = true
  elseif r.type == "sacrifice" then
    r.g[3 * 13 + 6] = 5
  end
  if n == 1 and r.type == "start" then
    add(r.pick, {k = "bomb_pickup", x = 140, y = 160, vx = 0, vy = 0})
  end
  if r.type ~= "normal" and r.type ~= "boss" then r.cleared = true end
end
function pick_item(pool)
  local cand = {}
  for it in all(ITEMS) do
    if string.find(it.pool, pool, 1, true) and not RUN.seen[it.k] then add(cand, it) end
  end
  if #cand == 0 then for it in all(ITEMS) do if it.pool ~= "x" then add(cand, it) end end end
  local it = pick(cand)
  RUN.seen[it.k] = true
  return it
end
function spawn_pedestal_in(r, it, x, y, price)
  if r.g then x, y = free_spot(x, y, r.g) end
  add(r.pick, {k = "pedestal", item = it, x = x, y = y, vx = 0, vy = 0, price = price})
end
function spawn_pedestal(it, x, y, price) spawn_pedestal_in(ROOM, it, x, y, price) end

function tget(tx, ty)
  if tx < 0 or tx > 12 or ty < 0 or ty > 6 then return 7 end
  return ROOM.g[ty * 13 + tx]
end
function solid_t(v, fly)
  if v == 0 or v == 5 then return false end
  if v == 6 then return not fly end
  return not fly or v == 7
end
function blocked(x, y, r, fly)
  for ty = flr((y - r - FY0) / T), flr((y + r - FY0) / T) do
    for tx = flr((x - r - FX0) / T), flr((x + r - FX0) / T) do
      if solid_t(tget(tx, ty), fly) then return true end
    end
  end
  return x - r < FX0 or x + r > FX1 or y - r < FY0 or y + r > FY1
end
function hit_tile(tx, ty, dmg, bomb)
  local v = tget(tx, ty)
  local i = ty * 13 + tx
  if v == 3 or v == 4 or v == 8 then
    ROOM.gh[i] -= (bomb and 9 or 1)
    sfx{wave = "noise", freq = 300, ms = 60, vol = 0.3}
    emit("debris", tile_c(tx, ty))
    if ROOM.gh[i] <= 0 then
      ROOM.g[i] = 0
      local cx, cy = tile_c(tx, ty)
      if v == 3 and rnd(1) < 0.25 then spawn_pickup("coin", cx, cy) end
      if v == 8 and rnd(1) < 0.4 then spawn_pickup(pick({"coin", "heart_half", "key"}), cx, cy) end
      if v == 8 and rnd(1) < 0.3 then spawn_enemy("spider", cx, cy) end
    end
    room_dirty = true
    return true
  elseif bomb and (v == 1 or v == 2 or v == 6 and false) then
    ROOM.g[i] = 0
    local cx, cy = tile_c(tx, ty)
    emit("debris", cx, cy, 10)
    if v == 2 then spawn_pickup("soul_heart", cx, cy) spawn_pickup("soul_heart", cx + 6, cy) end
    room_dirty = true
  end
  return v ~= 0 and v ~= 5 and v ~= 6
end

function walkable(g)
  local ok, q, qi = {}, {}, 1
  for i in all(DOORTILE) do if g[i] == 0 or g[i] == 5 then ok[i] = true add(q, i) end end
  while qi <= #q do
    local c = q[qi] qi += 1
    for d in all(DIRV) do
      local nx, ny = c % 13 + d[1], flr(c / 13) + d[2]
      local n = ny * 13 + nx
      if nx >= 0 and nx <= 12 and ny >= 0 and ny <= 6 and not ok[n] and (g[n] == 0 or g[n] == 5) then ok[n] = true add(q, n) end
    end
  end
  return ok
end
function free_spot(x, y, g)
  g = g or ROOM.g
  x, y = mid(FX0 + 10, x, FX1 - 10), mid(FY0 + 10, y, FY1 - 10)
  local tx, ty = tile_at(x, y)
  local ok = walkable(g)
  if g[ty * 13 + tx] == 0 and ok[ty * 13 + tx] then return x, y end
  local best, bd = nil, 999
  for i = 0, 90 do
    if g[i] == 0 and ok[i] then
      local cx, cy = tile_c(i % 13, flr(i / 13))
      local d = dist(cx, cy, x, y)
      if d < bd then best, bd = i, d end
    end
  end
  if best then return tile_c(best % 13, flr(best / 13)) end
  return x, y
end
function spawn_pickup(k, x, y, vx, vy)
  x, y = free_spot(x, y)
  local pk = {k = k, x = x, y = y, vx = vx or rnd(2) - 1, vy = vy or rnd(2) - 1, age = 0}
  if k == "card" then pk.id = flr(rnd(#CARDS)) + 1 end
  if k == "pill_1" then pk.k = "pill_" .. (flr(rnd(6)) + 1) end
  if k == "trinket" then pk.id = flr(rnd(#TRINKETS)) + 1 end
  add(ROOM.pick, pk)
  sfx{wave = "sq50", freq = 700 * (0.94 + rnd(0.12)), ms = 50, vol = 0.25}
  return pk
end
function random_drop(x, y)
  local l = P.luck
  local r = rnd(1)
  if r < 0.28 then spawn_pickup("coin", x, y)
  elseif r < 0.36 then spawn_pickup("nickel", x, y)
  elseif r < 0.48 then spawn_pickup(rnd(1) < 0.6 and "heart_full" or "heart_half", x, y)
  elseif r < 0.58 then spawn_pickup("bomb_pickup", x, y)
  elseif r < 0.66 then spawn_pickup("key", x, y)
  elseif r < 0.72 then spawn_pickup("chest", x, y)
  elseif r < 0.76 then spawn_pickup("card", x, y)
  elseif r < 0.80 then spawn_pickup("pill_1", x, y)
  elseif r < 0.83 then spawn_pickup("soul_heart", x, y)
  elseif r < 0.85 then spawn_pickup("battery_pickup", x, y)
  elseif r < 0.87 then spawn_pickup("trinket", x, y)
  elseif r < 0.88 then spawn_pickup("golden_chest", x, y)
  elseif r < 0.885 then spawn_pickup("dime", x, y)
  elseif r < 0.89 then spawn_pickup("black_heart", x, y)
  elseif r < 0.893 then spawn_pickup("eternal_heart", x, y)
  end
end
COINV = {coin = 1, nickel = 5, dime = 10}
function collect(pk)
  local p, k = P, pk.k
  if pk.price and pk.price > 0 then
    if p.coins < pk.price then return false end
  end
  local ok = true
  if k == "heart_full" or k == "heart_half" then
    if p.hp >= p.maxhp then return false end
    p.hp = min(p.maxhp, p.hp + (k == "heart_full" and 2 or 1)) RUN.hearts_taken = true
  elseif k == "soul_heart" or k == "black_heart" then
    if p.maxhp + #p.spirit >= 24 then return false end
    soul_add(p, 2, k == "black_heart" and "b" or "s")
  elseif k == "eternal_heart" then hp_up(p, 1, 1)
  elseif COINV[k] then p.coins = min(99, p.coins + COINV[k]) sfx("coin")
    if p.coins >= 55 then unlock(3) end
  elseif k == "bomb_pickup" then p.bombs = min(99, p.bombs + 1)
  elseif k == "bomb_double" then p.bombs = min(99, p.bombs + 2)
  elseif k == "key" then p.keys = min(99, p.keys + 1)
  elseif k == "golden_key" then p.keys = min(99, p.keys + 3)
  elseif k == "battery_pickup" then if p.act then p.ach = ITEM[p.act].ch end
  elseif k == "chest" or k == "golden_chest" or k == "red_chest" then
    if k == "golden_chest" then if p.keys <= 0 and not p.f.paperclip then return false end if not p.f.paperclip then p.keys -= 1 end end
    open_chest(pk) return true
  elseif k == "card" or sub(k, 1, 5) == "pill_" then
    if p.pocket then
      local o = p.pocket
      if o.kind == "card" then spawn_pickup("card", p.x, p.y + 20, 0, 1).id = o.id
      else spawn_pickup("pill_" .. o.id, p.x, p.y + 20, 0, 1) end
    end
    if k == "card" then p.pocket = {kind = "card", id = pk.id} else p.pocket = {kind = "pill", id = tonum(sub(k, 6))} end
  elseif k == "trinket" then
    if p.trinket then spawn_pickup("trinket", p.x, p.y + 20, 0, 1).id = p.trinket end
    p.trinket = pk.id
    local t = TRINKETS[pk.id]
    streak(t[2], t[3], 90)
    if t[1] == "paper_clip" then p.f.paperclip = 1 end
    if t[1] == "lucky_rock" then p.luck += 1 end
  else ok = false end
  if ok and pk.price and pk.price > 0 then p.coins -= pk.price popup("-" .. pk.price, pk.x, pk.y - 10) end
  if ok then
    emit("sparks", pk.x, pk.y, 6) sfx("pickup")
  end
  return ok
end
function open_chest(pk)
  sfx("powerup")
  emit("sparks", pk.x, pk.y, 10)
  local n = 2 + flr(rnd(2))
  if pk.k == "red_chest" then
    if rnd(1) < 0.4 then spawn_pedestal(pick_item("d"), pk.x, pk.y, 0) return end
    if rnd(1) < 0.5 then spawn_enemy("spider", pk.x, pk.y) spawn_enemy("spider", pk.x + 10, pk.y) return end
  end
  if pk.k == "golden_chest" and rnd(1) < 0.25 then spawn_pedestal(pick_item("g"), pk.x, pk.y, 0) return end
  for i = 1, n do spawn_pickup(pick({"coin", "coin", "heart_full", "bomb_pickup", "key", "pill_1", "card", "soul_heart"}), pk.x, pk.y, rnd(4) - 2, rnd(4) - 2) end
end

STREAK = {t = 0, a = "", b = ""}
function streak(a, b, t, kind) STREAK.a, STREAK.b, STREAK.t, STREAK.t0, STREAK.kind = a, b or "", t or 90, t or 90, kind end
POCKETMSG = {t = 0, s = ""}

function hurt_player(halves, who)
  local p = P
  if p.inv > 0 or p.shield > 0 or state ~= "play" then return end
  if p.f.wafer then halves = 1 end
  if diff_mod() == 0 and halves > 1 then halves = halves - 1 end
  p.inv = 40
  p.hurt_floor = true
  if p.lost then p.hp, p.spirit = 0, {} end
  for i = 1, halves do
    if #p.spirit > 0 then
      local k = p.spirit[#p.spirit]
      deli(p.spirit, #p.spirit)
      if k == "b" and #p.spirit % 2 == 0 then damage_all(40) end
    else
      if p.hp > 0 then p.hp -= 1 RUN.red_hit = true end
    end
  end
  if p.f.lust then p.lust = min(6, p.lust + 1) end
  if p.f.deadbird then add(BLUES, {x = p.x, y = p.y - 40, t = 0, bird = true, life = 600}) end
  shake(5, 12) freeze(3) emit("sparks", p.x, p.y - 14, 10, {speed = 2.5})
  sfx{wave = "sq25", freq = 220, slide = -120, ms = 260, vol = 0.6}
  sfx{wave = "noise", freq = 200, ms = 120, vol = 0.4}
  killer = who or killer
  if total_halves(p) <= 0 then
    if p.lives > 0 then
      p.lives -= 1
      p.hp = max(2, min(p.maxhp, 2))
      if p.maxhp == 0 then soul_add(p, 2) end
      p.inv = 90 jingle("level") popup("1UP", p.x, p.y - 30)
    elseif p.f.rags and not p.lazarus then
      p.lazarus = true p.maxhp = 2 p.hp = 2 p.dmg += 0.5 p.inv = 90
      streak("Lazarus Risen", "", 80) jingle("level")
    else
      player_die()
    end
  end
end
function diff_mod() return difficulty() end
function damage_all(d)
  for e in all(ENEMIES) do hit_enemy(e, d, 0, 0) end
  flash(4) shake(4, 10) sfx("explosion")
end
function heal_vamp()
  P.kills += 1
  if P.f.vamp and P.kills % 13 == 0 and P.hp < P.maxhp then P.hp += 1 popup("+♥", P.x, P.y - 30) end
end

BOMBS = {}
function drop_bomb(x, y, free, big)
  add(BOMBS, {x = x, y = y, t = 45, big = big, vx = 0, vy = 0})
  sfx{wave = "sq50", freq = 180, ms = 60, vol = 0.3}
end
function explode(x, y, big, fx)
  local R = big and 52 or 38
  shake(big and 6 or 5, 12) freeze(2) flash(2)
  sfx("explosion") sfx{wave = "noise", freq = 80, ms = 400, vol = 0.7}
  add(BOOMS, {x = x, y = y, age = 0, s = big and 1.6 or 1.1})
  stamp_splat(x, y, 2)
  for e in all(ENEMIES) do
    if dist(e.x, e.y, x, y) < R + e.r then hit_enemy(e, big and 110 or 60, e.x - x, e.y - y, fx) end
  end
  if dist(P.x, P.y, x, y) < R and not P.f.hostile_immune then hurt_player(2, "bomb") end
  local tx0, ty0 = tile_at(x - R, y - R)
  local tx1, ty1 = tile_at(x + R, y + R)
  for ty = ty0, ty1 do for tx = tx0, tx1 do
    local cx, cy = tile_c(tx, ty)
    if tx >= 0 and tx <= 12 and ty >= 0 and ty <= 6 and dist(cx, cy, x, y) < R + 6 then hit_tile(tx, ty, 99, true) end
  end end
  for pr in all(ROOM.props) do
    if dist(pr.x, pr.y, x, y) < R + 10 then prop_blown(pr) end
  end
  for d = 1, 4 do
    local dd = DOORS[d]
    if dist(dd[3], dd[4], x, y) < R + 18 then
      local nr = room_at(ROOM.x + dd[1], ROOM.y + dd[2])
      if nr and nr.hidden then nr.hidden = false sfx("powerup") jingle("win") room_dirty = true end
      if nr and ROOM.type == "normal" and not ROOM.cleared then end
    end
  end
  for pk in all(ROOM.pick) do
    if (pk.k == "chest" or pk.k == "red_chest") and dist(pk.x, pk.y, x, y) < R then del(ROOM.pick, pk) open_chest(pk) end
  end
end
function prop_blown(pr)
  if pr.k == "shopkeeper" then
    del(ROOM.props, pr) emit("explosion", pr.x, pr.y)
    for i = 1, 2 do spawn_pickup(pick({"coin", "nickel", "key", "heart_full"}), pr.x, pr.y) end
  elseif pr.k == "slot_machine" or pr.k == "blood_bank" then
    del(ROOM.props, pr) emit("explosion", pr.x, pr.y)
    for i = 1, 4 do spawn_pickup("coin", pr.x, pr.y) end
  elseif pr.k == "beggar" then
    del(ROOM.props, pr) emit("explosion", pr.x, pr.y)
  end
end

TEARS, ETEARS, BLUES, BOOMS, LASERS, SPLASH = {}, {}, {}, {}, {}, {}
DIRV = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}}
function fire_tear(x, y, dx, dy, opts)
  local p = P
  opts = opts or {}
  local spd = p.ss * (opts.speed or 1)
  local t = {x = x, y = y, vx = dx * spd + p.vx * 0.5, vy = dy * spd + p.vy * 0.5, life = p.range * (opts.life or 1),
    dmg = (opts.dmg or eff_dmg(p)), z = 12, big = p.f.big or opts.big, hit = {}, dx = dx, dy = dy, age = 0,
    homing = p.f.homing or p.tmp_homing > 0 or opts.homing, pierce = p.f.pierce, spectral = p.f.spectral or flying(p) and false or p.f.spectral,
    boomer = p.f.boomer, wiggle = p.f.wiggle, ipecac = p.f.ipecac, fetus = p.f.fetus, size = opts.size or 1,
    poison = p.f.poison, slow = p.f.slow, fear = p.f.fear, freeze = p.f.freeze, fam = opts.fam}
  if t.ipecac then t.vx, t.vy = dx * 4, dy * 4 t.life = 30 end
  if t.fetus then t.life = 40 end
  add(TEARS, t)
  return t
end
function shot_fx(p) return {poison = p.f.poison, slow = p.f.slow, fear = p.f.fear, freeze = p.f.freeze} end
-- Shots of one trigger pull as {dx, dy, sideways px}. All weapons use this list, so extra-shot items work with every weapon.
function shot_list(p, dir)
  local d = DIRV[dir]
  local L = {}
  local base = atan2(d[1], d[2])
  local n = max(p.f.triple and 3 or 1, p.f.quad and 4 or 1) + ((p.f.triple or p.f.quad) and p.f.double and 1 or 0)
  local function turn(a, off) add(L, {cos(base + a), sin(base + a), off or 0}) end
  if p.wizard > 0 then turn(0.1) turn(-0.1)
  elseif n == 1 and p.f.double then turn(0, -5) turn(0, 5)
  else for i = 1, n do turn((i - (n + 1) / 2) * 0.02, -(i - (n + 1) / 2) * 4) end end
  if p.f.back then turn(0.5) end
  return L
end
function aim_line(p, x, y, dx, dy)
  if not p.f.homing and p.tmp_homing <= 0 then return dx, dy end
  local best, bd
  for e in all(ENEMIES) do
    local ex, ey = e.x - x, e.y - 8 - y
    local l = sqrt(ex * ex + ey * ey)
    if not e.under and l > 0 and (ex * dx + ey * dy) / l > 0.8 and (not bd or l < bd) then best, bd = {ex / l, ey / l}, l end
  end
  if best then return best[1], best[2] end
  return dx, dy
end
function line_end(x, y, dx, dy, len)
  local k = len or 400
  if dx > 0.001 then k = min(k, (FX1 - x) / dx) elseif dx < -0.001 then k = min(k, (FX0 - x) / dx) end
  if dy > 0.001 then k = min(k, (FY1 - y) / dy) elseif dy < -0.001 then k = min(k, (FY0 - y) / dy) end
  return x + dx * max(0, k), y + dy * max(0, k)
end
function shoot(dir)
  local p = P
  local d = DIRV[dir]
  local hx, hy = p.x + d[1] * 6, p.y - 2 + d[2] * 4     -- A tear moves on the floor plane, where its shadow is. The tear is drawn z px above that position.
  for s in all(shot_list(p, dir)) do
    local x, y = hx - s[2] * s[3], hy + s[1] * s[3]
    if p.f.tech and not p.f.fetus and not p.f.ipecac then fire_laser(x, y - 8, s[1], s[2], eff_dmg(p), 4, p.f.big and 3 or 1)
    else fire_tear(x, y, s[1], s[2]) end
  end
  fam_shoot(d)
  sfx{wave = "tri", freq = 640 * (0.94 + rnd(0.12)), slide = -300, ms = 70, vol = 0.35}
  p.cry = 6
end
function fam_shoot(d)
  for f in all(P.fam) do
    if f.k == "brother_bobby" or f.k == "sister_maggy" or f.k == "little_steven" then
      if f.cd <= 0 then
        fire_tear(f.x, f.y - 4, d[1], d[2], {dmg = f.k == "sister_maggy" and 7 or 3.5, homing = f.k == "little_steven", fam = true, size = 0.8})
        f.cd = 14
      end
    end
  end
end
function fire_laser(x, y, dx, dy, dmg, life, w)
  dx, dy = aim_line(P, x, y, dx, dy)
  local x1, y1 = line_end(x, y, dx, dy)
  add(LASERS, {x0 = x, y0 = y, x1 = x1, y1 = y1, life = life, w = w, dmg = dmg, tick = 0, player = true, fx = shot_fx(P)})
  sfx{wave = "saw", freq = 900, slide = -600, ms = 150, vol = 0.35}
end
function enemy_laser(x, y, dx, dy, life, warn)
  local x1, y1 = x + dx * 400, y + dy * 400
  add(LASERS, {x0 = x, y0 = y, x1 = mid(FX0, x1, FX1), y1 = mid(FY0, y1, FY1), life = life, w = 3, warn = warn or 18, enemy = true, tick = 0})
end
function laser_hits(L, px, py, r)
  local ax, ay, bx, by = L.x0, L.y0, L.x1, L.y1
  local dx, dy = bx - ax, by - ay
  local ll = dx * dx + dy * dy
  local t = ll > 0 and mid(0, ((px - ax) * dx + (py - ay) * dy) / ll, 1) or 0
  return dist(px, py, ax + dx * t, ay + dy * t) < r + L.w * 2
end
function etear(x, y, vx, vy, o)
  o = o or {}
  add(ETEARS, {x = x, y = y, vx = vx, vy = vy, life = o.life or 90, homing = o.homing, big = o.big, arc = o.arc})
  if not o.quiet then sfx{wave = "sq25", freq = 300 * (0.94 + rnd(0.12)), slide = -100, ms = 60, vol = 0.25} end
end
function aim(x, y, spd, spread, n, o)
  local a = atan2(P.x - x, P.y - 8 - y)
  n = n or 1
  for i = 1, n do
    local aa = a + (i - (n + 1) / 2) * (spread or 0)
    etear(x, y, cos(aa) * spd, sin(aa) * spd, o)
  end
end
function ring(x, y, n, spd, off, o)
  for i = 0, n - 1 do
    local a = i / n + (off or 0)
    etear(x, y, cos(a) * spd, sin(a) * spd, o)
  end
end

function stamp_splat(x, y, s)
  if #ROOM.splats >= 40 then deli(ROOM.splats, 1) end
  add(ROOM.splats, {x = flr(x), y = flr(y), s = s or 1, v = flr(rnd(4))})
  room_dirty = true
end
