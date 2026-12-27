
function node_frame(v, t)
  local o = v.orb or elems(BODY[v.body].mu, v.x, v.y, v.vx, v.vy)
  local M = o.M + o.n * (t - ut)
  local x, y, vx, vy = state_of(o, M)
  return x, y, vx, vy, o
end
function node_set(v)
  local n = v.node
  local x, y, vx, vy = node_frame(v, n.t)
  local s = msqrt(vx * vx + vy * vy)
  local px, py = vx / s, vy / s
  local rx, ry = py * (v.orb and v.orb.dir or 1), -px * (v.orb and v.orb.dir or 1)
  if rx * x + ry * y < 0 then rx, ry = -rx, -ry end
  n.dvx, n.dvy = px * n.pro + rx * n.rad, py * n.pro + ry * n.rad
  n.ax, n.ay = 0, 0
end
function node_left(v)
  local n = v.node
  if not n.dvx then return nil end
  local x, y = n.dvx - n.ax, n.dvy - n.ay
  return {x, y, msqrt(x * x + y * y)}
end
function node_orbit(v)
  local n = v.node
  local x, y, vx, vy = node_frame(v, n.t)
  local l = node_left(v)
  if not l then return nil end
  return elems(BODY[v.body].mu, x, y, vx + l[1], vy + l[2]), x, y
end
function node_create(v)
  if not v.orb then v.orb = elems(BODY[v.body].mu, v.x, v.y, v.vx, v.vy) end
  local o = v.orb
  local dt = o.e < 1 and o.P / 4 or 600
  v.node = {t = ut + dt, pro = 0, rad = 0, ax = 0, ay = 0}
  node_set(v)
  nodeedit = true node_handle = 1 node_hold = 0
  mapview = 1
  sfx("select")
end
function warp_to_node(v)
  warp_to = v.node.t - (burn_time(v, v.node.dvx and msqrt(v.node.dvx ^ 2 + v.node.dvy ^ 2) or 0) or 0) / 2 - 10
  if can_rails(v) then wi = 2 end
end
function node_input()
  local v = act
  local n = v.node
  if not n then nodeedit = false return end
  local held = btn(BTN_UP) or btn(BTN_DOWN) or btn(BTN_LEFT) or btn(BTN_RIGHT)
  node_hold = held and node_hold + 1 or 0
  local acc = node_hold < 10 and 1 or node_hold < 30 and 5 or node_hold < 60 and 20 or 60
  local d = (btn(BTN_UP) and 1 or 0) - (btn(BTN_DOWN) and 1 or 0)
  if d ~= 0 then
    if node_handle == 1 then n.pro += d * 0.5 * acc else n.rad += d * 0.5 * acc end
    node_set(v)
    if node_hold % 4 == 1 then sfx{wave = "tri", freq = 500 + d * 60, ms = 25, vol = 0.25} end
  end
  local tdir = (btn(BTN_RIGHT) and 1 or 0) - (btn(BTN_LEFT) and 1 or 0)
  if tdir ~= 0 then
    local P = v.orb and v.orb.P or 3600
    n.t = max(ut + 10, n.t + tdir * (P or 3600) / 400 * acc)
    node_set(v)
  end
  if btnp(BTN_A) then node_handle = 3 - node_handle sfx("blip") end
  if btnp(BTN_B) then v.node = nil v.nodev = nil nodeedit = false sfx("hit") fnote("Node deleted") if v.sas == 4 then v.sas = 1 end end
  if btnp(BTN_Y) then nodeedit = false sfx("select") end
  if btnp(BTN_X) then map_next(true) end
  if btnp(BTN_START) then nodeedit = false warp_to_node(v) sfx("select") end
  if btnp(BTN_SELECT) and v.orb then
    local o = v.orb
    local m = o.M + o.n * (n.t - ut)
    local best
    for _, ma in ipairs(o.e < 1 and {0, PI} or {0}) do
      local d = o.e < 1 and ((ma - m) % TAU) or (ma - m)
      if d > 0.01 and (not best or d < best) then best = d end
    end
    if best then n.t = n.t + best / o.n node_set(v) sfx("blip") end
  end
end
function burn_time(v, dv)
  local T = 0
  each_node(v.stack, function(nd, k) local p = PART[nd.p] if (p.k == "eng") and (nd.on or nd.stage == v.stg) then T += p.thr * k end end)
  if T <= 0 then return nil end
  return dv * v.m / T
end

function situation(v)
  local b = BODY[v.body]
  local _, alt = vgeo(v)
  if v.landed then return v.splashed and 2 or 1 end
  if b.atm and alt < b.atm then return alt > b.fh and 4 or 3 end
  return alt > b.sh and 6 or 5
end
function subject(v, e)
  local b = BODY[v.body]
  local s = situation(v)
  local bio = ""
  if s <= 3 or (s == 5 and (e == "crew" or e == "eva")) then local la, lo = track_pos(v) bio = biome(b, lo, 0, la) end
  local key = e .. "@" .. b.i .. ":" .. s .. ":" .. bio
  local title = EXP[e].n .. " from " .. (s <= 2 and (b.n .. "'s " .. bio) or (SIT[s] .. " over " .. b.n .. (bio ~= "" and (" " .. bio) or "")))
  return key, b.sci[s] * EXP[e].v, title, s
end
function exp_ok(v, e)
  local s = situation(v)
  local E = EXP[e]
  if E.only == "landed" and s > 2 then return false end
  if E.only == "space" and s < 5 then return false end
  if E.only == "atm" and (s < 3 or s > 4) then return false end
  if E.noSpaceHigh and s == 6 then return false end
  return true
end
function sci_value(key, full) return full * (1 - (subj[key] or 0)) end
function run_exp(v, e, nd)
  if not exp_ok(v, e) then fnote("Cannot run " .. EXP[e].n .. " here") sfx("blip") return end
  local key, full, title = subject(v, e)
  for d in all(v.data) do if d.key == key then fnote("Data already stored") sfx("blip") return end end
  local val = sci_value(key, full)
  sci_box = {key = key, full = full, title = title, e = e, val = val, tx = val * EXP[e].tx, nd = nd}
  sfx{wave = "sq25", freq = 880, slide = 400, ms = 180, vol = 0.4}
  if nd then nd.used = true end
end
function add_data(v, d)
  for o in all(v.data) do if o.key == d.key then return end end
  add(v.data, d)
end
function gain_science(key, full, ratio, body)
  if gmode == 3 then return 0 end
  local c = subj[key] or 0
  local g = full * (1 - c) * ratio
  subj[key] = c + (1 - c) * ratio
  sci += g
  if body then sci_by[body] = (sci_by[body] or 0) + g contract_event("sci", body, g) end
  return g
end
function sci_input()
  local b = sci_box
  if btnp(BTN_A) then
    add_data(act, {key = b.key, full = b.full, title = b.title, e = b.e, body = act.body})
    fnote("Data stored") sfx("pickup")
    sci_box = nil
  elseif btnp(BTN_Y) and act_ant() then
    local g = gain_science(b.key, b.full, EXP[b.e].tx, act.body)
    float_text("+" .. fmt1(g) .. " science", GW // 2, 100) sfx("coin")
    emit("sparks", GW // 2, 110, 10)
    sci_box = nil
  elseif btnp(BTN_B) then
    sci_box = nil sfx("hit")
    if b.nd then b.nd.used = false end
  end
end
function act_ant()
  local v = act
  if v.kind == "kerbal" then return v.mother and v.mother.ant end
  return v.ant
end
function transmit_all(v)
  local tot = 0
  for d in all(v.data) do tot += gain_science(d.key, d.full, EXP[d.e].tx, d.body) end
  v.data = {}
  float_text("+" .. fmt1(tot) .. " science", GW // 2, 100) sfx("coin")
end

function ymenu_open()
  local v = act
  local it = {}
  local function A(label, f) add(it, {l = label, f = f}) end
  if v.kind == "kerbal" then
    A("EVA Report", function() run_exp(v, "eva") end)
    if v.landed then
      if fac_lvl("rnd") >= 2 or gmode == 3 then A("Take Surface Sample", function() run_exp(v, "soil") end) end
      A("Plant Flag", function() plant_flag(v) end)
    end
    for o in all(loaded) do
      if o.kind == "ship" and not o.dead and #o.crew < o.crewcap and mabs(o.x - v.x) + mabs(o.y - v.y) < 12 then
        A("Board " .. o.name, function() board(v, o) end)
      end
    end
  else
    if #v.crew > 0 then
      A("Crew Report", function() run_exp(v, "crew") end)
    end
    local seen = {}
    each_node(v.stack, function(nd)
      local p = PART[nd.p]
      if p.exp and not seen[p.exp] and not (EXP[p.exp].once and nd.used) then
        seen[p.exp] = true
        A(EXP[p.exp].n, function() run_exp(v, p.exp, nd) end)
      end
    end)
    if v.ant and #v.data > 0 then A("Transmit Data", function() transmit_all(v) end) end
    local tl = {}
    for kid in all(BODY[v.body].kids) do add(tl, kid) end
    local b0 = BODY[v.body]
    if b0.par == 1 then for kid in all(BODY[1].kids) do if kid ~= v.body then add(tl, kid) end end end
    if #tl > 0 then
      A(v.target and ("Target: " .. BODY[v.target].n) or "Set Target", function()
        local ti = {}
        for k in all(tl) do add(ti, {l = BODY[k].n, f = function() v.target = k fnote("Target: " .. BODY[k].n) sfx("select") end}) end
        if v.target then add(ti, {l = "No target", f = function() v.target = nil end}) end
        ymenu = {items = ti, sel = 1}
      end)
    end
    if #v.crew > 0 then A("EVA: " .. v.crew[#v.crew], function() go_eva(v) end) end
    for c in all(contracts) do
      if c.st == "active" and c.typ == "test" and test_ok(v, c) then A("Run Test", function() test_done(c) end) end
    end
  end
  local first = mapview > 0 and #it + 1
  if not v.landed and v.kind ~= "flag" then
    if nodes_allowed() then
      if v.node then
        A("Edit Maneuver Node", function() nodeedit = true node_handle = 1 node_hold = 0 if mapview == 0 then mapview = 1 end end)
        A("Warp to Node", function() warp_to_node(v) end)
      else
        A("Maneuver Node", function() node_create(v) end)
      end
    end
  end
  if first then for i = #it, first, -1 do local e = deli(it, #it) add(it, e, 1) end end
  if v.landed and v.body == KERBIN and v.kind ~= "flag" then A("Recover Vessel", function() recover(v) end) end
  if revert_save then A("Revert Flight", function() do_revert("vab") end) end
  A(ALT_NAMES[ALT_SET or dget(21)], alt_switch)
  A("Space Center", function() leave_flight() end)
  ymenu = {items = it, sel = 1}
  sfx("select")
end
function ymenu_input()
  local m = ymenu
  if btnp(BTN_UP) then m.sel = (m.sel - 2) % #m.items + 1 sfx("blip") end
  if btnp(BTN_DOWN) then m.sel = m.sel % #m.items + 1 sfx("blip") end
  if btnp(BTN_A) then
    local f = m.items[m.sel].f
    ymenu = nil
    f()
  elseif btnp(BTN_X) then ymenu = nil alt_switch()
  elseif btnp(BTN_B) or btnp(BTN_Y) then ymenu = nil sfx("blip") end
end
function nodes_allowed() return gmode == 3 or fac_lvl("mc") >= 2 or difficulty() == 0 end
function conics_allowed() return gmode == 3 or fac_lvl("trk") >= 2 or difficulty() == 0 end

function recover(v)
  local b = BODY[KERBIN]
  local la, lo = track_pos(v)
  local d = msqrt(la * la + wrapa(lo) ^ 2) * b.R / 1000
  local f = mid(0.1, 1 - d / 1500, 1)
  if d < 1 then f = 1 end
  local cost = 0
  each_node(v.stack, function(nd, k) local p = PART[nd.p] cost += (p.c - p.fuel * 100) * k + nd.fuel * 100 * k end)
  if v.kind == "kerbal" then cost = 0 end
  local money = gmode == 1 and flr(cost * f) or 0
  funds += money
  local sc = 0
  for dd in all(v.data) do sc += gain_science(dd.key, dd.full, 1, dd.body) end
  for c in all(v.crew) do kerbal_home(c, v) end
  for bi, s in pairs(v.vis) do if bi ~= KERBIN then world_first("ret" .. bi) contract_event("return", bi) end end
  contract_event("recover", v)
  v.dead = true
  del(vessels, v)
  results = {title = "Vessel Recovered", lines = {
    {"Recovery:", fmoney(money) .. " (" .. flr(f * 100) .. "%)"},
    {"Distance from KSC:", fmt1(d) .. " km"},
    {"Science:", "+" .. fmt1(sc)},
    {"Crew:", #v.crew > 0 and table.concat(v.crew, ", ") or "-"}}, log = v.log, good = true, who = v.kind == "kerbal" and v.name or v.crew[1]}
  jingle("win")
  revert_save = nil
  stash_flight()
  state = "results" results_t = 0
end
function results_open(why)
  local lg = act and act.log or {}
  local kia = {}
  for c in all(crew) do if c.st == "kia" and c.lost_now then add(kia, c.n) c.lost_now = nil end end
  local n = 0
  for _ in pairs(firsts) do n += 1 end
  results = {title = why, lines = {{"Lost:", #kia > 0 and string.gsub(table.concat(kia, ", "), " Kerman", "") or "no crew"}, {"World firsts:", n .. "  (best " .. max(n, best_firsts or 0) .. ")"}}, log = lg, good = false, who = kia[1]}
  jingle("lose")
  stash_flight()
  state = "results" results_t = 0
end
function leave_flight()
  stash_flight()
  revert_save = nil
  transition("fade", 20, function() goto_ksc() end)
end
function on_touchdown(v, water)
  if v.vis then v.vis[v.body] = 3 end
  if not firsts["land" .. v.body] and v.body ~= KERBIN then fnote("Landed on " .. BODY[v.body].n .. "!") end
  if v.body ~= KERBIN or not water then world_first(water and ("splash" .. v.body) or ("land" .. v.body)) end
  if water then fnote("Splashed down") end
  contract_event("land", v.body)
end
function on_soi(v, bi, enter)
  fnote((enter and "Entering " or "Escaping to ") .. BODY[v.body].n)
  sfx("powerup")
  if enter then world_first("fly" .. bi) contract_event("flyby", bi) end
  if v.vis then v.vis[v.body] = max(v.vis[v.body] or 0, 1) end
  v.node = nil v.nodev = nil
  if v.sas == 4 then v.sas = 1 end
end
