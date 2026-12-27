do
local function laser_dots(x0, y0, x1, y1, ox, oy)
  local n = math.max(iabs(x1 - x0), iabs(y1 - y0))
  color(7)
  for i = 0, n do
    if (i * 7 + Gm.frame * 13) % 5 == 0 then psetc(x0 + (x1 - x0) * i // n - ox, y0 + (y1 - y0) * i // n - oy, 7) end
  end
end

local function dashed_box(z, ox, oy)
  local perim, lim = 2 * (z.x2 - z.x1 + z.y2 - z.y1) - 2, z.frames * (2 * (z.x2 - z.x1 + z.y2 - z.y1) - 2) // 70
  local phase, p = Gm.tick_n // 10, 0
  local function dash(x, y)
    if (p + phase) % 4 < (p < lim and 3 or 2) then psetc(x - ox, y - oy, 7) end
    p = p + 1
  end
  for y = z.y1, z.y2 - 1 do dash(z.x1, y) end
  for x = z.x1 + 1, z.x2 - 2 do dash(x, z.y2 - 1) end
  for y = z.y2 - 1, z.y1, -1 do dash(z.x2 - 1, y) end
  for x = z.x2 - 2, z.x1 + 1, -1 do dash(x, z.y1) end
end

local function explosion(s, ox, oy)
  Gx.large(s.s.startFrame + s.f, s.x - 8 - ox, s.y - 8 - oy)
end

local function shot_frame(o, d)
  local f, st = o.fr, d.shotType
  if st == 2 then f = (f + 4) >>> 3; if f < 0 then f = 16 elseif f > 15 then f = f - 16 end
  elseif st == 3 then
    if f > 64 then f = f - 1 end
    f = clamp((f - 12) >>> 3, 0, 12)
  end
  return d.startFrame + f
end

local function shake_off(salt)                         -- the shake offset comes from the frame number, never from the game rnd stream
  if Gm.shake <= 0 then return 0 end
  return ((Gm.frame * 40503 + salt * 9973) >>> 3) % (2 * Gm.shake + 1) - Gm.shake
end

local function seen(x, y) return x > -16 and x < VW + 16 and y > -16 and y < VH + 16 end

local function draw_worm(w, ox, oy)
  local tx, ty = ftoi(w.x) - 7 - ox, ftoi(w.y) - 5 - oy
  local d, s = Wm.cur(w), w.wp[w.cur]
  w.green = false
  if s.loading == 0 and d.sight then
    local x1, y1, on = Wm.sight(w)
    local fx, fy = tx + ox + 7, ty + oy + 4
    if d.beam and w.c.fire then color(7); line(x1 - ox, y1 - oy, fx - ox, fy - oy)
    elseif d.laserSight then laser_dots(fx, fy, x1, y1, ox, oy) end
    w.green = on
  end
  if w.rope.out then
    line(tx + 7, ty + 4, ftoi(w.rope.x) - ox, ftoi(w.rope.y) - oy)
    Gx.large(84, ftoi(w.rope.x) - ox - 1, ftoi(w.rope.y) - oy - 1)
  end
  if d.fireCone > 0 and w.cone > 0 then
    local af, o = Wm.angle_frame(w), TCD.CONEOFF[w.dir + 1][Wm.angle_frame(w) + 1]
    local i = w.dir * 7 + af
    Gx.spr(Gx.CI[i], Gx.CM[i], 16, 16, tx + o[1], ty + o[2])
  end
  local i = (w.id - 1) * 42 + w.dir * 21 + w.frame
  local hurt = w.hurt > 0 and w.hurt % 2 == 0
  Gx.spr(Gx.WI[i], Gx.WM[i], 16, 16, tx, ty)
  if hurt then color(7); rect(tx, ty, tx + 15, ty + 15) end
end

function Rn.world()
  local ox = Cam.fit_x(Cam.x + shake_off(1))
  local oy = Cam.fit_y(Cam.y + shake_off(2))
  cls(0); color(7)
  M.draw(ox, oy)
  if Opt.mode == 3 and Gm.zone.x1 then dashed_box(Gm.zone, ox, oy) end
  for _, b in ipairs(Bn.list) do
    if b.timer > TCK.BonusFlickerTime or Gm.tick_n & 3 == 0 then Gx.small(TCD.BONUS[b.frame + 1].frame, ftoi(b.x) - 3 - ox, ftoi(b.y) - 3 - oy) end
  end
  for _, s in ipairs(Gm.so) do if seen(s.x - ox, s.y - oy) then explosion(s, ox, oy) end end
  for _, o in ipairs(Gm.wo) do
    local x, y, d = ftoi(o.x) - ox, ftoi(o.y) - oy, o.d
    if seen(x, y) then
      if d.startFrame > -1 then Gx.small(shot_frame(o, d), x - 3, y - 3)
      elseif o.fr > 0 then psetc(x, y, 7) end
    end
  end
  for _, o in ipairs(Gm.no) do
    local x, y, t = ftoi(o.x) - ox, ftoi(o.y) - oy, o.t
    if seen(x, y) then
      if t.startFrame > 0 then Gx.small(t.startFrame + o.fr, x - 3, y - 3) else psetc(x, y, 7) end
    end
  end
  for _, w in ipairs(Gm.worms) do if w.vis and seen(ftoi(w.x) - ox, ftoi(w.y) - oy) then draw_worm(w, ox, oy) end end
  local p = Gm.worms[1]
  if p and p.vis then
    local a = ftoi(p.aim)
    Gx.small(p.green and 44 or 43, ftoi(p.x) - 1 + ftoi(DX[a] * 16) - ox, ftoi(p.y) - 2 + ftoi(DY[a] * 16) - oy)
    if p.c.change then Gx.text4(Wm.cur(p).name, ftoi(p.x) - #Wm.cur(p).name * 2 + 1 - ox, ftoi(p.y) - 10 - oy) end
  end
end
end
