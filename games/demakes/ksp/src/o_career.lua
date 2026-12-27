
FIRST_NAMES = {"Bill", "Bob", "Valentina", "Jebediah", "Gene", "Wernher", "Mortimer", "Gus", "Linus", "Walt", "Lodan", "Herdred", "Sigrid", "Tanya", "Kathlyn", "Dilbin", "Ludo", "Jenmy", "Rodfurt", "Billy-Bobmon", "Agasel", "Mitbles", "Neilbur", "Tedgar", "Dunna", "Alvi"}
function new_game(mode)
  gmode = mode
  local d = difficulty()
  funds = mode == 1 and ({100000, 25000, 10000})[d + 1] or 0
  sci, rep = 0, 0
  tech = {start = true}
  if mode == 3 then for t in all(TECH) do tech[t.id] = true end end
  fac = {}
  for f in all(FAC) do fac[f.id] = mode == 3 and 3 or 1 end
  crew = {{n = "Jebediah Kerman", st = "avail"}, {n = "Bill Kerman", st = "avail"}, {n = "Bob Kerman", st = "avail"}, {n = "Valentina Kerman", st = "avail"}}
  applicants = {}
  for i = 1, 3 do add(applicants, new_name()) end
  firsts, subj, sci_by, flags_planted = {}, {}, {}, {}
  contracts = {}
  vessels, saved_craft = {}, {}
  ut = 0
  for b in all(BODY) do b.th = b.th0 or b.th b.rang = 0 end
  craft = mode == 3 and stock_craft("Kerbal 1") or stock_craft("Jumping Flea")
  if mode == 1 then refill_contracts() end
  ksc_sel = 4
  save_game()
end
function new_name() return FIRST_NAMES[flr(rnd(#FIRST_NAMES)) + 1] .. ({"rick", "ner", "fry", "lie", "dorf", "son", "zer", "pont", "vin", "mon"})[flr(rnd(10)) + 1] .. " Kerman" end
for b in all(BODY) do b.th0 = b.th end
function fac_lvl(id) return fac and fac[id] or 1 end
-- missing: the vessel is terminated in the Tracking Station.
function kill_kerbal(name, missing)
  for c in all(crew) do if c.n == name then c.st = "kia" c.lost_now = true c.back = missing and difficulty() < 2 and ut + 7200 or nil end end
  if not missing then rep -= 10 end
end
function crew_respawn()
  for c in all(crew or {}) do if c.st == "kia" and c.back and ut >= c.back then c.st, c.back = "avail", nil end end
end
function kerbal_home(name, v)
  for c in all(crew) do if c.n == name then c.st = "avail" c.flights = (c.flights or 0) + 1 end end
  local known = false
  for c in all(crew) do if c.n == name then known = true end end
  if not known then add(crew, {n = name, st = "avail"}) end
  contract_event("rescued", name)
end
FIRST_TEXT = {launch = "First Launch", space = "Reached Space", orbit = "Orbit", fly = "Flyby", land = "Landing", splash = "Splashdown", flag = "Flag", ret = "Return"}
function world_first(id)
  if firsts[id] then return end
  firsts[id] = true
  local kind, bi = string.match(id, "^(%a+)(%d*)$")
  bi = tonumber(bi) or KERBIN
  local b = BODY[bi]
  local mult = bi == KERBIN and 1 or (b.sci[5] or 1)
  local base = ({launch = 1, space = 2, orbit = 3, fly = 3, land = 5, splash = 1, flag = 4, ret = 4})[kind] or 1
  local f, s, r = flr(base * 1500 * mult), base * 2 * mult, base * 3 * mult
  if gmode == 1 then funds += f rep += r end
  if gmode ~= 3 then sci += s end
  local name = (FIRST_TEXT[kind] or kind) .. (kind ~= "launch" and kind ~= "space" and (": " .. b.n) or "")
  if act then fnote("World First: " .. name) end
  float_text("+" .. fmoney(f), state == "flight" and GW - 36 or GW // 2, state == "flight" and 48 or 64)
  sfx("powerup")
  contract_event("first", id)
end
function check_progress(v)
  if v.kind == "flag" then return end
  local b = BODY[v.body]
  local _, alt = vgeo(v)
  if v.body == KERBIN and alt > 70000 then world_first("space") end
  if not v.landed and flight_t % 10 == 0 then
    local o = v.orb or elems(b.mu, v.x, v.y, v.vx, v.vy)
    local pe, ap = pe_ap(o)
    if o.e < 1 and pe > b.R + (b.atm or (b.amp * 1.5)) and ap < b.soi then
      world_first(v.body == KERBIN and "orbit" or ("orbit" .. v.body))
      if v.vis then v.vis[v.body] = max(v.vis[v.body] or 0, 2) end
      contract_event("orbit", v.body, v, pe - b.R, ap - b.R)
    end
  end
  if v.vis and v.body ~= KERBIN then v.vis[v.body] = max(v.vis[v.body] or 0, 1) end
end

EXPLORE = {MUN, MINMUS, 3, 8, 2, 10, 11, 17}
function refill_contracts()
  if gmode ~= 1 then return end
  local ch = chain_contract()
  if ch then ch.st = "offer" add(contracts, ch) end
  local offers = 0
  for c in all(contracts) do if c.st == "offer" then offers += 1 end end
  local guard = 0
  while offers < 5 and guard < 30 do
    guard += 1
    local c = gen_contract()
    if c then
      local dup = false
      for o in all(contracts) do if o.title == c.title and o.st ~= "done" then dup = true end end
      if not dup then c.st = "offer" add(contracts, c) offers += 1 end
    end
  end
end
function reached(bi) return firsts["fly" .. bi] or bi == KERBIN or bi == MUN or bi == MINMUS end
function chain_contract()
  local function have(key) for c in all(contracts) do if c.key == key and c.st ~= "done" then return true end end return false end
  for ch in all({{"launch", "Launch our first vessel!", 2000, 0, 2, 0}, {"space", "Escape the atmosphere!", 8000, 2, 6, 1000}, {"orbit", "Orbit Kerbin!", 18000, 5, 12, 4000}}) do
    if not firsts[ch[1]] then
      if not have(ch[1]) then return {typ = "first", key = ch[1], title = ch[2], f = ch[3], s = ch[4], r = ch[5], adv = ch[6]} end
      return nil
    end
  end
end
function gen_contract()
  local r = rnd(1)
  if r < 0.22 then
    for bi in all(EXPLORE) do
      if not firsts["orbit" .. bi] then return {typ = "first", key = "orbit" .. bi, title = "Explore " .. BODY[bi].n, f = flr(30000 * BODY[bi].sci[5]), s = 10 * BODY[bi].sci[5], r = 20, adv = 8000} end
    end
  end
  local bods = {KERBIN}
  if firsts.orbit then add(bods, MUN) add(bods, MINMUS) end
  for b in all(BODY) do if firsts["fly" .. b.i] and b.i ~= MUN and b.i ~= MINMUS then add(bods, b.i) end end
  local bi = rnd(bods)
  local b = BODY[bi]
  local m = bi == KERBIN and 1 or b.sci[5]
  if r < 0.55 then
    local cands = {}
    for p in all(PART) do if part_unlocked(p) and (p.k == "eng" or p.k == "srb" or p.k == "dec" or p.k == "chute" or p.k == "leg" or p.k == "rdec") then add(cands, p) end end
    if #cands == 0 then return nil end
    local p = rnd(cands)
    local conds = {{w = "pad", t = "landed at the Launch Pad"}, {w = "splash", t = "splashed down at Kerbin"}}
    local lo = 1000 * flr(rnd(15) + 2)
    add(conds, {w = "fly", lo = lo, hi = lo + 6000, t = "flying over Kerbin"})
    if firsts.orbit then add(conds, {w = "orbit", b = KERBIN, t = "in orbit of Kerbin"}) end
    if firsts["fly" .. MUN] then add(conds, {w = "orbit", b = MUN, t = "in orbit of the Mun"}) add(conds, {w = "land", b = MUN, t = "landed at the Mun"}) end
    local cd = rnd(conds)
    local k = cd.w == "pad" and 0.4 or cd.w == "fly" and 1 or cd.w == "splash" and 0.8 or 2.5
    return {typ = "test", part = p.i, cond = cd, title = "Test " .. p.n .. " " .. cd.t .. (cd.lo and (" " .. fmoney(cd.lo) .. "-" .. fmoney(cd.hi) .. "m") or "") .. (cd.slo and (" " .. cd.slo .. "-" .. cd.shi .. "m/s") or ""), f = flr(3000 * k * (bi == KERBIN and 1 or m)), s = 2 * k, r = 3, adv = 500}
  elseif r < 0.7 then
    local amt = flr(6 * m)
    return {typ = "sci", b = bi, amt = amt, got = 0, title = "Gather scientific data from " .. b.n, f = flr(6000 * m), s = 0, r = 6, adv = 1500}
  elseif r < 0.82 and bi ~= KERBIN then
    return {typ = "flag", b = bi, title = "Plant a flag on " .. b.n, f = flr(20000 * m), s = 5 * m, r = 15, adv = 5000}
  elseif r < 0.93 then
    local lo = (b.atm or b.amp * 2) + b.R * (0.05 + rnd(0.3))
    lo = flr(lo / 1000) * 1000
    local hi = lo + flr(b.R * 0.4 / 1000) * 1000
    return {typ = "sat", b = bi, lo = lo, hi = hi, title = "Put a satellite into orbit of " .. b.n .. " (" .. fmoney(lo / 1000) .. "-" .. fmoney(hi / 1000) .. "km)", f = flr(12000 * m), s = 3 * m, r = 8, adv = 3000}
  elseif firsts.orbit then
    local n = new_name()
    return {typ = "rescue", who = n, title = "Rescue " .. n .. " from orbit of Kerbin", f = 24000, s = 0, r = 15, adv = 0}
  end
  return nil
end
function contract_accept(c)
  local active = 0
  for o in all(contracts) do if o.st == "active" then active += 1 end end
  if active >= LIM.mc[fac_lvl("mc")] then float_text("Mission Control full", GW // 2, MID_Y) sfx("hit") return end
  c.st = "active"
  funds += c.adv
  if c.typ == "rescue" then spawn_rescue(c) end
  if c.typ == "first" and firsts[c.key] then contract_done(c) end
  sfx("coin")
end
function contract_done(c)
  if c.st ~= "active" then return end
  c.st = "done"
  funds += c.f sci += c.s rep += c.r
  float_text("Contract complete! +" .. fmoney(c.f), GW // 2, 80, 60)
  if act then fnote("Contract complete!") end
  jingle("level")
  emit("confetti", GW // 2, 60, 20)
  refill_contracts()
end
function spawn_rescue(c)
  local b = BODY[KERBIN]
  local r = b.R + 80000 + rnd(40000)
  local a = rnd(TAU)
  local vs = msqrt(b.mu / r)
  local v = {kind = "ship", name = c.who .. "'s Wreckage", body = KERBIN, stack = {node(PID["Mk1 Command Pod"])}, crew = {c.who}, thr = 0, sas = 0, om = 0, stg = 1, nst = 0, data = {}, log = {}, vis = {}, heat = 0, met0 = ut}
  each_node(v.stack, function(nd) nd.fuel = 0 end)
  v.x, v.y, v.vx, v.vy = r * mcos(a), r * msin(a), -vs * msin(a), vs * mcos(a)
  vrecalc(v)
  to_rails(v)
  add(vessels, v)
end
function contract_event(kind, a, b, x, y)
  if not contracts then return end
  for c in all(contracts) do
    if c.st == "active" then
      if c.typ == "first" and kind == "first" and a == c.key then contract_done(c) end
      if c.typ == "flag" and kind == "flag" and a == c.b then contract_done(c) end
      if c.typ == "sci" and kind == "sci" and a == c.b then c.got += b if c.got >= c.amt then contract_done(c) end end
      if c.typ == "rescue" and kind == "rescued" and a == c.who then contract_done(c) end
      if c.typ == "sat" and kind == "orbit" and a == c.b and x >= c.lo and y <= c.hi then
        local probe = stack_has(b.stack or {}, function(p) return p.k == "probe" end)
        if probe then contract_done(c) end
      end
    end
  end
end
function test_ok(v, c)
  if v.kind ~= "ship" then return false end
  local has = stack_has(v.stack, function(p) return p.i == c.part end)
  if not has then return false end
  local cd = c.cond
  local b = BODY[v.body]
  local _, alt = vgeo(v)
  if cd.w == "pad" then return v.landed and v.body == KERBIN and mabs(wrapa(v.lon)) < 0.004 end
  if cd.w == "splash" then return v.landed and v.splashed and v.body == KERBIN end
  if cd.w == "fly" then return not v.landed and v.body == KERBIN and alt >= cd.lo and alt <= cd.hi and (not cd.slo or (v.va or 0) >= cd.slo and (v.va or 0) <= cd.shi) end
  if cd.w == "land" then return v.landed and v.body == cd.b end
  if cd.w == "orbit" then
    if v.landed or v.body ~= cd.b then return false end
    local o = elems(b.mu, v.x, v.y, v.vx, v.vy)
    local pe = pe_ap(o)
    return o.e < 1 and pe > b.R + (b.atm or b.amp * 1.5)
  end
  return false
end
function test_done(c) fnote("Test complete") contract_done(c) end
function check_tests_staged(v)
  for c in all(contracts or {}) do if c.st == "active" and c.typ == "test" and test_ok(v, c) then
    local staged = false
    each_node(v.stack, function(nd) if nd.p == c.part and nd.stage == v.stg - 1 then staged = true end end)
    if staged then test_done(c) end
  end end
end

SLOT = {1024, 22000, 43000}
function save_string()
  local keep = {}
  for v in all(vessels) do if not v.dead then add(keep, v) end end
  local th = {}
  for b in all(BODY) do add(th, {b.th, b.rang}) end
  return serialize({gmode = gmode, funds = funds, sci = sci, rep = rep, tech = tech, fac = fac, crew = crew, applicants = applicants, firsts = firsts, subj = subj, sci_by = sci_by, flags = flags_planted, contracts = contracts, vessels = keep, saved_craft = saved_craft, craft = craft, ut = ut, th = th})
end
function apply_save(t)
  gmode, funds, sci, rep = t.gmode, t.funds, t.sci, t.rep
  tech, fac, crew, applicants = t.tech, t.fac, t.crew, t.applicants
  firsts, subj, sci_by, flags_planted = t.firsts, t.subj, t.sci_by, t.flags
  contracts, vessels, saved_craft, craft, ut = t.contracts, t.vessels, t.saved_craft, t.craft, t.ut
  for i, b in ipairs(BODY) do if t.th[i] then b.th, b.rang = t.th[i][1], t.th[i][2] end end
  if craft then auto_stage(craft) end
end
function save_game()
  if not gmode then return end
  local s = save_string()
  if #s > 20000 then
    while #s > 20000 and #vessels > 0 do deli(vessels, 1) s = save_string() end
  end
  save_put(SLOT[gmode] + 4, s)
  dset(10 + gmode, #s)
end
function load_game(mode)
  local n = dget(10 + mode)
  if n <= 0 then return false end
  local s = save_get(SLOT[mode] + 4, n)
  local t = deserialize(s)
  if type(t) ~= "table" then return false end
  apply_save(t)
  return true
end
function do_revert(where)
  local t = deserialize(revert_save)
  loaded, act = {}, nil
  if t then apply_save(t) end
  for c in all(crew) do if c.st == "mission" then
    local away = false
    for v in all(vessels) do for n in all(v.crew or {}) do if n == c.n then away = true end end end
    if not away then c.st = "avail" end
  end end
  craft = craft_copy(revert_craft) auto_stage(craft)
  revert_save = nil
  transition("fade", 16, function() if where == "pad" then vab_launch() else vab_open() end end)
end
