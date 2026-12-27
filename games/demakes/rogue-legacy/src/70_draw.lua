local function draw_scaled(f, x, y, flip, fl, s, sx, sy)
  sx, sy = s * (sx or 1), s * (sy or 1)
  if sx == 1 and sy == 1 then drawf(f, x, y, flip, fl) return end
  local img = fl and f.flash or f.img
  local ox, oy = (f.w / 2 - f.ax) * sx, (f.h / 2 - f.ay) * sy
  if flip then ox = -ox end
  rspr(img, x + ox, y + oy, 0, {flip and -sx or sx, sy})
end

function hero_pic(h)
  if h.dead then return HERO.dead end
  if h.state == "hurt" then return HERO.hurt end
  local f = hero_frame(h)
  if f then
    if h.atk == "down" then return HERO.down[f <= 3 and 1 or 2] end
    local pose = f <= 4 and 1 or f <= 7 and 2 or 3
    if h.atk == "airswing" then return HERO.airswing[pose] end
    if h.ground and h.speed > 0 then return HERO.swingwalk[(pose - 1) * 4 + (h.walkt // 6) % 4 + 1] end
    return HERO.swing[pose]
  end
  if h.casting then return HERO.cast end
  if not h.ground then return h.vy < 0 and HERO.jump or HERO.fall end
  if h.speed > 0 then return HERO.walk[(h.walkt // 6) % 4 + 1] end
  return HERO.idle[(tick // 36) % 2 + 1]
end

function draw_hero(h)
  if h.inv > 0 and not h.dead and (tick // 3) % 2 == 0 then return end
  local f = hero_pic(h)
  local y = h.y
  local hr = h.heir
  draw_scaled(f, h.x, y, h.face < 0, h.flash > 0 and not h.dead, h.scale, hr and hr.sx or 1, hr and hr.sy or 1)
  local fr = hero_frame(h)
  if fr and h.atk ~= "down" and fr >= 6 and fr <= 9 then
    local s, f = h.scale, h.face
    local pts = {}
    if fr <= 7 then
      local cx, cy, r0 = h.x, h.y - 16 * s, 40 * s
      local a0, a1 = fr == 6 and 0.30 or 0.16, fr == 6 and -0.05 or -0.12
      for i = 0, 8 do local a = a0 + (a1 - a0) * i / 8 add(pts, {cx + cos(a) * r0 * f, cy + sin(a) * r0 * 0.9}) end
    else
      local y0, x0 = h.y - 6 * s, fr == 8 and 16 or 28
      add(pts, {h.x + x0 * s * f, y0}) add(pts, {h.x + 44 * s * f, y0 - 1})
    end
    for pass = 1, 2 do
      for i = 2, #pts do
        local p, q = pts[i - 1], pts[i]
        if pass == 1 then for d = -2, 2 do line(p[1], p[2] + d, q[1], q[2] + d, 0) end
        else line(p[1], p[2], q[1], q[2], 7) line(p[1], p[2] + 1, q[1], q[2] + 1, 7) end
      end
    end
  end
end

local ANIMS = {skeleton = SKELETON, knight = KNIGHT, eyeball = EYEBALL}
function draw_enemy(e)
  local A = ANIMS[e.kind]
  local f
  if e.flash > 0 and A.hurt then f = A.hurt
  elseif e.anim == "walk" then f = A.walk[(e.age // 6) % #A.walk + 1]
  elseif A[e.anim] then f = A[e.anim]
  elseif e.kind == "eyeball" then f = A.idle[(e.age // 40) % 2 + 1]
  else f = A.walk and A.walk[1] end
  if type(f) == "table" and f[1] then f = f[1] end
  local y = e.y
  if e.kind == "eyeball" then y += sin(e.age / 90 + e.bob) * 2 end
  drawf(f, e.x, y, e.face < 0, e.flash > 0)
end

function draw_shot(s)
  if s.kind == "bone" then rspr(BONE.img, s.x, s.y, s.rot / 360)
  elseif s.kind == "axe" then rspr(AXE.img, s.x, s.y, -s.rot / 360 * sgn(s.vx), hero.scale)
  elseif s.kind == "eye" then
    local sp = sqrt(s.vx * s.vx + s.vy * s.vy)
    local ux, uy = s.vx / sp, s.vy / sp
    for i = 3, 1, -1 do circfill(s.x - ux * i * 2.5, s.y - uy * i * 2.5, 4.5 - i * 0.6, 0) end
    circfill(s.x, s.y, 5.5, 0)
    for i = 3, 1, -1 do circfill(s.x - ux * i * 2.5, s.y - uy * i * 2.5, 3 - i * 0.6, 7) end
    circfill(s.x, s.y, 3.5, 7)
    pset(s.x + ux - uy, s.y + uy + ux, 0)
  else
    local d = sgn(s.vx)
    for i = 0, 2 do
      local x = s.x - d * i * 5
      circfill(x, s.y, 9 - i * 2, 0)
      circ(x, s.y, 8 - i * 2, 7)
      rectfill(x - d * 9, s.y - 9, x - d * 2, s.y + 9, 0)
    end
    for i = 0, 2 do local x = s.x - d * i * 5 circ(x, s.y, 8 - i * 2, 7) end
    rectfill(s.x - d * 18, s.y - 10, s.x - d * 12, s.y + 10, 0)
  end
end

function draw_world()
  cls(0)
  local sw, sh = width(), height()
  camera(cam.x, cam.y)
  local cx0, cy0 = max(0, flr(cam.x / T)), max(0, flr(cam.y / T))
  sheet(1) map(cx0, cy0, cx0 * T, cy0 * T, sw // T + 2, sh // T + 2) sheet(0)
  if cam.x < 0 then rectfill(cam.x, cam.y, -1, cam.y + sh, 7) end
  if cam.y < 0 then rectfill(cam.x, cam.y, cam.x + sw, -1, 7) end
  if cam.x + sw > MAP_W * T then rectfill(MAP_W * T, cam.y, cam.x + sw, cam.y + sh, 7) end
  if cam.y + sh > MAP_H * T then rectfill(cam.x, MAP_H * T, cam.x + sw, cam.y + sh, 7) end
  for d in all(DECOR) do if abs(d[2] - cam.x - sw / 2) < sw / 2 + 40 then drawf(d[1], d[2], d[3]) end end
  for i, tc in ipairs(TORCHES) do drawf(TORCH[(tick // 8 + i) % 2 + 1], tc[1], tc[2]) end
  for c in all(coins) do drawf(COIN, c.x, c.y + 3) end
  for e in all(enemies) do draw_enemy(e) end
  draw_hero(hero)
  for s in all(shots) do draw_shot(s) end
  particles()
  if DEBUG_HITBOX == 1 then draw_boxes() end
  camera()
  draw_hud(sw, sh)
end

function draw_boxes()
  local function bx(b, thick)
    if not thick then
      drawmode("xor") rect(flr(b.x), flr(b.y), flr(b.x + b.w - 1), flr(b.y + b.h - 1), 7) drawmode()
      return
    end
    rect(b.x, b.y, b.x + b.w - 1, b.y + b.h - 1, 7)
    if thick then rect(b.x + 1, b.y + 1, b.x + b.w - 2, b.y + b.h - 2, 7) rect(b.x - 1, b.y - 1, b.x + b.w, b.y + b.h, 0) end
  end
  bx(hero_hurtbox(hero))
  local ab = hero_attack_box(hero)
  if ab then bx(ab, true) end
  for e in all(enemies) do
    local eb, wb = enemy_body(e), enemy_weapon_box(e)
    bx(eb)
    if wb.h < eb.h then bx(wb) end
  end
  for s in all(shots) do bx({x = s.x - s.r, y = s.y - s.r, w = 2 * s.r, h = 2 * s.r}, true) end
end

function draw_hud(sw, sh)
  local x, y = 6, 5
  rectfill(x - 3, y - 3, x + 150, y + 38, 0)
  local function bar(yy, v, m, solid)
    local w = 96
    rect(x, yy, x + w + 1, yy + 7, 7)
    if solid and hero.flash > 0 then rectfill(x - 2, yy - 2, x + w + 3, yy + 9, 7) rectfill(x + 1, yy + 1, x + w, yy + 6, 0) end
    local fw = flr(w * mid(0, v / m, 1))
    if fw > 0 then
      if solid then rectfill(x + 1, yy + 1, x + fw, yy + 6, 7)
      else for i = x + 1, x + fw, 2 do line(i, yy + 1, i, yy + 6, 7) end end
    end
    print(flr(v) .. "/" .. m, x + w + 6, yy - 1, 7)
  end
  if not heir_has(current, 30) then bar(y, hero.hp, hero.maxhp, true) end
  bar(y + 11, hero.mp, hero.maxmp, false)
  drawf(COINBIG, x + 5, y + 34)
  print(tostr(gold), x + 14, y + 24, 7)
  drawf(ICON_AXE, x + 70, y + 36)
  print(tostr(AXE_COST), x + 80, y + 26, 7)
end
