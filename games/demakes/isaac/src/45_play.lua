ENV = {freeze = 0, slow = 0}
CURSENAME = {lost = "Curse of the Lost", unknown = "Curse of the Unknown", blind = "Curse of the Blind"}
function enter_room(r, from)
  if not r.g then build_room(r) end
  ROOM = r
  r.seen, r.visited = true, true
  for d in all(DOORS) do local n = room_at(r.x + d[1], r.y + d[2]) if n and not n.hidden then n.seen = true end end
  TEARS, ETEARS, BOMBS, LASERS, STOMPS, BOOMS, SPLASH = {}, {}, {}, {}, {}, {}, {}
  ENEMIES, BOSSE = {}, {}
  for b in all(BLUES) do if not b.bird then del(BLUES, b) end end
  ENV.freeze, ENV.slow = 0, 0
  P.tmp_dmg, P.tmp_flight = 0, 0
  if P.f.belial_room then P.f.belial_room = nil end
  if from then
    local d = DOORS[from]
    P.x = mid(FX0 + 10, 200 + d[1] * 150, FX1 - 10)
    P.y = mid(FY0 + 12, CY + d[2] * 70, FY1 - 14)
    if d[1] == 0 then P.x = 200 end
    if d[2] == 0 then P.y = CY end
    P.ex, P.ey = P.x, P.y
  end
  for f in all(P.fam) do f.x, f.y = P.x, P.y end
  if not r.cleared and r.type == "normal" then
    for s in all(r.spawns) do
      local pool = POOL[chap()]
      local lim = #pool
      if FLOOR.n == 1 and r.dist <= 1 then lim = 4 elseif FLOOR.n == 1 then lim = 12 end
      local k = pool[flr(rnd(lim)) + 1]
      local cx, cy = tile_c(s[1], s[2])
      if dist(cx, cy, P.x, P.y) > 50 then
        spawn_enemy(k, cx, cy)
        if k == "fly" or k == "attack_fly" or k == "spider" then spawn_enemy(k, cx + 10, cy + 6) end
      end
    end
    if #ENEMIES == 0 then r.cleared = true end
  end
  if r.type == "boss" and not r.cleared then
    local bk = r.boss
    if not bk then
      local def = FLOORS[FLOOR.n]
      bk = def.final or pick(BOSSPOOL[min(4, def.ch)])
      r.boss = bk
    end
    spawn_boss(bk, 200, 110)
    if bk == "gemini" then end
    state = "vs" vs_t = 0 vs_boss = bk
    play_mus(boss_mus(bk))
  elseif r.type == "devil" or r.type == "angel" or r.type == "shop" or r.type == "library" then play_mus(r.type)
  elseif r.type == "secret" or r.type == "supersecret" then play_mus("secret")
  elseif r.type == "boss" and cur_mus == "item" then
  else
    play_mus(area_mus())
  end
  room_dirty = true
  P.inv = max(P.inv, 20)
end
function door_state(d)
  local dd = DOORS[d]
  local n
  if ROOM.special_exit and ROOM.special_exit == d then n = ROOM.exit_room
  elseif ROOM.back and ROOM.back_d == d then n = ROOM.back
  else n = room_at(ROOM.x + dd[1], ROOM.y + dd[2]) end
  if not n then return nil end
  if ROOM.type == "devil" or ROOM.type == "angel" then if n ~= ROOM.back then return nil end end
  local secret = n.type == "secret" or n.type == "supersecret" or ROOM.type == "secret" or ROOM.type == "supersecret"
  if secret and (n.hidden or ROOM.hidden) then return nil end
  return n, secret
end
function try_door(d)
  local n, secret = door_state(d)
  if not n then return end
  if not ROOM.cleared then return end
  if n.locked then
    if P.keys > 0 or P.f.paperclip and false then
      P.keys -= 1 n.locked = false sfx{wave = "sq50", freq = 900, slide = 400, ms = 120, vol = 0.4} popup("-1", P.x, P.y - 30)
      room_dirty = true
    end
    return
  end
  if (n.type == "curse" or ROOM.type == "curse") and not flying(P) then hurt_player(1, "door_curse") P.inv = 30 end
  go_through(n, d)
end
function go_through(n, d)
  if transitioning() then return end
  local from = ((d + 1) % 4) + 1
  pan = {d = d, t = 0}
  old_bg = cur_bg
  cur_bg = 3 - cur_bg
  sfx{wave = "noise", freq = 400, ms = 100, vol = 0.2}
  enter_room(n, from)
end
function goto_room(x, y)
  local r = room_at(x, y)
  if r then transition("fade", 16, function() enter_room(r) P.x, P.y = free_spot(200, 150) end) end
end
function goto_type(t)
  for r in all(FLOOR.rooms) do
    if r.type == t then
      r.hidden = false
      transition("fade", 16, function() enter_room(r) P.x, P.y = free_spot(200, 170) end)
      return
    end
  end
end
function reveal_map(level)
  for r in all(FLOOR.rooms) do
    if level == 0 then
      for d in all(DOORS) do local n = room_at(ROOM.x + d[1], ROOM.y + d[2]) if n == r and not r.hidden then r.seen = true end end
    elseif level == 1 and not r.hidden then r.seen = true
    elseif level == 2 and r.type ~= "normal" and not r.hidden then r.seen = true r.iconed = true end
  end
end
function open_secrets()
  for r in all(FLOOR.rooms) do if r.type == "secret" then r.hidden = false r.seen = true end end
  room_dirty = true
end
function add_prop(k, x, y) add(ROOM.props, {k = k, x = x, y = y, hp = 3}) end
function mom_foot_card() for e in all(ENEMIES) do if dist(e.x, e.y, P.x, P.y) < 400 then add(STOMPS, {x = e.x, y = e.y, t = 20, card = true}) hit_enemy(e, 120, 0, 0) break end end end

-- dget slots: 0 character bitmask, 1 best floor, 2 wins, 3 Mom's Heart kills, 4 Mom deaths, 9 D6 unlocked
function unlocked(ci) return ci == 1 or (dget(0) & (1 << ci)) ~= 0 end
function unlock(ci)
  if unlocked(ci) then return end
  dset(0, dget(0) | (1 << ci))
  unlock_msg = {t = 120, ci = ci}
  jingle("win")
end
function check_unlocks()
  local p = P
  if not p then return end
  if p.maxhp >= 14 then unlock(2) end
  if p.coins >= 55 then unlock(3) end
  local souls = 0 for k in all(p.spirit) do if k == "s" then souls += 1 end end
  if souls >= 8 then unlock(9) end
  if p.deals >= 3 then unlock(8) end
end

function room_cleared()
  ROOM.cleared = true
  jingle("level")
  sfx{wave = "sq50", freq = 392, slide = 784, ms = 200, vol = 0.4}
  room_dirty = true
  if P.act then
    local it = ITEM[P.act]
    if P.ach < it.ch then P.ach = min(it.ch, P.ach + (P.f.battery and 2 or 1)) if P.ach == it.ch then sfx("powerup") end end
  end
  if ROOM.type == "normal" and rnd(1) < 0.35 + P.luck * 0.05 then
    random_drop(200, CY)
  end
end
function boss_reward(b)
  ROOM.cleared = true
  room_dirty = true
  local n = FLOOR.n
  if b.k == "mom" then
    spawn_pedestal(ITEM.the_polaroid, 170, 120, 0) spawn_pedestal(ITEM.the_negative, 230, 120, 0)
    ROOM.choice = true
    add(ROOM.props, {k = "trapdoor", x = 200, y = 180, to = n + 1})
    RUN.mom = true
    return
  end
  if b.k == "moms_heart" then
    dset(3, dget(3) + 1)
    if dget(3) >= 3 then unlock(5) end
    add(ROOM.props, {k = "trapdoor", x = 150, y = 160, to = 9})
    add(ROOM.props, {k = "light_beam", x = 250, y = 160, to = 10})
    spawn_pickup("heart_full", 200, 140)
    return
  end
  if b.k == "satan" then
    unlock(4)
    if P.f.negative then add(ROOM.props, {k = "trapdoor", x = 200, y = 160, to = 11}) else add(ROOM.props, {k = "big_chest", x = 200, y = 160, win = true}) end
    return
  end
  if b.k == "isaac_boss" then
    if P.f.polaroid then add(ROOM.props, {k = "big_chest", x = 200, y = 160, to = 12}) else add(ROOM.props, {k = "big_chest", x = 200, y = 160, win = true}) end
    return
  end
  if b.k == "blue_baby" or b.k == "the_lamb" then
    unlock(10)
    add(ROOM.props, {k = "big_chest", x = 200, y = 160, win = true, final = true})
    if b.k == "blue_baby" then dset(9, 1) end
    return
  end
  spawn_pedestal(pick_item(rnd(1) < 0.6 and "b" or "t"), 200, 120, 0)
  spawn_pickup("heart_full", 170, 150)
  add(ROOM.props, {k = "trapdoor", x = 200, y = 170, to = n + 1})
  if n >= 2 then
    local p = 0.2 + P.devil + (P.hurt_floor and 0 or 0.35)
    if rnd(1) < p then
      local typ = (P.deals == 0 and rnd(1) < 0.5) and "angel" or "devil"
      local dr = {type = typ, x = -1, y = -1, seen = true, visited = false, cleared = true, pick = {}, props = {}, splats = {}, back = ROOM, back_d = 3}
      dr.g, dr.gh, dr.spawns = {}, {}, {}
      for i = 0, 90 do dr.g[i] = 0 dr.gh[i] = 1 end
      if typ == "devil" then
        for i = 1, 2 do spawn_pedestal_in(dr, pick_item("d"), 150 + (i - 1) * 100, 120, 0) dr.pick[#dr.pick].heartprice = (i == 1) and 1 or 2 end
        add(dr.props, {k = "devil_statue", x = 200, y = 80})
      else
        spawn_pedestal_in(dr, pick_item("a"), 200, 130, 0)
        add(dr.props, {k = "angel_statue", x = 200, y = 80})
      end
      ROOM.special_exit, ROOM.exit_room = 1, dr
      sfx{wave = "saw", freq = 110, slide = -40, ms = 700, vol = 0.4}
    end
  end
end

function use_active()
  local p = P
  if not p.act then return end
  local it = ITEM[p.act]
  if p.ach < it.ch then sfx{wave = "sq12", freq = 140, ms = 80, vol = 0.3} return end
  p.ach = 0
  use_active_fx(it.act)
  streak(it.name, "", 50)
end
function use_active_fx(a)
  local p = P
  if a == "bible" then p.tmp_flight = 1 sfx("powerup")
  elseif a == "belial" then p.tmp_dmg = 2 sfx{wave = "saw", freq = 80, slide = 40, ms = 500, vol = 0.5} flash(3, true)
  elseif a == "necro" then damage_all(40)
  elseif a == "poop" then local tx, ty = tile_at(p.x, p.y) if tget(tx, ty) == 0 then ROOM.g[ty * 13 + tx] = 3 ROOM.gh[ty * 13 + tx] = 4 room_dirty = true p.y += 0 end sfx{wave = "noise", freq = 150, ms = 150, vol = 0.4}
  elseif a == "boom" then drop_bomb(p.x, p.y, true, true)
  elseif a == "tammy" then for i = 0, 9 do fire_tear(p.x, p.y - 10, cos(i / 10), sin(i / 10), {}) end
  elseif a == "bra" then ENV.freeze = 150 sfx{wave = "tri", freq = 600, slide = -300, ms = 400, vol = 0.4}
  elseif a == "kamikaze" then explode(p.x, p.y, true) p.inv = 0
  elseif a == "pad" then for e in all(ENEMIES) do e.feart = 150 end sfx{wave = "noise", freq = 300, ms = 300, vol = 0.4}
  elseif a == "bobhead" then add(TEARS, {x = p.x, y = p.y - 2, vx = DIRV[p.sdir][1] * 5, vy = DIRV[p.sdir][2] * 5, life = 30, dmg = 10, z = 12, hit = {}, bob = true, age = 0, size = 2})
  elseif a == "teleport" then
    local cand = {}
    for r in all(FLOOR.rooms) do if not r.hidden and r ~= ROOM then add(cand, r) end end
    local r = pick(cand)
    transition("fade", 16, function() r.seen = true enter_room(r) P.x, P.y = free_spot(200, 150) end)
  elseif a == "yum" then p.hp = min(p.maxhp, p.hp + 2) popup("+♥", p.x, p.y - 30) sfx("powerup")
  elseif a == "cookbook" then for i = 1, 6 do drop_bomb(FX0 + 20 + rnd(270), FY0 + 20 + rnd(130), true) end
  elseif a == "hourglass" then ENV.slow = 240
  elseif a == "guppyhead" then for i = 1, 3 do add(BLUES, {x = p.x, y = p.y, t = flr(rnd(20)), life = 600}) end
  elseif a == "guppypaw" then if p.maxhp > 2 then p.maxhp -= 2 p.hp = min(p.hp, p.maxhp) soul_add(p, 6) end
  elseif a == "d6" then
    for pk in all(ROOM.pick) do if pk.k == "pedestal" and pk.item then pk.item = pick_item(rnd(1) < 0.5 and "t" or "b") emit("smoke", pk.x, pk.y - 10, 5) end end
    sfx{wave = "noise", freq = 500, slide = 300, ms = 200, vol = 0.4}
  elseif a == "shadows" then p.shield = 300
  elseif a == "shoop" then fire_laser(p.x, p.y - 12, DIRV[p.sdir][1], DIRV[p.sdir][2], 26, 20, 3) shake(4, 10)
  elseif a == "lemon" then add(CREEP, {x = p.x, y = p.y, t = 150, r = 30})
  elseif a == "crystal" then reveal_map(1) soul_add(p, 2)
  end
  check_unlocks()
end
CREEP = {}
function use_pocket()
  local p = P
  local pk = p.pocket
  if not pk then return end
  p.pocket = nil
  if pk.kind == "card" then
    local c = CARDS[pk.id]
    POCKETMSG.s, POCKETMSG.t = c[1], 90
    c[2]()
    sfx{wave = "sq50", freq = 500, slide = 500, ms = 150, vol = 0.4}
  else
    local eff = RUN.pillmap[pk.id]
    local e = PILLS[eff]
    if p.f.phd and e[3] then eff = 4 e = PILLS[4] end
    RUN.pillknown[pk.id] = true
    streak(e[1], "", 90)
    e[2](p)
    sfx(e[3] and "hurt" or "powerup")
  end
end

function update_player()
  local p = P
  if p.inv > 0 then p.inv -= 1 end
  if p.shield > 0 then p.shield -= 1 end
  if p.wizard > 0 then p.wizard -= 1 end
  if p.cry and p.cry > 0 then p.cry -= 1 end
  if p.hold > 0 then p.hold -= 1 end
  local dx, dy = 0, 0
  if p.stun <= 0 then
    if btn(0) then dx -= 1 end
    if btn(1) then dx += 1 end
    if btn(2) then dy -= 1 end
    if btn(3) then dy += 1 end
  else p.stun -= 1 end
  if dx ~= 0 and dy ~= 0 then dx *= 0.707 dy *= 0.707 end
  local sp = mid(1.2, p.spd, 5.4) * 4 / 3
  p.vx = p.vx * 0.7 + dx * sp * 0.3
  p.vy = p.vy * 0.7 + dy * sp * 0.3
  if abs(p.vx) < 0.05 then p.vx = 0 end
  if abs(p.vy) < 0.05 then p.vy = 0 end
  local fly = flying(p)
  local R = p.small and 5 or 6
  if dx ~= 0 then p.face = dx > 0 and 2 or 4 elseif dy ~= 0 then p.face = dy > 0 and 3 or 1 end
  local nx, ny = p.x + p.vx, p.y + p.vy
  for d = 1, 4 do
    local dd = DOORS[d]
    local n = door_state(d)
    if n and ROOM.cleared then
      if dd[1] == 0 and abs(p.x - 200) < 12 and ((dd[2] < 0 and ny - R < FY0 + 2 and dy < 0) or (dd[2] > 0 and ny + R > FY1 - 2 and dy > 0)) then try_door(d) return end
      if dd[2] == 0 and abs(p.y - CY) < 14 and ((dd[1] < 0 and nx - R < FX0 + 2 and dx < 0) or (dd[1] > 0 and nx + R > FX1 - 2 and dx > 0)) then try_door(d) return end
    end
  end
  if not blocked(nx, p.y, R, fly) then p.x = nx else p.vx = 0 end
  if not blocked(p.x, ny, R, fly) then p.y = ny else p.vy = 0 end
  if dx ~= 0 or dy ~= 0 then
    p.walk = (p.walk or 0) + 1
    if p.walk % 8 == 0 then sfx{wave = "noise", freq = 900 * (0.94 + rnd(0.12)), ms = 20, vol = 0.06} end
  end
  local tx, ty = tile_at(p.x, p.y)
  local v = tget(tx, ty)
  if v == 5 and not fly then
    if ROOM.type == "sacrifice" and p.inv == 0 then
      hurt_player(1, "spikes") RUN.sacr = (RUN.sacr or 0) + 1
      if RUN.sacr % 2 == 0 then spawn_pickup(pick({"coin", "soul_heart", "key"}), 200, 170) end
      if RUN.sacr == 5 then spawn_pedestal(pick_item("a"), 200, 100, 0) end
    else hurt_player(1, "spikes") end
  end
  for ox = -1, 1 do for oy = -1, 1 do
    if tget(tx + ox, ty + oy) == 4 then
      local cx, cy = tile_c(tx + ox, ty + oy)
      if dist(cx, cy, p.x, p.y) < 18 then hurt_player(1, "fire_1") end
    end
  end end
  local sb = {6, 4, 5, 7}                 -- up = X, right = A, down = B, left = Y
  for i = 1, 4 do if btnp(sb[i]) then p.sdir = i end end
  local held = false
  for i = 1, 4 do if btn(sb[i]) then held = true if not btn(sb[p.sdir]) then p.sdir = i end end end
  if p.cd > 0 then p.cd -= 1 end
  local charged = p.f.brim or p.f.milk or p.f.knife
  if held and p.stun <= 0 then
    p.face = p.sdir
    if charged then
      p.charge = min(p.charge + 1, p.delay * 3 + 6)
      fam_shoot(DIRV[p.sdir])
    elseif p.cd <= 0 then
      shoot(p.sdir) p.cd = p.delay
    end
  elseif charged and p.charge > 0 then
    local full = p.delay * 3 + 6
    local d = DIRV[p.sdir]
    if p.f.brim then
      if p.charge >= full then
        for s in all(shot_list(p, p.sdir)) do
          local x0, y0 = p.x + s[1] * 8 - s[2] * s[3], p.y - 12 + s[2] * 6 + s[1] * s[3]
          local dx, dy = aim_line(p, x0, y0, s[1], s[2])
          local x1, y1 = line_end(x0, y0, dx, dy, p.f.brimshort and 100 or 400)
          add(LASERS, {x0 = x0, y0 = y0, x1 = x1, y1 = y1, life = 18, w = p.f.big and 7 or 4, dmg = eff_dmg(p), tick = 0, player = true, brim = true, fx = shot_fx(p)})
          if p.f.ipecac or p.f.fetus then explode(x1 - dx * 8, y1 - dy * 8, false, shot_fx(p)) end
        end
        shake(3, 12) sfx{wave = "saw", freq = 70, slide = 30, ms = 600, vol = 0.6}
      end
    elseif p.f.knife then
      KNIFE.out, KNIFE.t, KNIFE.dist, KNIFE.dir = true, 0, 30 + p.charge / full * 140, p.sdir
      sfx{wave = "saw", freq = 600, slide = -300, ms = 120, vol = 0.4}
    else
      local k = p.charge / full
      for s in all(shot_list(p, p.sdir)) do
        local x, y = p.x + d[1] * 6 - s[2] * s[3], p.y - 2 + s[1] * s[3]
        if p.f.tech and not p.f.fetus and not p.f.ipecac then fire_laser(x, y - 8, s[1], s[2], eff_dmg(p) * (0.25 + k * 3.75) / 2, 4, 1 + k * 2)
        else fire_tear(x, y, s[1], s[2], {dmg = eff_dmg(p) * (0.25 + k * 3.75), size = 0.6 + k * 1.4}) end
      end
      sfx{wave = "tri", freq = 640, slide = -300, ms = 90, vol = 0.4}
    end
    p.charge = 0
  end
  if btnp(9) then
    if btn(8) then use_pocket()
    elseif p.bombs > 0 then p.bombs -= 1 drop_bomb(p.x, p.y + 2) end
  end
  if btnp(8) then if btn(9) then use_pocket() else use_active() end end
  for pk in all(ROOM.pick) do
    if pk.k == "pedestal" then
      local near = dist(pk.x, pk.y - 8, p.x, p.y) < 18
      if pk.away and not near then pk.away = nil end
      if pk.item and near and not pk.away then take_pedestal(pk) end
    else
      pk.age = (pk.age or 0) + 1
      if p.f.magnet and not pk.price then local vx, vy = toward(pk, p.x, p.y, 0.4) pk.vx += vx pk.vy += vy end
      pk.vx *= 0.88 pk.vy *= 0.88
      if not blocked(pk.x + pk.vx, pk.y, 5) then pk.x += pk.vx else pk.vx = -pk.vx end
      if not blocked(pk.x, pk.y + pk.vy, 5) then pk.y += pk.vy else pk.vy = -pk.vy end
      if (pk.age or 0) > 10 and dist(pk.x, pk.y, p.x, p.y) < 15 then
        if collect(pk) then del(ROOM.pick, pk) else
          local vx, vy = toward(pk, p.x, p.y, -0.6) pk.vx, pk.vy = vx, vy
        end
      end
    end
  end
  for pr in all(ROOM.props) do
    if dist(pr.x, pr.y, p.x, p.y) < 18 then touch_prop(pr) end
  end
end
function take_pedestal(pk)
  local p, it = P, pk.item
  if pk.price and pk.price > 0 then
    local price = p.f.sale and flr(pk.price / 2) or pk.price
    if p.coins < price then return end
    p.coins -= price
  end
  if pk.heartprice and not p.lost then
    if p.maxhp >= pk.heartprice * 2 then
      p.maxhp -= pk.heartprice * 2 p.hp = min(p.hp, p.maxhp)
    elseif #p.spirit >= 6 then for i = 1, 6 do deli(p.spirit, #p.spirit) end
    else return end
    if total_halves(p) <= 0 then p.hp = 1 end
    p.deals += 1
    sfx{wave = "saw", freq = 90, slide = -40, ms = 500, vol = 0.5}
  end
  pk.item = nil
  pk.price = nil
  if ROOM.choice then for o in all(ROOM.pick) do if o.k == "pedestal" and o.item then o.item = nil emit("smoke", o.x, o.y - 8, 5) end end end
  take_item(it, false, pk)
  if it.k == "the_polaroid" or it.k == "the_negative" then RUN.photo = it.k end
end
function touch_prop(pr)
  local p = P
  pr.cd = (pr.cd or 0) - 1
  if pr.cd > 0 then return end
  if pr.k == "trapdoor" and ROOM.cleared then
    if pr.to > 12 then return end
    next_floor(pr.to)
  elseif pr.k == "light_beam" and ROOM.cleared then next_floor(pr.to)
  elseif pr.k == "big_chest" then
    if pr.win then win_game(pr.final) else next_floor(pr.to) end
  elseif pr.k == "slot_machine" and p.coins > 0 then
    p.coins -= 1 pr.cd = 30 pr.spin = 24
    sfx{wave = "sq50", freq = 300, slide = 600, ms = 200, vol = 0.3}
    after(24, function()
      local r = rnd(1)
      if r < 0.15 then spawn_pickup("coin", pr.x, pr.y + 20) spawn_pickup("coin", pr.x, pr.y + 20) sfx("coin")
      elseif r < 0.22 then spawn_pickup("heart_full", pr.x, pr.y + 20)
      elseif r < 0.28 then spawn_pickup("bomb_pickup", pr.x, pr.y + 20)
      elseif r < 0.31 then spawn_pickup("key", pr.x, pr.y + 20)
      elseif r < 0.33 then spawn_enemy("fly", pr.x, pr.y + 20)
      elseif r < 0.34 then spawn_pedestal(pick_item("t"), pr.x, pr.y + 30, 0)
      else sfx{wave = "sq12", freq = 150, ms = 120, vol = 0.3} end
    end)
  elseif pr.k == "blood_bank" and p.inv == 0 then
    pr.cd = 30
    hurt_player(1, "blood_bank")
    for i = 1, 1 + flr(rnd(2)) do spawn_pickup("coin", pr.x, pr.y + 20) end
  elseif pr.k == "beggar" and p.coins > 0 then
    p.coins -= 1 pr.cd = 20 pr.paid = (pr.paid or 0) + 1
    sfx("coin")
    if rnd(1) < 0.2 then spawn_pickup(pick({"heart_full", "pill_1", "card", "bomb_pickup", "key"}), pr.x, pr.y + 20) end
    if pr.paid >= 8 and rnd(1) < 0.3 then spawn_pedestal(pick_item("t"), pr.x, pr.y + 26, 0) del(ROOM.props, pr) emit("smoke", pr.x, pr.y, 6) end
  end
end
KNIFE = {out = false, t = 0, dist = 0, dir = 3}

function update_tears()
  local p = P
  for t in all(TEARS) do
    t.age += 1
    if t.homing then
      local best, bd = nil, 120
      for e in all(ENEMIES) do local d = dist(e.x, e.y, t.x, t.y) if d < bd and not e.under then best, bd = e, d end end
      if best then
        local vx, vy = toward(t, best.x, best.y, p.ss)
        t.vx = t.vx * 0.85 + vx * 0.15 t.vy = t.vy * 0.85 + vy * 0.15
      end
    end
    if t.wiggle then
      local s = sin(t.age / 12) * 1.6
      t.x += -t.dy * s * 0.6 t.y += t.dx * s * 0.6
    end
    if t.boomer and not t.ipecac and not t.fetus and t.age == max(13, flr(p.range / 2)) then t.vx, t.vy = -t.vx, -t.vy end
    if t.ipecac then t.z = 12 + 28 * sin(-0.5 * min(1, t.age / 30)) end
    t.x += t.vx t.y += t.vy
    t.life -= 1
    if t.life < 6 and t.z > 0 and not t.ipecac then t.z = max(0, t.z - 3) end
    local gone = false
    for e in all(ENEMIES) do
      if not t.hit[e] and not e.under and dist(e.x, e.y + e.z, t.x, t.y) < e.r + 4 * t.size then
        if t.ipecac or t.fetus then explode(t.x, t.y, false, t) gone = true break end
        hit_enemy(e, t.dmg, t.vx, t.vy, t)
        emit("sparks", t.x, t.y, 6, {speed = 2})
        t.hit[e] = true
        if not t.pierce then gone = true break end
      end
      if e.segs and not e.under then
        for s in all(e.segs) do
          if not t.hit[e] and dist(s.x, s.y, t.x, t.y) < 12 * BOSS_SCALE then hit_enemy(e, t.dmg, 0, 0, t) t.hit[e] = true if not t.pierce then gone = true end break end
        end
      end
    end
    if not gone then
      local tx, ty = tile_at(t.x, t.y)
      local v = tget(tx, ty)
      if t.x < FX0 or t.x > FX1 or t.y < FY0 or t.y > FY1 then gone = true
      elseif v ~= 0 and v ~= 5 and v ~= 6 and not t.spectral then
        hit_tile(tx, ty, t.dmg) gone = true
      end
    end
    for pr in all(ROOM.props) do
      if pr.k == "shopkeeper" and dist(pr.x, pr.y, t.x, t.y) < 10 then gone = true end
    end
    if t.life <= 0 then gone = true end
    if gone then
      if t.ipecac or t.fetus or t.bob then if not t.exploded then explode(t.x, t.y, false, t) end end
      emit("sparks", t.x, t.y - (t.z or 0), 3, {color = 7, speed = 1.2, life = 8})
      add(SPLASH, {x = t.x, y = t.y - (t.z or 0), r = flr(4 * t.size), t = 6})
      if not t.ipecac then sfx{wave = "noise", freq = 1400, ms = 25, vol = 0.08} end
      del(TEARS, t)
    end
  end
  if p.f.knife then
    local d = DIRV[KNIFE.dir]
    KFX = shot_fx(p)
    if KNIFE.out then
      KNIFE.t += 1
      local k = KNIFE.t / 16
      local r = (k < 0.5 and k * 2 or (1 - k) * 2) * KNIFE.dist
      KNIFE.x, KNIFE.y = p.x + d[1] * (12 + r), p.y - 8 + d[2] * (12 + r)
      if KNIFE.t >= 16 then KNIFE.out = false end
    else
      local dd = DIRV[p.sdir]
      KNIFE.dir = p.sdir
      KNIFE.x, KNIFE.y = p.x + dd[1] * 14, p.y - 8 + dd[2] * 12
    end
    for e in all(ENEMIES) do
      if dist(e.x, e.y, KNIFE.x, KNIFE.y) < e.r + 6 and e.flash == 0 then hit_enemy(e, eff_dmg(p) * (KNIFE.out and 2 or 1), 0, 0, KFX) end
    end
  end
  for t in all(ETEARS) do
    if t.homing then local vx, vy = toward(t, P.x, P.y - 8, 2) t.vx = t.vx * 0.95 + vx * 0.05 t.vy = t.vy * 0.95 + vy * 0.05 end
    if t.arc then t.vy += 0.06 end
    local sl = ENV.slow > 0 and 0.4 or 1
    t.x += t.vx * sl t.y += t.vy * sl
    t.life -= 1
    local gone = t.life <= 0
    local tx, ty = tile_at(t.x, t.y)
    local v = tget(tx, ty)
    if t.x < FX0 or t.x > FX1 or t.y < FY0 - 4 or t.y > FY1 then gone = true
    elseif v ~= 0 and v ~= 5 and v ~= 6 then gone = true end
    if not gone and dist(t.x, t.y, p.x, p.y - 8) < (t.big and 10 or 8) then hurt_player(edmg(), killer_now or "enemy_tear") gone = true end
    for f in all(p.fam) do
      if f.orb and dist(f.x, f.y, t.x, t.y) < 10 then gone = true end
    end
    if gone then emit("sparks", t.x, t.y, 2, {speed = 1, life = 6}) del(ETEARS, t) end
  end
  for L in all(LASERS) do
    if L.warn and L.warn > 0 then L.warn -= 1
    else
      L.life -= 1
      L.tick += 1
      if L.player then
        if L.tick % 2 == 1 then
          for e in all(ENEMIES) do
            if not e.under and laser_hits(L, e.x, e.y - 8, e.r) then hit_enemy(e, L.dmg * (L.brim and 0.8 or 1), 0, 0, L.fx) end
          end
        end
      elseif laser_hits(L, p.x, p.y - 6, 4) then hurt_player(edmg(), "eye") end
      if L.life <= 0 then del(LASERS, L) end
    end
  end
  for b in all(BOMBS) do
    b.t -= 1
    if b.t <= 0 then del(BOMBS, b) explode(b.x, b.y, b.big) end
  end
  for b in all(BOOMS) do b.age += 1 if b.age >= 24 then del(BOOMS, b) end end
  for g in all(SPLASH) do g.t -= 1 if g.t <= 0 then del(SPLASH, g) end end
  for c in all(CREEP) do
    c.t -= 1
    for e in all(ENEMIES) do if c.t % 10 == 0 and dist(e.x, e.y, c.x, c.y) < c.r then hit_enemy(e, 3, 0, 0) end end
    if c.t <= 0 then del(CREEP, c) end
  end
  local prevx, prevy = p.x, p.y
  local oi, on = 0, 0
  for f in all(p.fam) do if sub(f.k, 1, 3) == "orb" then on += 1 end end
  for f in all(p.fam) do
    f.t += 1
    if f.cd > 0 then f.cd -= 1 end
    if sub(f.k, 1, 3) == "orb" then
      f.orb = true
      oi += 1
      local rr = f.k == "orbfar" and 50 or 32
      local a = f.t * 0.025 + oi / on
      f.x, f.y = p.x + cos(a) * rr, p.y - 6 + sin(a) * rr
      for e in all(ENEMIES) do
        if dist(e.x, e.y, f.x, f.y) < e.r + 6 and f.cd <= 0 then hit_enemy(e, f.k == "orbdagger" and 15 or 4, 0, 0) f.cd = 8 end
      end
    else
      local dd = DIRV[p.face]
      f.x = mid(FX0 + 8, f.x + (prevx - dd[1] * 22 - f.x) * 0.15, FX1 - 8)
      f.y = mid(FY0 + 8, f.y + (prevy - dd[2] * 18 - f.y) * 0.15, FY1 - 4)
      prevx, prevy = f.x, f.y
      if f.k == "demon_baby" and f.cd <= 0 then
        local best, bd = nil, 90
        for e in all(ENEMIES) do local d = dist(e.x, e.y, f.x, f.y) if d < bd then best, bd = e, d end end
        if best then
          local vx, vy = toward(f, best.x, best.y, 5)
          add(TEARS, {x = f.x, y = f.y, vx = vx, vy = vy, life = 30, dmg = 3, z = 8, hit = {}, age = 0, size = 0.7, fam = true, dx = 0, dy = 1})
          f.cd = 12
        end
      end
    end
  end
  for b in all(BLUES) do
    b.t += 1
    b.life = (b.life or 300) - 1
    local best, bd = nil, 999
    for e in all(ENEMIES) do local d = dist(e.x, e.y, b.x, b.y) if d < bd then best, bd = e, d end end
    if best then
      local vx, vy = toward(b, best.x, best.y, b.bird and 2.6 or 2.2)
      b.x += vx + rnd(1) - 0.5 b.y += vy + rnd(1) - 0.5
      if bd < best.r + 4 then
        hit_enemy(best, b.bird and 4 or eff_dmg(p) * 2, 0, 0)
        if not b.bird then del(BLUES, b) end
      end
    else
      b.x += (p.x + cos(b.t / 40) * 20 - b.x) * 0.08 b.y += (p.y - 10 + sin(b.t / 40) * 14 - b.y) * 0.08
    end
    if b.life <= 0 then del(BLUES, b) end
  end
end

function next_floor(n)
  if transitioning() then return end
  RUN.floor_hits = P.hurt_floor
  if not P.hurt_floor then RUN.clean = (RUN.clean or 0) + 1 else RUN.clean = 0 end
  if RUN.clean >= 2 then unlock(7) end
  if not RUN.hearts_taken and FLOOR.n >= 1 then RUN.noheart = (RUN.noheart or 0) + 1 else RUN.noheart = 0 end
  if RUN.noheart >= 2 then unlock(6) end
  RUN.hearts_taken = false
  sfx{wave = "saw", freq = 300, slide = -250, ms = 600, vol = 0.4}
  transition("iris", 30, function()
    P.hurt_floor = false
    gen_floor(n)
    if n > dget(1) then dset(1, n) end
    P.x, P.y = 200, 150
    enter_room(room_at(4, 3))
    floor_card = 70
    streak(FLOOR.name, "", 70, "floor")
    if FLOOR.curse then
      after(72, function() streak(CURSENAME[FLOOR.curse], "", 70, "floor") end)
    end
    if P.f.map then reveal_map(1) end
    if P.f.compass then reveal_map(2) end
    if P.f.xray then open_secrets() end
    jingle("level")
  end)
end
