do
-- Ninja rope, after OpenLiero ninjarope.cpp. Lengths are in 1/16 px.
function Rp.new() return { out = false, attached = false, x = 0, y = 0, vx = 0, vy = 0, len = K.NRInitialLength } end

function Rp.throw(w)
  local r, a = w.rope, ftoi(w.aim)
  r.out, r.attached = true, false
  r.x, r.y = w.x, w.y
  r.vx, r.vy = DX[a] << K.NRThrowVel, DY[a] << K.NRThrowVel
  r.len = K.NRInitialLength
  Snd.play("throw")
end

function Rp.process(w)
  local r = w.rope
  if not r.out then return end
  r.x = r.x + r.vx; r.y = r.y + r.vy
  local ix, iy = ftoi(r.x), ftoi(r.y)
  local anchor
  for _, o in ipairs(Gm.worms) do
    if o ~= w and Ob.worm_hit(ix, iy, 1, o) then anchor = o; break end
  end
  local dx, dy = r.x - w.x, r.y - w.y
  local fx, fy = td(dx << K.NRForceShl, K.NRForceDiv), td(dy << K.NRForceShl, K.NRForceDiv)
  local cur = (vlen(ftoi(dx), ftoi(dy)) + 1) << K.NRForceLenShl
  if ix <= 0 or ix >= LW - 1 or iy <= 0 or iy >= LH - 1 or M.solid(ix, iy) then
    if not r.attached then
      r.len, r.attached = K.NRAttachLength, true
      if M.dirt(ix, iy) then for _ = 1, 11 do Ob.particle(NO_DEBRIS, rndi(128), 0, 0, r.x, r.y, w.id) end end
    end
    r.vx, r.vy = 0, 0
  elseif anchor then
    if not r.attached then r.len, r.attached = K.NRAttachLength, true end
    if cur > r.len then anchor.vx = anchor.vx - td(fx, cur); anchor.vy = anchor.vy - td(fy, cur) end
    r.vx, r.vy, r.x, r.y = anchor.vx, anchor.vy, anchor.x, anchor.y
  else
    r.attached = false
  end
  if r.attached then
    if cur > r.len then w.vx = w.vx + td(fx, cur); w.vy = w.vy + td(fy, cur) end
  else
    r.vy = r.vy + K.NinjaropeGravity
    if cur > r.len then r.vx = r.vx - td(fx, cur); r.vy = r.vy - td(fy, cur) end
  end
end
end
