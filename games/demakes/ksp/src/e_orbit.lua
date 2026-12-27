
-- 2D Kepler orbit in the parent's inertial frame (a<0: hyperbola, w: argument of periapsis, M: mean anomaly, dir: +1 ccw or -1 cw).
function elems(mu, x, y, vx, vy)
  local r = msqrt(x * x + y * y)
  local v2 = vx * vx + vy * vy
  local h = x * vy - y * vx
  -- Minimum for h (semi-latus rectum floor). A nearly radial path gives 0 and then inf/NaN in float32.
  local hmin = msqrt(mu * 1000)
  if mabs(h) < hmin then
    -- The factor 1.001 prevents endless recursion when float32 rounds h below hmin.
    local dv = ((h >= 0 and hmin or -hmin) * 1.001 - h) / r
    return elems(mu, x, y, vx - y / r * dv, vy + x / r * dv)
  end
  local rv = x * vx + y * vy
  local k = v2 - mu / r
  local ex, ey = (k * x - rv * vx) / mu, (k * y - rv * vy) / mu
  local e = msqrt(ex * ex + ey * ey)
  local en = v2 / 2 - mu / r
  -- Near a parabola, e must match the sign of the energy. An ellipse with positive energy has no mean motion.
  if mabs(e - 1) < 1e-4 then e = en < 0 and 1 - 1e-4 or 1 + 1e-4 end
  local a = -mu / (2 * en)
  local dir = h >= 0 and 1 or -1
  local w = e > 1e-6 and math.atan(ey, ex) or math.atan(y, x)
  local nu = wrapa(dir * (math.atan(y, x) - w))
  local o = {a = a, e = e, w = w, dir = dir, mu = mu}
  if e < 1 then
    local E = 2 * matan(msqrt((1 - e) / (1 + e)) * math.tan(nu / 2))
    o.M = E - e * msin(E)
    o.n = msqrt(mu / (a * a * a))
    o.P = TAU / o.n
  else
    local t = msqrt((e - 1) / (e + 1)) * math.tan(nu / 2)
    t = mid(-0.999999, t, 0.999999)
    local H = 2 * 0.5 * mlog((1 + t) / (1 - t))
    o.M = e * sinh(H) - H
    o.n = msqrt(mu / (-a * a * a))
  end
  return o
end
function pe_ap(o) if o.e < 1 then return o.a * (1 - o.e), o.a * (1 + o.e) end return o.a * (1 - o.e), 1e30 end
function nu_of(o, M)
  local e = o.e
  if e < 1 then
    M = wrapa(M)
    local E = e > 0.8 and PI * sgn(M) or M
    for i = 1, 12 do
      local d = (E - e * msin(E) - M) / (1 - e * mcos(E))
      E = E - d
      if mabs(d) < 1e-6 then break end
    end
    return 2 * math.atan(msqrt(1 + e) * msin(E / 2), msqrt(1 - e) * mcos(E / 2))
  end
  local H = M / e
  if mabs(M) > 6 then H = sgn(M) * mlog(2 * mabs(M) / e + 1.8) end
  for i = 1, 30 do
    local d = (e * sinh(H) - H - M) / (e * cosh(H) - 1)
    H = H - d
    if mabs(d) < 1e-6 then break end
  end
  return 2 * matan(msqrt((e + 1) / (e - 1)) * tanh(H / 2))
end
function state_at_nu(o, nu)
  local e, mu = o.e, o.mu
  local p = o.a * (1 - e * e)
  local r = p / (1 + e * mcos(nu))
  local ph = o.w + o.dir * nu
  local c, s = mcos(ph), msin(ph)
  local k = msqrt(mu / p)
  local vr, vt = k * e * msin(nu), k * (1 + e * mcos(nu))
  return r * c, r * s, vr * c - o.dir * vt * s, vr * s + o.dir * vt * c, r
end
function state_of(o, M) return state_at_nu(o, nu_of(o, M or o.M)) end
function nu_max(o, rmax)
  if o.e < 1 then return PI end
  local p = o.a * (1 - o.e * o.e)
  local c = (p / rmax - 1) / o.e
  return math.acos(mid(-1, c, 1))
end

function body_pos(i)
  local b = BODY[i]
  if not b.par then return 0, 0, 0, 0 end
  local c, s, v = mcos(b.th), msin(b.th), b.n_ * b.a
  return b.a * c, b.a * s, -v * s, v * c
end
function body_pos_dt(i, dt)
  local b = BODY[i]
  local th = b.th + b.n_ * dt
  local c, s, v = mcos(th), msin(th), b.n_ * b.a
  return b.a * c, b.a * s, -v * s, v * c
end
function advance_bodies(dt)
  for i = 1, #BODY do
    local b = BODY[i]
    if b.par then b.th = (b.th + b.n_ * dt) % TAU end
    b.rang = (b.rang + TAU / b.rot * dt) % TAU
  end
end
function body_abs(i)
  local x, y = 0, 0
  while BODY[i].par do
    local bx, by = body_pos(i)
    x, y = x + bx, y + by
    i = BODY[i].par
  end
  return x, y
end
