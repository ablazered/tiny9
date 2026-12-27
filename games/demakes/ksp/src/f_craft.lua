
ART = 10           -- art scale in pixels per meter
function node(pi) return {p = pi} end
function craft_copy(c)
  local o = {name = c.name, stack = {}}
  for nd in all(c.stack) do
    local n = {p = nd.p, stage = nd.stage}
    if nd.rad then
      n.rad = {sym = nd.rad.sym, list = {}}
      for r in all(nd.rad.list) do add(n.rad.list, {p = r.p, stage = r.stage}) end
    end
    add(o.stack, n)
  end
  return o
end
function each_node(stack, f)
  for i, nd in ipairs(stack) do
    f(nd, 1, i, nil)
    if nd.rad then for r in all(nd.rad.list) do f(r, nd.rad.sym, i, nd.rad) end end
  end
end
-- radial symmetry seen from the side: one entry per copy, {factor on the part's side offset, drawn in front of the core}
SYM_SLOTS = {{{1, true}}, {{1, true}, {-1, true}}, {{0, false}, {0.87, true}, {-0.87, true}}, {{0, false}, {1, true}, {-1, true}, {0, false}}}
function draw_order(stack, f)
  for front in all({false, true}) do
    if front then for nd in all(stack) do f(nd, 1) end end
    for nd in all(stack) do if nd.rad then
      for sl in all(SYM_SLOTS[nd.rad.sym]) do if sl[2] == front then for r in all(nd.rad.list) do f(r, sl[1]) end end end
    end end
  end
end
function is_cmd(k) return k == "pod" or k == "can" or k == "probe" end
function stack_has(stack, test)
  local found = false
  each_node(stack, function(nd) if test(PART[nd.p]) then found = true end end)
  return found
end
function craft_stats(c)
  local m, cost, n = 0, 0, 0
  each_node(c.stack, function(nd, k) local p = PART[nd.p] m += (p.m + (nd.fuel or p.fuel)) * k cost += p.c * k n += k end)
  return m, cost, n
end
function auto_stage(c)
  local st = c.stack
  local s, secs = 1, {}
  local cur = {}
  for i = #st, 1, -1 do
    local k = PART[st[i].p].k
    add(cur, i)
    if k == "dec" or k == "sep" then add(secs, cur) cur = {} end
  end
  add(secs, cur)
  -- secs[1] is the bottom section, with indices from the bottom up. The last entry of a section is its decoupler.
  local maxs = 0
  for si, sec in ipairs(secs) do
    local ign, rdec = s, s + 1
    local any_rdec = false
    for i in all(sec) do
      local nd = st[i]
      local k = PART[nd.p].k
      if k == "eng" or k == "srb" then nd.stage = ign end
      if (k == "dec" or k == "sep") then nd.stage = nil end
      if nd.rad then
        for r in all(nd.rad.list) do
          local rk = PART[r.p].k
          if rk == "eng" or rk == "srb" then r.stage = ign end
          if rk == "rdec" then r.stage = rdec any_rdec = true end
          if rk == "rchute" then r.stage = nil end
        end
      end
    end
    maxs = max(maxs, ign)
    s = any_rdec and rdec + 1 or ign + 1
    local top = sec[#sec]
    if top and (PART[st[top].p].k == "dec" or PART[st[top].p].k == "sep") then st[top].stage = s end
    if any_rdec then maxs = max(maxs, rdec) end
  end
  local last = 0
  each_node(st, function(nd) if nd.stage then last = max(last, nd.stage) end end)
  local chute = last + 1
  each_node(st, function(nd) local k = PART[nd.p].k if k == "chute" or k == "rchute" then nd.stage = chute end end)
  compact_stages(c)
end
function compact_stages(c)
  local used = {}
  each_node(c.stack, function(nd) if nd.stage then used[nd.stage] = true end end)
  local map, n = {}, 0
  for s = 1, 40 do if used[s] then n += 1 map[s] = n end end
  each_node(c.stack, function(nd) if nd.stage then nd.stage = map[nd.stage] end end)
  c.nstages = n
end
function stage_count(c)
  local n = 0
  each_node(c.stack, function(nd) if nd.stage then n = max(n, nd.stage) end end)
  return n
end

function stage_dv(stack, from)
  from = from or 1
  local list = {}
  local pool, poolc = {}, 0
  local sec = 1
  for i, nd in ipairs(stack) do
    local k = PART[nd.p].k
    if (k == "dec" or k == "sep") and i > 1 then sec += 1 end
    add(list, {nd = nd, p = PART[nd.p], fuel = nd.fuel or PART[nd.p].fuel, m = 1, ci = i, pool = "s" .. sec, on = nd.on})
    if nd.rad then
      local g = nd.rad
      local own = PART[g.list[1].p].k == "rdec"
      poolc += 1
      for r in all(g.list) do add(list, {nd = r, p = PART[r.p], fuel = r.fuel or PART[r.p].fuel, m = g.sym, ci = i, grp = g, pool = own and ("r" .. poolc) or ("s" .. sec), on = r.on}) end
    end
  end
  local function detach(s)
    local drop = {}
    for e in all(list) do
      if not e.gone and e.nd.stage == s then
        if e.p.k == "rdec" then for f in all(list) do if f.grp == e.grp then drop[f] = true end end end
        if e.p.k == "dec" or e.p.k == "sep" then for f in all(list) do if f.ci >= e.ci then drop[f] = true end end end
      end
    end
    return drop
  end
  local out = {}
  local ns = 0
  for e in all(list) do if e.nd.stage then ns = max(ns, e.nd.stage) end end
  for s = from, ns do
    for e, _ in pairs(detach(s)) do e.gone = true end
    for e in all(list) do if not e.gone and e.nd.stage == s and (e.p.k == "eng" or e.p.k == "srb") then e.on = true end end
    local nextdrop = detach(s + 1)
    local dv, tt, twr = 0, 0, nil
    for it = 1, 8 do
      local m0, T, T0, md = 0, 0, 0, 0
      local pf, pd = {}, {}
      for e in all(list) do
        if not e.gone then
          m0 += (e.p.m + e.fuel) * e.m
          if e.p.k == "tank" then pf[e.pool] = (pf[e.pool] or 0) + e.fuel * e.m end
        end
      end
      local burning = {}
      for e in all(list) do
        if not e.gone and e.on then
          local f = e.p.k == "srb" and e.fuel * e.m or (pf[e.pool] or 0)
          if f > 1e-4 then
            add(burning, e)
            local r = e.p.thr / (e.p.ispv * G0) * e.m
            T += e.p.thr * e.m T0 += e.p.thr * e.p.isp0 / e.p.ispv * e.m md += r
            if e.p.k ~= "srb" then pd[e.pool] = (pd[e.pool] or 0) + r end
          end
        end
      end
      if #burning == 0 then break end
      if not twr then twr = T0 / (m0 * G0) end
      local stop = false
      local dt = 1e9
      for e in all(burning) do
        if e.p.k == "srb" then dt = min(dt, e.fuel * e.m / (e.p.thr / (e.p.ispv * G0) * e.m)) end
      end
      for k, r in pairs(pd) do dt = min(dt, pf[k] / r) end
      local burned = md * dt
      dv += T / md * mlog(m0 / (m0 - burned))
      tt += dt
      for e in all(burning) do if e.p.k == "srb" then e.fuel = max(0, e.fuel - e.p.thr / (e.p.ispv * G0) * dt) end end
      for k, r in pairs(pd) do
        local left = pf[k] - r * dt
        local f = pf[k] > 0 and max(0, left / pf[k]) or 0
        for e in all(list) do if not e.gone and e.pool == k and e.p.k == "tank" then e.fuel = e.fuel * f end end
      end
      local wait = false
      for e in all(burning) do if nextdrop[e] then wait = true end end
      local still = false
      for e in all(list) do if nextdrop[e] and e.on and not e.gone then
        local f = e.p.k == "srb" and e.fuel or 0
        if e.p.k ~= "srb" then for g in all(list) do if g.pool == e.pool and g.p.k == "tank" and not g.gone then f += g.fuel end end end
        if f > 1e-4 then still = true end
      end end
      if wait and not still then break end
    end
    add(out, {dv = dv, twr = twr or 0, t = tt})
  end
  return out
end
