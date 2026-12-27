do
-- Worm weapons are ported from OpenLiero worm.cpp.
function Wm.slot(id) return { id = id, ammo = 0, delay = 0, loading = 0 } end
function Wm.cur(w) return WP[w.wp[w.cur].id] end

function Wm.cycle(w, dir)
  w.cur = (w.cur - 1 + dir) % #w.wp + 1
end

function Wm.weapon_change(w)
  if not w.keychange then                              -- The first "change" tick clears held left and right, except for a human, who presses START and a direction together.
    if not w.human then w.c.l, w.c.r = false, false end
    w.keychange = true
  end
  w.cone, w.animate = 0, false
  if Wm.once(w, "l") then Wm.cycle(w, -1) end
  if Wm.once(w, "r") then Wm.cycle(w, 1) end
end

function Wm.weapons(w)
  for _, s in ipairs(w.wp) do if s.delay >= 0 then s.delay = s.delay - 1 end end
  local s, d = w.wp[w.cur], Wm.cur(w)
  if s.ammo <= 0 then s.loading, s.ammo = reload_ticks(d), d.ammo end
  if s.loading > 0 then
    s.loading = s.loading - 1
    if s.loading <= 0 and d.playReloadSound then Snd.play("reloaded") end
  end
  if w.cone > 0 then w.cone = w.cone - 1 end
  if w.shell > 0 then
    w.shell = w.shell - 1
    if w.shell <= 0 then Ob.particle(NO_SHELL, 0, rndi(16000) - 8000, -rndi(20000), w.x, w.y, w.id, true); Snd.play("dropshel") end
  end
end

function Wm.fire(w)
  local s, d = w.wp[w.cur], Wm.cur(w)
  s.ammo = s.ammo - 1
  s.delay = d.delay
  w.cone = d.fireCone
  local a = ftoi(w.aim)
  local fx = w.x + DX[a] * (d.detectDistance + 5)
  local fy = w.y + DY[a] * (d.detectDistance + 5) - FR
  if d.leaveShells > 0 and rndi(d.leaveShells) == 0 then w.shell = d.leaveShellDelay end
  if d.lsnd then Snd.play(d.lsnd) end
  local speed, fvx, fvy = d.speed, 0, 0
  if d.affectByWorm then
    if speed < 100 then speed = 100 end
    fvx, fvy = td(w.vx * 100, speed), td(w.vy * 100, speed)
  end
  for _ = 1, d.parts do Ob.fire(d, a, fvx, fvy, fx, fy, w.id, speed) end
  w.vx = w.vx - td(DX[a] * d.recoil, 100)
  w.vy = w.vy - td(DY[a] * d.recoil, 100)
end

function Wm.steer(w)
  w.steer_n, w.steer_x, w.steer_y = 0, 0, 0
  local d = Wm.cur(w)
  if d.shotType ~= 2 then return end
  for _, o in ipairs(Gm.wo) do
    if o.d == d and o.owner == w.id then
      if w.c.l then o.fr = o.fr - (Gm.tick_n & 1) - 1 end
      if w.c.r then o.fr = o.fr + (Gm.tick_n & 1) + 1 end
      o.fr = o.fr & 127
      w.movable = false
      w.steer_n, w.steer_x, w.steer_y = w.steer_n + 1, w.steer_x + ftoi(o.x), w.steer_y + ftoi(o.y)
    end
  end
end

function Wm.sight(w)
  local a = ftoi(w.aim)
  local x, y = w.x + DX[a] * 6, w.y + DY[a] * 6 - FR
  local ix, iy
  repeat
    x, y = x + DX[a], y + DY[a]
    ix, iy = ftoi(x), ftoi(y)
    for _, o in ipairs(Gm.worms) do if o ~= w and Ob.worm_hit(ix, iy, 0, o) then return ix, iy, true end end
  until x < 0 or y < 0 or x >= itof(LW) or y >= itof(LH) or M.solid(ix, iy)
  return ix, iy, false
end
end
