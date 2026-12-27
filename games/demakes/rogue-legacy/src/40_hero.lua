H_SPEED = 500
H_JUMP = 1180
H_JUMPDECEL = 5000
GRAVITY = 1830
TERMINAL = 2000
H_KNOCK_X, H_KNOCK_Y = 300, 450
H_INVINC = 1.0
H_AIRBOUNCE = 1425
H_AIRDMG = 0.5
H_DAMAGE = 25
H_HEALTH, H_MANA = 100, 100
H_GROUND_REACH = 10
ENEMY_KNOCK = {300, 360}
ENEMY_KNOCK_AIR = {90, 90}
TICK = 3
SWING = {frames = {2, 3, 4, 6, 7, 8, 9, 10}, box = {[6] = 1, [7] = 1, [8] = 2, [9] = 2}}
DOWNS = {frames = {1, 3, 5, 5, 6, 7, 8, 9}, box = {[5] = 3}}
H_W, H_H = 16, 26
HURT_W, HURT_H = 14, 22
ATK_BOX = {{-7, -49.3, 53.3, 50}, {-7, -12.7, 53.3, 12.7}, {-4.3, -3.3, 14, 30.7}}
AXE_COST, AXE_SPEED, AXE_ANGLE = 15, 1050, -74
AXE_DELAY = 0.5

function new_hero(x, y, heir)
  local s = heir and heir.scale or 1
  local h = {
    x = x, y = y, vx = 0, ax = 0, vy = 0, face = 1, speed = 0,
    w = H_W * s, h = H_H * s, scale = s, heir = heir,
    hp = H_HEALTH, maxhp = H_HEALTH, mp = H_MANA, maxmp = H_MANA,
    ground = false, jumping = false, state = "idle",
    atk = nil, atkt = 0, airatk = false, inv = 0, castdelay = 0, flash = 0, walkt = 0, land = 0, dead = false,
  }
  return h
end
function hero_body(h) return {x = h.x - h.w / 2, y = h.y - h.h, w = h.w, h = h.h} end
function hero_hurtbox(h) local s = h.scale return {x = h.x - HURT_W * s / 2, y = h.y - HURT_H * s, w = HURT_W * s, h = HURT_H * s} end
function hero_frame(h)
  if not h.atk then return nil end
  local fd = h.atk == "down" and DOWNS or SWING
  return fd.frames[h.atkt // TICK + 1], fd
end
function hero_attack_box(h)
  local f, fd = hero_frame(h)
  if not f or not fd.box[f] then return nil end
  local b, s = ATK_BOX[fd.box[f]], h.scale
  local bx = h.face > 0 and b[1] * s or -(b[1] + b[3]) * s
  return {x = h.x + bx, y = h.y + b[2] * s, w = b[3] * s, h = b[4] * s}
end

KEY_JUMP, KEY_ATTACK, KEY_SPELL = BTN_B, BTN_Y, BTN_A
function hero_input(h)
  local l, r = btn(0), btn(1)
  if l or r then
    local sp = H_SPEED * (h.heir and h.heir.speedmod or 1)
    if r then h.speed, h.dir = sp, 1 elseif l then h.speed, h.dir = sp, -1 end
    if not h.atk then h.face = h.dir end
  else
    h.speed = 0
  end
  if btnp(KEY_JUMP, -1) and h.ground then
    h.vy, h.jumping, h.ground = -H_JUMP, true, false
    sfx{wave = "sq25", freq = vary(260 / h.scale), slide = 700, ms = 90, vol = 0.35}
  end
  if not h.atk and btnp(KEY_ATTACK, -1) then
    if not h.ground and btn(3) then
      h.atk, h.atkt, h.airatk = "down", -1, true
    else
      h.atk, h.atkt = h.ground and "swing" or "airswing", -1   -- The start value -1 shows the first frame in the same update as the button press.
    end
    h.hitlist = {}
  end
  if btnp(KEY_SPELL, -1) and h.castdelay <= 0 then hero_cast(h) end
end

function hero_cast(h)
  if h.mp < AXE_COST then sfx{wave = "sq12", freq = 110, ms = 120, vol = 0.3} return end
  h.mp -= AXE_COST
  h.castdelay = AXE_DELAY
  h.casting = 8
  local s = h.scale
  local a = AXE_ANGLE * math.pi / 180
  local vx = math.cos(a) * AXE_SPEED * h.face
  local vy = math.sin(a) * AXE_SPEED
  add(shots, {kind = "axe", x = h.x + 50 * PX * s * h.face, y = h.y - h.h / 2 - 50 * PX * s, vx = vx, vy = vy, weighted = true, rot = 0,
    rotv = 10 * 60, r = 8 * s, dmg = H_DAMAGE, friendly = true, life = 10 * 60, hit = {}})
  sfx{wave = "saw", freq = vary(420), slide = -200, ms = 140, vol = 0.35}
  popup("-15 mp", h.x, h.y - h.h - 10)
end

function hero_update(h)
  if h.dead then return end
  if h.state ~= "hurt" then hero_input(h) end
  if h.ax < 0 then h.ax += 200 * DT elseif h.ax > 0 then h.ax -= 200 * DT end
  if abs(h.ax) < 3.6 then h.ax = 0 end
  local b = hero_body(h)
  local walk = (h.state == "hurt" and 0 or h.speed * (h.dir or h.face)) * K
  local hx = move_body(b, walk + h.ax * K, 0)
  if hx then h.speed = 0 end
  if h.atk then
    h.atkt += 1
    local fd = h.atk == "down" and DOWNS or SWING
    if h.atkt == 3 * TICK then
      if h.atk == "down" then sfx{wave = "noise", freq = 900, slide = -500, ms = 90, vol = 0.3}
      else sfx{wave = "noise", freq = vary(1400), slide = -900, ms = 70, vol = 0.35} end
    end
    if h.atkt >= #fd.frames * TICK then
      if h.atk == "down" then h.airatk = false end
      h.atk = nil
    end
  end
  if h.inv > 0 then h.inv -= DT end
  if h.castdelay > 0 then h.castdelay -= DT end
  if h.casting then h.casting -= 1 if h.casting <= 0 then h.casting = nil end end
  if h.flash > 0 then h.flash -= 1 end
  if h.state ~= "hurt" and not h.ground and h.vy < 0 and (not btn(KEY_JUMP) or (h.atk == "down" and not h.airatk)) then
    h.vy += H_JUMPDECEL * DT
  end
  h.vy = min(h.vy + GRAVITY * DT, TERMINAL)
  local _, hy = move_body(b, 0, h.vy * K)
  if hy and h.vy < 0 then h.vy = 0 end
  local was = h.ground
  h.ground = false
  if h.vy >= 0 then
    local fy = floor_below(b, H_GROUND_REACH * PX)
    if fy then
      b.y = fy - b.h
      h.ground = true
      if not was then hero_land(h) end
      h.vy = 0
    end
  end
  h.x, h.y = b.x + b.w / 2, b.y + b.h
  if h.ground and h.speed > 0 and h.state ~= "hurt" then h.walkt += 1 else h.walkt = 0 end
  if h.land > 0 then h.land -= 1 end
end

function hero_land(h)
  if h.state == "hurt" then h.inv = H_INVINC end
  if h.airatk then h.airatk = false h.atk = nil end
  h.ax = 0
  h.jumping = false
  h.state = "idle"
  h.land = 4
  sfx{wave = "noise", freq = 160 / h.scale, ms = 50, vol = 0.25}
  emit("dust", h.x, h.y, 3, {speed = 0.6})
end

function hero_hurt(h, dmg, fromx, src)
  if h.state == "hurt" or h.inv > 0 or h.dead then return end
  h.hp -= dmg
  h.flash = 6
  h.state = "hurt"
  h.atk, h.airatk = nil, false
  h.speed = 0
  local km = h.heir and h.heir.knock or 1
  h.ax = (fromx > h.x and -H_KNOCK_X or H_KNOCK_X) * km
  h.vy = -H_KNOCK_Y * km
  h.ground = false
  local shown = (h.heir and heir_has(h.heir, 25)) and dmg * 100 + flr(rnd(99)) + 1 or dmg
  popup("-" .. shown, h.x, h.y - h.h - 12, 36, 2)
  sfx{wave = "sq50", freq = 220, slide = -160, ms = 160, vol = 0.45}
  sfx("hurt")
  emit("sparks", h.x, h.y - h.h / 2, 8)
  if h.hp <= 0 then
    h.hp = 0
    h.dead = true
    h.killer = src
  end
end

function hero_hit_enemy(h, e)
  if h.hitlist[e] then return end
  h.hitlist[e] = true
  local dmg = H_DAMAGE
  local kb = ENEMY_KNOCK
  if h.atk == "down" then
    dmg = flr(dmg * H_AIRDMG)
    kb = ENEMY_KNOCK_AIR
    if h.airatk then
      h.airatk = false
      h.vy = -H_AIRBOUNCE
      sfx{wave = "sq25", freq = 520, slide = 500, ms = 80, vol = 0.35}
    end
  end
  local m = h.heir and h.heir.enemyknock or 1
  enemy_hit(e, dmg, h.x, {kb[1] * m, kb[2] * m}, false, m == 0)
end
