
pred, pred_t = nil, -99
-- First sphere-of-influence event on orbit o around body bi, starting t0 seconds from now.
function predict(o, bi, t0)
  local b = BODY[bi]
  local span
  if o.e < 1 then
    local _, ap = pe_ap(o)
    if ap < b.soi then span = min(o.P, 8e6) else span = o.P / 2 end
  else span = 1e7 end
  local function st(t) return state_of(o, o.M + o.n * t) end
  local N = span > 1e6 and 260 or 90
  local hit
  local prev = 0
  for k = 1, N do
    local t = span * k / N
    local x, y = st(t)
    if x * x + y * y > b.soi * b.soi and b.par then hit = {"exit", bi} end
    if not hit then
      for kid in all(b.kids) do
        local kb = BODY[kid]
        local bx, by = body_pos_dt(kid, t0 + t)
        local dx, dy = x - bx, y - by
        if dx * dx + dy * dy < kb.soi * kb.soi then hit = {"enter", kid} break end
      end
    end
    if hit then
      local lo, hi = prev, t
      for i = 1, 14 do
        local m = (lo + hi) / 2
        local mx, my = st(m)
        local inside
        if hit[1] == "exit" then inside = mx * mx + my * my > b.soi * b.soi
        else
          local bx, by = body_pos_dt(hit[2], t0 + m)
          local kb = BODY[hit[2]]
          inside = (mx - bx) ^ 2 + (my - by) ^ 2 < kb.soi * kb.soi
        end
        if inside then hi = m else lo = m end
      end
      local x2, y2, vx2, vy2 = st(hi)
      if hit[1] == "enter" then
        local bx, by, bvx, bvy = body_pos_dt(hit[2], t0 + hi)
        local kb = BODY[hit[2]]
        return {kind = "enter", body = hit[2], t = t0 + hi, o = elems(kb.mu, x2 - bx, y2 - by, vx2 - bvx, vy2 - bvy)}
      end
      local bx, by, bvx, bvy = body_pos_dt(bi, t0 + hi)
      return {kind = "exit", body = b.par, t = t0 + hi, o = elems(BODY[b.par].mu, x2 + bx, y2 + by, vx2 + bvx, vy2 + bvy)}
    end
    prev = t
  end
  return nil
end
function closest(o, bi, t0, kid)
  local span = o.e < 1 and min(o.P, 8e6) or 1e7
  local function d2(t) local x, y = state_of(o, o.M + o.n * t) local px, py = body_pos_dt(kid, t0 + t) return (x - px) ^ 2 + (y - py) ^ 2 end
  local bt, best = 0, 1e30
  for k = 1, 120 do local t = span * k / 120 local d = d2(t) if d < best then best, bt = d, t end end
  local lo, hi = max(0, bt - span / 120), bt + span / 120
  for i = 1, 16 do
    local a, c = lo + (hi - lo) / 3, hi - (hi - lo) / 3
    if d2(a) < d2(c) then hi = c else lo = a end
  end
  local t = (lo + hi) / 2
  local x, y = state_of(o, o.M + o.n * t)
  local px, py = body_pos_dt(kid, t0 + t)
  return msqrt(d2(t)), t0 + t, x, y, px, py
end
function approach_marks(o, bi, t0, cx, cy, k, enc, target)
  local best
  for kid in all(BODY[bi].kids) do
    if not target or kid == target then
      local d, t, x, y, px, py = closest(o, bi, t0, kid)
      if (kid == target or d < BODY[kid].soi * 6) and (not best or d < best[1]) then best = {d, t, x, y, px, py, kid} end
    end
  end
  if not best or (enc and enc == best[7]) then return end
  local d, t, x, y, px, py, kid = table.unpack(best)
  local ax, ay = mpt(cx, cy, k, x, y)
  local bx2, by2 = mpt(cx, cy, k, px, py)
  for q = 0, 1, 0.1 do pset(ax + (bx2 - ax) * q, ay + (by2 - ay) * q, 7) end
  trifill(ax - 4, ay + 4, ax + 4, ay + 4, ax, ay - 4, 7)
  circ(bx2, by2, max(3, MAPQ and 3 or BODY[kid].R * k), 7) trifill(bx2 - 4, by2 - 4, bx2 + 4, by2 - 4, bx2, by2 + 4, 7)
  map_label(bx2, by2 + 7, BODY[kid].n .. " (closest)")
  box(1, 86, 140, 106)
  print("Closest " .. BODY[kid].n .. ": " .. fdist(d), 5, 88, 7)
  print("in T-" .. fdur(t), 5, 97, 7)
end
function escape_target(pr, v)
  local tg = v.target
  if not (tg and pr.o and BODY[tg].par == pr.body) then return end
  local d, t = closest(pr.o, pr.body, pr.t, tg)
  box(1, 86, 140, 106)
  print("After escape: " .. BODY[tg].n, 5, 88, 7)
  print(fdist(d) .. " in T-" .. fdur(t), 5, 97, 7)
end
MAPQ = nil
function mpt(cx, cy, k, x, y)
  if not MAPQ then return cx + x * k, cy - y * k end
  local r = msqrt(x * x + y * y)
  if r < 1 then return cx, cy end
  local f = (100 + DY / 3) * msqrt(r / MAPQ) / r
  return cx + x * f, cy - y * f
end
function mrad(r, k) return MAPQ and (100 + DY / 3) * msqrt(r / MAPQ) or r * k end
CONREC = array(73 * 4, "f32")
CONI, CONONE, CONSEL = array(73, "f32"), array(73, "f32"), array(73, "i32")
CONT, CONC, CONP, CONS, CONR, CONG = array(73, "f32"), array(73, "f32"), array(73, "f32"), array(73, "f32"), array(73, "f32"), array(73, "f32")
for i = 0, 72 do CONI[i], CONONE[i] = i, 1 end
function draw_conic(o, cx, cy, k, rmax, dashed, from_nu)
  local nm = o.e < 1 and PI or nu_max(o, rmax)
  local n = 72
  local a0 = -nm + 0.001
  if from_nu and o.e >= 1 then a0 = from_nu end
  local e = o.e
  local p, lim = o.a * (1 - e * e), rmax * 1.01
  CONT:copy(CONI) CONT:mul((nm - 0.001 - a0) / n / TAU) CONT:add(CONONE, a0 / TAU)
  CONR:copy(CONT) CONR:op("cos") CONR:mul(e) CONR:add(CONONE, 1)
  CONC:fill(p) CONC:op("div", CONR) CONR:copy(CONC)
  CONP:copy(CONT) CONP:mul(o.dir) CONP:add(CONONE, o.w / TAU)
  CONS:copy(CONP) CONS:op("sin") CONP:op("cos")
  CONP:mul(CONR) CONS:mul(CONR)
  if MAPQ then
    CONG:copy(CONR) CONG:op("abs") CONG:mul(MAPQ) CONG:op("sqrt")
    CONC:fill(100 + DY / 3) CONC:op("div", CONG)
    CONP:mul(CONC) CONS:mul(CONC)
    CONP:add(CONONE, cx) CONS:add(CONONE, cy)
  else
    CONP:mul(k) CONP:add(CONONE, cx) CONS:mul(k) CONS:add(CONONE, cy)
  end
  local m = 0
  if CONR:select(CONSEL, -1e30, lim) == 73 then
    if dashed then
      m = 36
      CONREC:lerp(CONP, 1, 0, m, 4, 1, 2) CONREC:lerp(CONS, 1, 1, m, 4, 1, 2) CONREC:lerp(CONP, 1, 2, m, 4, 2, 2) CONREC:lerp(CONS, 1, 3, m, 4, 2, 2)
    else
      m = 72
      CONREC:lerp(CONP, 1, 0, m, 4, 0, 1) CONREC:lerp(CONS, 1, 1, m, 4, 0, 1) CONREC:lerp(CONP, 1, 2, m, 4, 1, 1) CONREC:lerp(CONS, 1, 3, m, 4, 1, 1)
    end
  else
    local q
    for i = 0, n do
      if CONR[i] <= lim then
        if q and (not dashed or i % 2 == 0) then local j = m * 4 CONREC[j], CONREC[j + 1], CONREC[j + 2], CONREC[j + 3] = CONP[q], CONS[q], CONP[i], CONS[i] m += 1 end
        q = i
      else q = nil end
    end
  end
  drawlist("line", CONREC, m, 4, 7)
end
DOTC = {}
function dotcirc(cx, cy, r, n)
  local u = DOTC[n]
  if not u then
    local m = 0
    for a = 0, 1, 1 / n do m += 1 end
    u = {array(m * 2, "f32"), array(m * 2, "f32"), m}
    m = 0
    for a = 0, 1, 1 / n do u[1][m], u[1][m + 1] = cos(a), sin(a) m += 2 end
    DOTC[n] = u
  end
  xform(u[1], u[3], 0, r, cx, cy, u[2])
  drawlist("pset", u[2], u[3], 2, 7)
end
MAPL = {}
function map_label(x, y, s)
  if x < 0 or x > GW or y < 0 or y > GH + 12 then return end
  local w = text_width(s)
  local lx = mid(2, x - w / 2, GW - 2 - w)
  for _, dy in ipairs({0, 10, -10, 20, -20}) do
    local yy = y + dy
    local free = yy > 0 and yy < GH + 2
    for _, q in ipairs(MAPL) do if free and lx - 1 < q[3] and q[1] < lx + w and yy - 1 < q[4] and q[2] < yy + 8 then free = false end end
    if free then
      add(MAPL, {lx - 1, yy - 1, lx + w, yy + 8})
      rectfill(lx - 1, yy - 1, lx + w, yy + 8, 0)
      print(s, lx, yy, 7)
      return
    end
  end
end
function apsis_mark(o, cx, cy, k, which, b)
  local nu = which == "Pe" and 0 or PI
  local x, y, _, _, r = state_at_nu(o, nu)
  local sx, sy = mpt(cx, cy, k, x, y)
  trifill(sx - 4, sy - 9, sx + 4, sy - 9, sx, sy - 3, 7)
  map_label(sx, sy - 19, which .. " " .. fdist(r - b.R))
end
function draw_body(i, x, y, k, label)
  local b = BODY[i]
  local r = max(3, b.R * k)
  if r > 1500 then return end
  if b.atm and b.atm * k > 2 then
    dotcirc(x, y, (b.R + b.atm) * k, 48)
  end
  circfill(x, y, r + 1, 0)
  if b.star then circfill(x, y, r, 7) for a = 0, 1, 1 / 12 do line(x + cos(a) * (r + 2), y + sin(a) * (r + 2), x + cos(a) * (r + 5), y + sin(a) * (r + 5), 7) end
  else
    clip(x - r, y - r, 2 * r + 1, 2 * r + 1)
    for yy = y - r, y + r, (i == KERBIN or b.ocean) and 2 or 3 do
      local dy = yy - y
      local w = msqrt(max(0, r * r - dy * dy))
      line(x - w, yy, x + w, yy, 7)
    end
    clip()
    circ(x, y, r, 7)
    if r > 8 then circfill(x - r * 0.35, y - r * 0.35, r * 0.18, 0) end
  end
  if label then map_label(x, y + r + 4, b.n) end
end
function map_goal(v)
  local p = node_pred and node_pred.kind == "enter" and node_pred or pred and pred.kind == "enter" and pred
  if p then return p.body, p end
  local t = v.target
  if t and t ~= v.body then return t end
end
function goal_pass(v, g)
  local o = v.node and node_orbit(v) or v.orb or elems(BODY[v.body].mu, v.x, v.y, v.vx, v.vy)
  local t0, bi, q = v.node and v.node.t - ut or 0, v.body, v.node and node_pred or pred
  if q and q.kind == "exit" and q.o and BODY[g].par == q.body then o, t0, bi = q.o, q.t, q.body end
  if not o or BODY[g].par ~= bi or not conics_allowed() then return end
  local d, t = closest(o, bi, t0, g)
  if d > BODY[g].soi then return nil, d, t end
  local x, y, vx, vy = state_of(o, o.M + o.n * (t - t0))
  local bx, by, bvx, bvy = body_pos_dt(g, t)
  return elems(BODY[g].mu, x - bx, y - by, vx - bvx, vy - bvy), d, t
end
function draw_goal_map(v)
  local g, p = map_goal(v)
  if not g then mapview = 1 return end
  local b = BODY[g]
  MAPQ = nil
  local cx, cy = GW / 2, 104 + DY / 2
  local po, d, t = p and p.o, nil, p and p.t
  if not p then po, d, t = goal_pass(v, g) end
  local pe = po and pe_ap(po)
  local rmax = po and mid(b.R * 5, max(pe, b.R) * 4, b.soi * 1.05) or b.soi * 1.05
  local k = (92 + DY / 2) / rmax
  for i, st in ipairs(STARS) do pset((st.a / TAU * GW + i * 37) % GW, st.y * (GH + 12), 7) end
  if b.soi * k < 400 then dotcirc(cx, cy, b.soi * k, 96) end
  draw_body(g, cx, cy, k, true)
  if po then
    draw_conic(po, cx, cy, k, min(b.soi, rmax * 2.4), v.node ~= nil)
    if pe > 0 then apsis_mark(po, cx, cy, k, "Pe", b) end
    if pe < b.R then map_label(cx, cy - b.R * k - 14, "Impact")
    elseif b.atm and pe < b.R + b.atm then map_label(cx, cy - b.R * k - 26, "Pe in the atmosphere") end
  end
  box(1, 86, 140, (po or not d) and 106 or 115)
  print(po and b.n .. " Encounter" or "No " .. b.n .. " encounter", 5, 88, 7)
  if po then print("in T-" .. fdur(t), 5, 97, 7)
  elseif d then print("Closest: " .. fdist(d), 5, 97, 7) print("in T-" .. fdur(t), 5, 106, 7) end
end
function draw_map()
  local v = act
  local F = v.body
  if mapview == 2 and #BODY[v.body].kids == 0 then F = BODY[v.body].par or v.body end
  if mapview == 3 then F = 1 end
  local fb = BODY[F]
  local vx0, vy0 = v.x, v.y
  if F == 1 and v.body ~= 1 then local bx, by = body_abs(v.body) vx0, vy0 = v.x + bx, v.y + by
  elseif F ~= v.body then local bx, by = body_pos(v.body) vx0, vy0 = v.x + bx, v.y + by end
  local o = (v.landed or v.kind == "flag") and nil or elems(BODY[v.body].mu, v.x, v.y, v.vx, v.vy)
  if flight_t - pred_t > 15 or nodeedit then
    pred_t = flight_t
    pred = (o and conics_allowed()) and predict(o, v.body, 0) or nil
    node_pred = nil
    if v.node and o and conics_allowed() then
      local no = node_orbit(v)
      if no then node_pred = predict(no, v.body, v.node.t - ut) end
    end
  end
  for i = #MAPL, 1, -1 do MAPL[i] = nil end
  if mapview == 4 then
    draw_goal_map(v)
    if mapview == 4 then map_panel(v, o, "MAP: " .. BODY[(map_goal(v))].n) if nodeedit and v.node then node_panel() end return end
    F = v.body fb = BODY[F]
  end
  local rmax
  if mapview == 1 then
    rmax = fb.R * 1.6
    if o then
      local pe, ap = pe_ap(o)
      rmax = max(rmax, min(ap, fb.soi) * 1.15)
      if o.e >= 1 then rmax = max(rmax, fb.soi * 0.7) end
    end
    if v.node then local no = node_orbit(v) if no then local _, ap2 = pe_ap(no) rmax = max(rmax, min(ap2, fb.soi) * 1.1) end end
    if pred and pred.kind == "enter" then local bx, by = body_pos(pred.body) rmax = max(rmax, msqrt(bx * bx + by * by) * 1.15) end
  else
    rmax = 0
    for kid in all(fb.kids) do rmax = max(rmax, BODY[kid].a + BODY[kid].soi * 0.5) end
    rmax = max(rmax * 1.1, fb.R * 3)
  end
  local k = (92 + DY / 2) / rmax
  MAPQ = F == 1 and rmax or nil
  local cx, cy = MAPQ and 250 + DX or GW / 2, 104 + DY / 2
  for i, st in ipairs(STARS) do pset((st.a / TAU * GW + i * 37) % GW, st.y * (GH + 12), 7) end
  for kid in all(fb.kids) do
    local kb = BODY[kid]
    local ra = mrad(kb.a, k)
    if ra > 6 then
      dotcirc(cx, cy, ra, 96)
      local bx, by = body_pos(kid)
      local px, py = mpt(cx, cy, k, bx, by)
      draw_body(kid, px, py, MAPQ and 0 or k, MAPQ or ra > 34)
      if not MAPQ and kb.soi * k > 6 then dotcirc(cx + bx * k, cy - by * k, kb.soi * k, 32) end
    end
  end
  draw_body(F, cx, cy, MAPQ and 0 or k, false)
  if o and F == v.body then
    draw_conic(o, cx, cy, k, fb.par and fb.soi or 1e13, false)
    map_label(cx, cy + max(3, fb.R * k) + 4, fb.n)
    local pe, ap = pe_ap(o)
    if o.a * k > 26 or o.e >= 1 then
      if pe > 0 then apsis_mark(o, cx, cy, k, "Pe", fb) end
      if o.e < 1 and ap < fb.soi then apsis_mark(o, cx, cy, k, "Ap", fb) end
    end
    if pred then
      if pred.kind == "enter" then
        local bx, by = body_pos_dt(pred.body, 0)
        local kb = BODY[pred.body]
        local px, py = mpt(cx, cy, k, bx, by)
        if not MAPQ then draw_conic(pred.o, px, py, k, kb.soi, true) end
        local pe2 = pe_ap(pred.o)
        local sr = MAPQ and 4 or kb.soi * k
        map_label(px, py - sr - 22, kb.n .. " Encounter")
        map_label(px, py - sr - 12, "Pe " .. fdist(pe2 - kb.R))
      else
        map_label(cx, 16, "Escape")
        if not v.node then escape_target(pred, v) end
      end
    end
    if conics_allowed() and not v.node then approach_marks(o, v.body, 0, cx, cy, k, pred and pred.kind == "enter" and pred.body, v.target) end
    if v.node then
      local no, nx, ny = node_orbit(v)
      if nx then
        local sx, sy = cx + nx * k, cy - ny * k
        rectfill(sx - 4, sy - 4, sx + 4, sy + 4, 0) rect(sx - 4, sy - 4, sx + 4, sy + 4, 7) rect(sx - 2, sy - 2, sx + 2, sy + 2, 7)
        if no then
          draw_conic(no, cx, cy, k, fb.par and fb.soi or 1e13, true)
          local pe3, ap3 = pe_ap(no)
          if pe3 > 0 then map_label(sx, sy + 10, "Pe " .. fdist(pe3 - fb.R)) end
          if no.e < 1 and ap3 < fb.soi then map_label(sx, sy + 20, "Ap " .. fdist(ap3 - fb.R)) end
          if node_pred and node_pred.kind == "enter" then map_label(sx, sy + 30, BODY[node_pred.body].n .. " Encounter Pe " .. fdist(pe_ap(node_pred.o) - BODY[node_pred.body].R)) end
          if conics_allowed() then approach_marks(no, v.body, v.node.t - ut, cx, cy, k, node_pred and node_pred.kind == "enter" and node_pred.body, v.target) end
          if node_pred and node_pred.kind == "exit" then map_label(sx, sy + 30, "Escape") escape_target(node_pred, v) end
        end
        if nodeedit then draw_node_gizmo(sx, sy) end
      end
    end
  end
  if F ~= v.body then
    for _, pr in ipairs({pred or false, node_pred or false}) do
      if pr and pr.kind == "exit" and pr.o and pr.body == F then
        draw_conic(pr.o, cx, cy, k, fb.par and fb.soi or 1e13, true, pr.o.e >= 1 and nu_of(pr.o, pr.o.M) or nil)
        if conics_allowed() and v.target and BODY[v.target].par == F then approach_marks(pr.o, F, pr.t, cx, cy, k, nil, v.target) end
      end
    end
  end
  if F ~= v.body and v.node and nodeedit then
    local _, nx, ny = node_orbit(v)
    local bx, by
    if F == 1 then bx, by = body_abs(v.body) else bx, by = body_pos(v.body) end
    local sx, sy = mpt(cx, cy, k, bx + (MAPQ and 0 or nx or 0), by + (MAPQ and 0 or ny or 0))
    if node_pred and node_pred.kind == "enter" then map_label(sx, sy + 12, BODY[node_pred.body].n .. " Encounter") end
    draw_node_gizmo(sx, sy)
  end
  for o2 in all(vessels) do
    if o2.body == F and o2.kind ~= "flag" then
      local x, y = o2.x or 0, o2.y or 0
      if o2.orb and not o2.landed then x, y = state_of(o2.orb) end
      rect(cx + x * k - 2, cy - y * k - 2, cx + x * k + 2, cy - y * k + 2, 7)
    end
  end
  local sx, sy = mpt(cx, cy, k, vx0, vy0)
  circfill(sx, sy, 4, 0)
  local hx, hy = mcos(v.hd), msin(v.hd)
  trifill(sx + hx * 6, sy - hy * 6, sx - hx * 4 - hy * 4, sy + hy * 4 - hx * 4, sx - hx * 4 + hy * 4, sy + hy * 4 + hx * 4, 7)
  map_panel(v, o, ({"MAP: orbit", "MAP: " .. fb.n .. " system", "MAP: solar system"})[mapview])
end
function map_panel(v, o, mt)
  local vb = BODY[v.body]
  box(1, 34, 140, 84)
  print(vb.n, 5, 36, 7)
  if o then
    local pe, ap = pe_ap(o)
    print("Ap: " .. (o.e < 1 and fdist(ap - vb.R) or "-"), 5, 46, 7)
    print("Pe: " .. fdist(pe - vb.R), 5, 56, 7)
    print("Period: " .. (o.e < 1 and fdur(o.P) or "-"), 5, 66, 7)
    if not conics_allowed() then print("Patched conics: L2", 5, 75, 7) end
  elseif v.landed then print(v.splashed and "Splashed" or "Landed", 5, 46, 7) local la, lo = track_pos(v) print(biome(BODY[v.body], lo, 0, la), 5, 56, 7) end
  print(mt, GW - 4, 26, 7, "right")
end
function draw_node_gizmo(x, y)
  local h = node_handle
  for i = 1, 2 do
    local dx, dy = i == 1 and 0 or 20, i == 1 and -20 or 0
    local hx, hy = x + dx, y + dy
    line(x, y, hx, hy, 7)
    if i == h then circfill(hx, hy, 6, 7) circ(hx, hy, 8, 7) else circfill(hx, hy, 5, 0) circ(hx, hy, 5, 7) end
    if i == 1 then circ(hx, hy, 2, h == 1 and 0 or 7) else pset(hx, hy, h == 2 and 0 or 7) end
  end
  node_panel()
end
function node_panel()
  local n = act.node
  local bx = GW - 150
  box(bx, 34, bx + 148, 76)
  print("Prograde: " .. fmt1(n.pro), bx + 4, 37, 7)
  print("Radial: " .. fmt1(n.rad), bx + 4, 47, 7)
  print("ΔV: " .. fmt1(msqrt(n.pro * n.pro + n.rad * n.rad)) .. "m/s", bx + 4, 57, 7)
  print("T -" .. fdur(n.t - ut), bx + 4, 67, 7)
end
