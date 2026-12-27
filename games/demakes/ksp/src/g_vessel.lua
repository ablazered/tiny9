
-- v = {kind = "ship"|"kerbal"|"debris"|"flag", name, body, x, y, vx, vy, hd, om, landed, lon, lhd, orb, stack, crew, thr, sas}
function vlayout(v)
  -- positions of every node in art px: ox right of the axis, oy down from the top
  local st = v.stack
  local y = 0
  v.W = 8
  for i, nd in ipairs(st) do
    local p = PART[nd.p]
    nd.ox, nd.oy = 0, y + p.hh / 2
    nd.top, nd.bot = y, y + p.hh
    y += p.hh - 1
    v.W = max(v.W, p.w)
  end
  v.H = max(1, y)
  local low = y
  for i, nd in ipairs(st) do
    if nd.rad then
      local host = PART[nd.p]
      local hw = host.w / 2
      local list = nd.rad.list
      local root = PART[list[1].p]
      local k = root.k
      if k == "rdec" then
        local yy = nd.top + 1
        local bw = 4
        for j = 2, #list do bw = max(bw, PART[list[j].p].w) end
        list[1].ox, list[1].oy = hw + 2, nd.top + 6
        for j = 2, #list do
          local q = PART[list[j].p]
          list[j].ox, list[j].oy = hw + 4 + bw / 2, yy + q.hh / 2
          yy += q.hh - 1
        end
        low = max(low, yy)
        v.W = max(v.W, 2 * (hw + 4 + bw))
      else
        for j, r in ipairs(list) do
          local q = PART[r.p]
          if q.k == "fin" then r.ox, r.oy = hw + q.w / 2 - 1, nd.bot - q.hh / 2 - 1
          elseif q.k == "leg" then r.ox, r.oy = hw + q.w / 2 - 1, nd.bot + q.hh * 0.3 low = max(low, nd.bot + q.hh * 0.8)
          else r.ox, r.oy = hw + q.w / 2, nd.top + q.hh / 2 + 1 + (j - 1) * 4 end
          v.W = max(v.W, 2 * (hw + q.w))
        end
      end
    end
  end
  v.Hlow = low
end
VPARTS = setmetatable({}, {__mode = "k"})
function vparts(v)
  local L = VPARTS[v]
  if L and L.st == v.stack and L.len == #v.stack then return L end
  L = {st = v.stack, len = #v.stack, n = {}, k = {}, eng = {}, tank = {}, chute = {}}
  each_node(v.stack, function(nd, k)
    local i, q = #L.n + 1, PART[nd.p].k
    L.n[i], L.k[i] = nd, k
    if q == "eng" or q == "srb" then add(L.eng, i) elseif q == "tank" then add(L.tank, i) elseif q == "chute" or q == "rchute" then add(L.chute, i) end
  end)
  VPARTS[v] = L
  return L
end
function vrecalc(v)
  VPARTS[v] = nil
  if v.kind ~= "ship" and v.kind ~= "debris" then return end
  vlayout(v)
  local m, my = 0, 0
  each_node(v.stack, function(nd, k) local p = PART[nd.p] local mm = (p.m + nd.fuel) * k m += mm my += mm * nd.oy end)
  v.m = max(0.01, m)
  v.com = my / v.m
  local I, tq, cda, fins, legs, ctrl, crewcap, ant = 0, 0, 0, 0, 0, false, 0, false
  local tlist = {}
  each_node(v.stack, function(nd, k)
    local p = PART[nd.p]
    local d = (nd.oy - v.com) / ART
    I += (p.m + nd.fuel) * k * (d * d + 0.4)
    tq += (p.tq or 0) * k
    cda += p.drag * k * (nd.grp and 0.6 or 1)
    if p.k == "fin" then fins += p.fin * k * max(0.5, d) end
    if p.k == "leg" then legs += k end
    if is_cmd(p.k) then ctrl = true end
    crewcap += (p.crew or 0) * k
    if p.k == "ant" then ant = true end
  end)
  v.I, v.tq, v.cda, v.fins, v.legs, v.ctrl, v.crewcap, v.ant = max(0.05, I), tq, cda, fins, legs, ctrl, crewcap, ant
  v.top_m = v.com / ART
  v.bot_m = (v.Hlow - v.com) / ART
  v.hw_m = v.W / 2 / ART
  v.len = v.Hlow / ART
  local sec, pc = 1, 0
  for i, nd in ipairs(v.stack) do
    local k = PART[nd.p].k
    if (k == "dec" or k == "sep") and i > 1 then sec += 1 end
    nd.pool = "s" .. sec nd.ci = i
    if nd.rad then
      pc += 1
      local own = PART[nd.rad.list[1].p].k == "rdec"
      for r in all(nd.rad.list) do r.pool = own and ("r" .. pc) or nd.pool r.grp = nd.rad r.ci = i end
    end
  end
  v.blunt = v.len < 3.5 and is_cmd(PART[v.stack[1].p].k) == true
  if v.kind == "ship" and v.stack[1] and PART[v.stack[1].p].k == "chute" and v.len < 4 then v.blunt = true end
end
function new_vessel_from(c, crew)
  local cc = craft_copy(c)
  local v = {kind = "ship", name = c.name, stack = cc.stack, crew = crew or {}, thr = 0.5, sas = 1, om = 0, stg = 1, data = {}, log = {}, vis = {}, heat = 0, met0 = ut, id = flr(rnd(1e6))}
  each_node(v.stack, function(nd) nd.fuel = PART[nd.p].fuel end)
  v.nst = stage_count(cc)
  vrecalc(v)
  return v
end
function vlog(v, s) add(v.log, {t = ut - (v.met0 or ut), s = s}) if #v.log > 14 then deli(v.log, 1) end end

function vpos_rot(v)
  return wrapa(math.atan(v.y, v.x) - BODY[v.body].rang)
end
function vground(v) local lat, lon = track_pos(v) return surf_h(BODY[v.body], lat, lon) end
function set_landed_pos(v)
  local b = BODY[v.body]
  local ang = v.lon + b.rang
  local r = b.R + v.galt
  v.x, v.y = r * mcos(ang), r * msin(ang)
  local w = TAU / b.rot
  v.vx, v.vy = -w * v.y, w * v.x
  v.hd = ang + v.lhd
end
function vgeo(v)
  local b = BODY[v.body]
  local r = msqrt(v.x * v.x + v.y * v.y)
  return math.atan(v.y, v.x), r - b.R, r
end

function engines_on(v)
  local list = {}
  each_node(v.stack, function(nd, k) local p = PART[nd.p] if nd.on and (p.k == "eng" or p.k == "srb") then add(list, {nd = nd, p = p, k = k}) end end)
  return list
end
function pool_fuel(v)
  local pf = {}
  each_node(v.stack, function(nd, k) if PART[nd.p].k == "tank" then pf[nd.pool] = (pf[nd.pool] or 0) + nd.fuel * k end end)
  return pf
end
-- Returns the total thrust in kN.
local BPF, BUSE, NOFLAME = {}, {}, {}
function burn(v, dt, patm)
  local L = vparts(v)
  local N, K, E, T = L.n, L.k, L.eng, 0
  local any = false
  for i = 1, #E do if N[E[i]].on then any = true break end end
  if not any then v.flame = NOFLAME return 0 end
  local flame, tank, pf, use = {}, L.tank, BPF, BUSE
  v.flame = flame
  for p in pairs(pf) do pf[p] = nil end
  for p in pairs(use) do use[p] = nil end
  for i = 1, #tank do local t = tank[i] local nd = N[t] pf[nd.pool] = (pf[nd.pool] or 0) + nd.fuel * K[t] end
  for i = 1, #E do
    local nd, k = N[E[i]], K[E[i]]
    if nd.on then
      local p = PART[nd.p]
      local srb = p.k == "srb"
      local lvl = srb and 1 or v.thr
      local fuel = srb and nd.fuel or (pf[nd.pool] or 0)
      local f, md = 0, 0
      if fuel > 1e-5 and lvl > 0 then
        f = p.thr * lerp(p.ispv, p.isp0, min(1, patm)) / p.ispv * lvl * k md = p.thr / (p.ispv * G0) * lvl * k * dt
      end
      if f > 0 then
        T += f
        if srb then nd.fuel = max(0, nd.fuel - md / k) else use[nd.pool] = (use[nd.pool] or 0) + md end
        flame[#flame + 1] = nd
        nd.lit = lvl
      else nd.lit = 0 end
    end
  end
  for pool, amt in pairs(use) do
    local f = max(0, (pf[pool] - amt) / pf[pool])
    for i = 1, #tank do local nd = N[tank[i]] if nd.pool == pool then nd.fuel = nd.fuel * f end end
  end
  if T > 0 then
    local m = 0
    for i = 1, #N do local nd = N[i] m += (PART[nd.p].m + nd.fuel) * K[i] end
    v.m = max(0.01, m)
  end
  return T
end

function do_stage(v)
  if v.stg > v.nst then sfx("blip") return end
  local s = v.stg
  v.stg += 1
  local split_at, drops = nil, {}
  each_node(v.stack, function(nd, k)
    if nd.stage == s then
      local p = PART[nd.p]
      if p.k == "eng" or p.k == "srb" then nd.on = true end
      if p.k == "chute" or p.k == "rchute" then nd.armed = true vlog(v, p.n .. " armed") end
      if p.k == "rdec" then add(drops, nd.grp) end
      if p.k == "dec" or p.k == "sep" then split_at = split_at and min(split_at, nd.ci) or nd.ci end
    end
  end)
  vlog(v, "Stage " .. (v.nst - s) .. " activated")
  if v == act then check_tests_staged(v) end
  sfx{wave = "noise", freq = 300, ms = 160, vol = 0.6}
  shake(2, 6)
  v.dq_k, v.hud_ik = nil, nil
  for g in all(drops) do
    for i, nd in ipairs(v.stack) do
      if nd.rad == g then
        nd.rad = nil
        for sl in all(SYM_SLOTS[g.sym]) do
          local side = sl[1]
          local d = make_debris(v, g.list, side, i)
          if v == act then add(SEPS, {d = d, t = gframe, side = side}) end
          d.vx += side * 3 * mcos(v.hd + PI / 2) d.vy += side * 3 * msin(v.hd + PI / 2)
        end
      end
    end
  end
  if split_at and split_at > 1 then
    local lower = {}
    for i = #v.stack, split_at, -1 do add(lower, deli(v.stack, i), 1) end
    local d = make_debris(v, lower)
    if v == act then add(SEPS, {d = d, t = gframe}) end
    d.vx -= 2 * mcos(v.hd) d.vy -= 2 * msin(v.hd)
    vlog(v, PART[lower[1].p].n .. " separated")
  end
  local com = v.com
  vrecalc(v)
  if split_at or #drops > 0 then
    v.x += mcos(v.hd) * (com - v.com) / ART
    v.y += msin(v.hd) * (com - v.com) / ART
  end
  if split_at or #drops > 0 then v.landed = false end
  v.clamp = false
  v.rails = false
end
function make_debris(v, nodes, side, host)
  local st = {}
  if side then
    for r in all(nodes) do add(st, {p = r.p, fuel = r.fuel, on = r.on, stage = r.stage}) end
  else st = nodes end
  local ref = side and nodes[2] or st[1]
  local ox = side and side * (ref and ref.ox or 10) / ART or 0
  local oy = (v.com - (side and (ref and ref.oy or v.com) or st[1].top or v.H)) / ART
  local nose_x, nose_y = mcos(v.hd), msin(v.hd)
  local d = {kind = "debris", name = v.name .. " Debris", body = v.body, stack = st, crew = {}, thr = 1, sas = 0, om = v.om + (side and side * 0.9 or rnd(0.4) - 0.2), stg = 99, nst = 0, side = side, data = {}, log = {}, vis = {}, heat = 0, life = 900}
  d.vx, d.vy, d.hd = v.vx, v.vy, v.hd
  each_node(d.stack, function(nd) nd.fuel = nd.fuel or 0 end)
  if st[1] and is_cmd(PART[st[1].p].k) then d.kind = "ship" d.name = v.name end
  vrecalc(d)
  oy -= side and (st[2] and (d.com - st[2].oy) / ART or 0) or d.top_m
  d.x = v.x + nose_x * oy - nose_y * ox
  d.y = v.y + nose_y * oy + nose_x * ox
  add(loaded, d)
  return d
end
function destroy_node(v, nd, why)
  v.dq_k, v.hud_ik = nil, nil
  local p = PART[nd.p]
  local nose_x, nose_y = mcos(v.hd), msin(v.hd)
  local oy = (v.com - (nd.oy or 0)) / ART
  local ex, ey = v.x + nose_x * oy, v.y + nose_y * oy
  add_boom(v, ex, ey, p.w > 20 and 1.2 or 0.8)
  vlog(v, p.n .. " " .. why)
  if p.crew then
    for i = #v.crew, 1, -1 do
      local name = v.crew[i]
      kill_kerbal(name)
      vlog(v, name .. " was killed")
      deli(v.crew, i)
    end
  end
  if nd.grp then
    for i, h in ipairs(v.stack) do
      if h.rad == nd.grp then
        if PART[nd.p].k == "rdec" or #h.rad.list == 1 then h.rad = nil
        else del(h.rad.list, nd) end
      end
    end
  else
    local i = nd.ci
    local upper, lower = {}, {}
    for j = 1, i - 1 do add(upper, v.stack[j]) end
    for j = i + 1, #v.stack do add(lower, v.stack[j]) end
    local function ctl(t) for q in all(t) do if is_cmd(PART[q.p].k) then return true end end return false end
    local keep, other = upper, lower
    if #upper == 0 or (not ctl(upper) and ctl(lower)) then keep, other = lower, upper end
    v.stack = keep
    if #other > 0 then
      local d = make_debris(v, other)
      d.om += rnd(0.6) - 0.3
    end
  end
  if #v.stack == 0 then v.dead = true end
  if not v.dead then vrecalc(v) end
  if v == act then flight_hurt() end
end

function phys_step(v, dt)
  local b = BODY[v.body]
  if v.landed then
    v.lon = v.lon
    set_landed_pos(v)
    if v.kind == "ship" or v.kind == "debris" then
      local patm = pressure(b, v.galt)
      local T = burn(v, dt, patm)
      if T > 0 then
        local g = b.mu / (b.R * b.R)
        if T / v.m > g * 1.02 and mabs(v.lhd) < 1.2 then
          v.landed = false v.clamp = false
          if v == act and not firsts.launch then world_first("launch") end
          vlog(v, "Liftoff!")
        end
      end
    end
    if v.landed then return end
  end
  local up, alt, r = vgeo(v)
  local ux, uy = v.x / r, v.y / r
  local ax, ay = -b.mu / (r * r) * ux, -b.mu / (r * r) * uy
  local patm = pressure(b, alt)
  local w = TAU / b.rot
  local avx, avy = v.vx + w * v.y, v.vy - w * v.x
  local va = msqrt(avx * avx + avy * avy)
  local rho = air_rho(b, alt, patm)
  local q = 0.5 * rho * va * va / 1000      -- kPa
  v.q, v.va, v.patm = q, va, patm
  local nx, ny = mcos(v.hd), msin(v.hd)
  local T = 0
  if v.kind == "kerbal" then
    T = v.jet or 0
    if T > 0 then
      local jx, jy = v.jetx or 0, v.jety or 0
      ax += jx * T / v.m ay += jy * T / v.m
      T = 0
    end
  else
    T = burn(v, dt, patm)
    ax += nx * T / v.m ay += ny * T / v.m
  end
  v.T = T
  local area = 0
  v.chute = false
  local L = v.kind ~= "kerbal" and vparts(v)
  if L then
    for ci = 1, #L.chute do
      local nd, k = L.n[L.chute[ci]], L.k[L.chute[ci]]
      local p = PART[nd.p]
      if nd.armed then
        if patm >= p.semi and va < 260 then
          nd.armed = false nd.dep = 1 nd.open = 0
          vlog(v, p.n .. " semi-deployed") sfx{wave = "noise", freq = 900, ms = 200, vol = 0.4}
        end
      end
      if nd.dep then
        v.chute = true
        local hgt = alt - max(b.ocean and 0 or -1e9, vground(v))
        if nd.dep == 1 and hgt < p.full then nd.dep = 2 vlog(v, p.n .. " fully deployed") sfx{wave = "noise", freq = 600, ms = 300, vol = 0.5} end
        local target = nd.dep == 2 and 1 or 0.15
        nd.open = nd.open + (target - nd.open) * min(1, dt * 0.8)
        area += p.area * nd.open * k * min(1, patm * 2)
        if q > 12 * (nd.dep == 2 and 0.3 or 1) and va > 280 then
          nd.dep = nil vlog(v, p.n .. " was ripped off")
        end
      end
    end
  end
  local cda = (v.cda or 0.1) * (v.blunt and 2.5 or 1) + area
  if va > 0.01 and rho > 0 then
    local f = 0.5 * rho * va * cda / 1000 / v.m
    ax -= f * avx ay -= f * avy
  end
  v.glow = va > 1000 and 2.5e-9 * msqrt(rho) * va * va * va or 0
  if v.kind ~= "kerbal" and rho > 0 and va > 300 then
    local cosa = (avx * nx + avy * ny) / va
    local teq = 2.5e-9 * msqrt(rho) * va * va * va * (dheat or 1)
    v.heat = v.heat + (teq - v.heat) * min(1, dt / 10)
    v.lead = cosa > 0 and 1 or #v.stack
    local nd = v.stack[v.lead]
    if nd then
      local p = PART[nd.p]
      local tol = p.heat
      if p.k == "shield" then
        if nd.fuel > 0 then nd.fuel = max(0, nd.fuel - max(0, v.heat - 1) * 0.0004 * dt) tol = 30 else tol = 3 end
      end
      if v.heat > tol then destroy_node(v, nd, "exploded due to overheating") v.heat = v.heat * 0.7 return end
    end
  else v.heat = v.heat * (1 - min(1, dt / 4)) end
  if v.kind == "kerbal" then
    v.hd = up v.om = 0
  else
    local tq = v.tq * 3
    for nd in all(v.flame or {}) do tq += 2 * PART[nd.p].thr * msin((PART[nd.p].gim or 0) / 57.3) * mabs((nd.oy - v.com) / ART) * (nd.lit or 0) end
    if not v.ctrl then tq = 0 end
    local tau = 0
    local u = v.input or 0
    if u ~= 0 then tau = u * tq v.hold = nil
    elseif v.sas > 0 and v.ctrl then
      local tgt = sas_target(v)
      if tgt then
        local err = wrapa(tgt - v.hd)
        local amax = tq / v.I
        local omd = mid(-1.2, err * 2.5, 1.2)
        if amax > 0 then omd = mid(-msqrt(2 * amax * mabs(err)) * 0.8, omd, msqrt(2 * amax * mabs(err)) * 0.8) end
        tau = mid(-tq, (omd - v.om) * v.I * 8, tq)
      end
    end
    if va > 5 and q > 0.01 then
      local aoa = wrapa(math.atan(avy, avx) - v.hd)
      local eq = v.blunt and PI or 0
      local K = v.fins * 0.25 - v.len * 0.05
      if v.blunt then K = 0.8 end
      if v.side then K = K * 0.12 end
      local d = wrapa(aoa - eq)
      tau += q * K * msin(d) * 0.8
      v.aoa = aoa
      if not v.blunt and q * mabs(msin(aoa)) > 28 and #v.stack > 2 then
        local ci
        for i, nd in ipairs(v.stack) do if is_cmd(PART[nd.p].k) then ci = i break end end
        ci = ci or 1
        if ci < #v.stack then
          local lower = {}
          for j = #v.stack, ci + 1, -1 do add(lower, deli(v.stack, j), 1) end
          vlog(v, PART[lower[1].p].n .. " broke off under aerodynamic forces")
          local d = make_debris(v, lower)
          d.om += rnd(0.6) - 0.3
          vrecalc(v)
          if v == act then flight_hurt() end
          return
        end
      end
    end
    v.om = v.om + tau / v.I * dt
    v.om = v.om * (1 - min(1, dt * 0.05))
    v.hd = v.hd + v.om * dt
  end
  v.vx += ax * dt v.vy += ay * dt
  v.x += v.vx * dt v.y += v.vy * dt
  v.acc = msqrt((ax + b.mu / (r * r) * ux) ^ 2 + (ay + b.mu / (r * r) * uy) ^ 2)
  local up2, alt2 = vgeo(v)
  if not b.nosurf and alt2 - 2 * (v.len or 2) > surf_top(b) then return end
  local lon = vpos_rot(v)
  local th = vground(v)
  local water = b.ocean and th < 0
  local gnd = water and 0 or th
  if b.nosurf then
    if alt2 < -2000 and v.kind ~= "flag" then destroy_all(v, b.star and "was incinerated" or "was crushed by the atmosphere") end
    return
  end
  local dl = wrapa(v.hd - up2)
  local cd, sd = mcos(dl), msin(dl)
  local low
  if v.kind == "kerbal" then low = 0 else
    local side = mabs(v.hw_m * sd)
    low = min(v.top_m * cd - side, -v.bot_m * cd - side)
  end
  if alt2 + low <= gnd then
    local svx, svy = v.vx + w * v.y, v.vy - w * v.x
    local vr = (svx * v.x + svy * v.y) / (alt2 + b.R)
    local vh = msqrt(max(0, svx * svx + svy * svy - vr * vr))
    local impact = mabs(vr) + vh * 0.3
    local tolm = water and 1.6 or 1
    if v.kind == "kerbal" then
      if impact > 30 then destroy_all(v, "hit the ground too hard") return end
    else
      local nd, tol
      if cd > 0.6 then
        nd = v.stack[#v.stack] tol = PART[nd.p].crash
        if v.legs >= 2 then tol = 99 each_node(v.stack, function(q) if PART[q.p].k == "leg" then tol = min(tol, PART[q.p].crash) end end) end
      elseif cd < -0.6 then nd = v.stack[1] tol = PART[nd.p].crash
      else nd = v.stack[#v.stack] tol = min(PART[v.stack[1].p].crash, PART[nd.p].crash) * 0.7 end
      if impact > tol * tolm then
        destroy_node(v, nd, water and "splashed down too hard" or "collided into terrain")
        if v.dead then return end
        v.vx, v.vy = v.vx * 0.75, v.vy * 0.75
        local k = (gnd - (alt2 + low)) + 0.2
        v.x += v.x / (alt2 + b.R) * k v.y += v.y / (alt2 + b.R) * k
        return
      end
    end
    v.landed = true
    v.splashed = water
    v.lon = lon
    v.galt = gnd - low + 0.15
    v.lhd = v.kind == "kerbal" and 0 or dl
    if v.kind ~= "kerbal" and mabs(dl) > 0.25 and v.legs < 2 then v.tip = sgn(dl) end
    if v.kind ~= "kerbal" and (v.legs >= 2 or mabs(dl) < 0.25) then v.tip = nil v.lhd = v.lhd * 0.5 end
    v.om = 0
    if impact > 2 and v == act then sfx("hit") shake(2, 6) emit("dust", GW // 2, 160, 6) end
    if v == act then on_touchdown(v, water) end
  end
end
function destroy_all(v, why)
  for i = #v.stack, 1, -1 do if v.stack[i] then destroy_node(v, v.stack[i], why) end if v.dead then break end end
  if v.kind == "kerbal" then
    kill_kerbal(v.name) v.dead = true
    add_boom(v, v.x, v.y, 0.6)
    if v == act then flight_hurt() end
  end
end
function sas_target(v)
  if v.sas == 1 then
    if not v.hold then v.hold = v.hd end
    return v.hold
  end
  local vx, vy = vel_mode(v)
  if v.sas == 2 then return math.atan(vy, vx) end
  if v.sas == 3 then return math.atan(-vy, -vx) end
  if v.sas == 4 and v.node and v.nodev then return math.atan(v.nodev[2], v.nodev[1]) end
  if v.sas == 5 then return math.atan(v.y, v.x) end
  if v.sas == 6 then return math.atan(-v.y, -v.x) end
  return nil
end
function surface_mode(v)
  local b = BODY[v.body]
  local _, alt = vgeo(v)
  return alt < (b.atm and b.atm * 0.5 or b.R * 0.05 + 10000)
end
function vel_mode(v)
  if surface_mode(v) then
    local w = TAU / BODY[v.body].rot
    return v.vx + w * v.y, v.vy - w * v.x
  end
  return v.vx, v.vy
end

function can_rails(v)
  if v.landed or v.kind == "flag" then return false end
  local b = BODY[v.body]
  local _, alt = vgeo(v)
  if b.atm and alt < b.atm then return false end
  if alt < b.amp * 1.6 + 1500 then return false end
  if v.kind == "kerbal" and (v.jet or 0) > 0 then return false end
  if v.kind ~= "kerbal" then
    for e in all(engines_on(v)) do
      if e.p.k == "srb" and e.nd.fuel > 0 then return false end
      if e.p.k == "eng" and v.thr > 0 then
        local pf = pool_fuel(v)
        if (pf[e.nd.pool] or 0) > 0 then return false end
      end
    end
  end
  local o = elems(b.mu, v.x, v.y, v.vx, v.vy)
  if mabs(o.e - 1) < 0.02 and v.x * v.x + v.y * v.y < (4 * mabs(o.a * (1 - o.e))) ^ 2 then return false end
  return true
end
function to_rails(v)
  v.orb = elems(BODY[v.body].mu, v.x, v.y, v.vx, v.vy)
  v.rails = true
end
function wheel_step(v, dt)
  local tq = v.ctrl and v.tq * 3 or 0
  local tau = 0
  local u = v.input or 0
  if u ~= 0 then tau = u * tq v.hold = nil
  elseif v.sas > 0 and v.ctrl then
    local tgt = sas_target(v)
    if tgt then
      local err = wrapa(tgt - v.hd)
      local amax = tq / v.I
      local omd = mid(-1.2, err * 2.5, 1.2)
      if amax > 0 then omd = mid(-msqrt(2 * amax * mabs(err)) * 0.8, omd, msqrt(2 * amax * mabs(err)) * 0.8) end
      tau = mid(-tq, (omd - v.om) * v.I * 8, tq)
    end
  end
  v.om = v.om + tau / v.I * dt
end
function orb_advance(o, dt)
  local inc = o.n * dt + (o.Mc or 0)
  local m = o.M + inc
  o.Mc = inc - (m - o.M)
  o.M = o.e < 1 and wrapa(m) or m
end
function rails_step(v, dt)
  v.T = 0
  if v.kind == "ship" and dt < 0.2 then wheel_step(v, dt) end
  if v.flame and #v.flame > 0 then for nd in all(v.flame) do nd.lit = 0 end v.flame = NOFLAME end
  orb_advance(v.orb, dt)
  v.x, v.y, v.vx, v.vy = state_of(v.orb)
  if v.kind ~= "kerbal" then v.hd = v.hd + v.om * dt end
end
function soi_check(v)
  local b = BODY[v.body]
  local r2 = v.x * v.x + v.y * v.y
  if b.par and r2 > b.soi * b.soi then
    local bx, by, bvx, bvy = body_pos(b.i)
    v.x, v.y, v.vx, v.vy = v.x + bx, v.y + by, v.vx + bvx, v.vy + bvy
    v.body = b.par
    if v.rails then to_rails(v) end
    if v == act then on_soi(v, b.i, false) end
    return true
  end
  for k in all(b.kids) do
    local kb = BODY[k]
    local bx, by, bvx, bvy = body_pos(k)
    local dx, dy = v.x - bx, v.y - by
    if dx * dx + dy * dy < (kb.soi * 0.9995) ^ 2 then
      v.x, v.y, v.vx, v.vy = dx, dy, v.vx - bvx, v.vy - bvy
      v.body = k
      if v.rails then to_rails(v) end
      if v == act then on_soi(v, k, true) end
      return true
    end
  end
  return false
end
