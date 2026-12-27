state = "title"
kind = 1
score, day, mark0, mark1 = 0, 1, 0, 8
hand = {}
for t = 1, 15 do hand[t] = 0 end
sel = 1
ci, cj = 7, 5
cx_s, cy_s = 0, 0
sun_show, sun_goal = 0.2, 0.2
drops = {}
tally = nil
offers, pick = nil, 1
phase_t = 0
best_new = false
unlocked_now = {}
gulls = {}
for q = 1, 3 do gulls[q] = {x = rnd(400), y = 40 + rnd(120), vx = 0.25 + rnd(0.2), ph = rnd(1)} end
PREV = {}
sunsets_total = 0
run_sunsets = 0
BOT = false

function unlocked_types(kd)
  local u = {}
  for t in all(KINDS[kd or kind].types) do if sunsets_total >= TUNLOCK[t] then add(u, t) end end
  return u
end
function kind_open(kd) return sunsets_total >= KINDS[kd].need end

function day_inc(d)
  local base = ({8, 12, 16, 20})[d] or (20 + (d - 4) * 7)
  if d > 4 and d % 4 == 0 then base -= 2 end
  local m = ({0.8, 1, 1.25})[difficulty() + 1] or 1
  return max(4, flr(base * m + 0.5))
end

local function pack_rand(pool, n, out)
  local w = {}
  for q, t in ipairs(pool) do w[q] = t == H_ and 3 or (t == F_ and 2 or 1) end
  for _ = 1, n do
    local t = rnd(pool, w)
    if t then out[t] = (out[t] or 0) + 1 end
  end
  return out
end
function make_offers(d)
  local u = unlocked_types(kind_run)
  local pool = {}
  for t in all(u) do if any_valid(t) and (t ~= C_ or (d >= 6 and not castle_offered)) then add(pool, t) end end
  local intro = {}
  for q = 1, min(#pool, d - 1) do add(intro, pool[q]) end
  local new = (d <= #pool) and pool[d] or nil
  local n = 4 + flr(d / 3) + ((d % 4 == 0) and 1 or 0)
  local A, B = {}, {}
  if new then
    A[new] = (new == C_) and 1 or 2 A[H_] = (A[H_] or 0) + 1
    pack_rand(intro, n - 3, A)
    B[new] = 1
    pack_rand(intro, n - 1, B)
  else
    local np = {}
    for t in all(pool) do if t ~= C_ then add(np, t) end end
    pack_rand(np, n, A) pack_rand(np, n, B)
  end
  if A[C_] or B[C_] then castle_offered = true end
  return {A, B}
end

BUILT, SBUILT = 0, 0
function new_island(kd, seed)
  COVER = true COVER_B, COVER_S = BUILT, SBUILT
  VCRATER = nil PUFFS = {}
  gen_island(kd, seed)
  build_ground()
  SHOWN = {} CHIMS, MILLS, LAMPS = {}, {}, {} AHEAD = nil
  CLEARBUF = true
  SDIRTY = true SREB = nil OBJ_DIRTY = true STAMPQ = {}
  DIRTY = true REB = nil
end

function start_run() GENJOB = coroutine.create(start_run_now) end
function start_run_now()
  clear_run()
  kind_run = kind
  new_island(kind, flr(rnd(30000)) + 1)
  score, day, mark0 = 0, 1, 0
  mark1 = day_inc(1)
  for t = 1, NT do hand[t] = 0 end
  hand[H_] = 5
  castle_offered = false
  ch_done = {false, false, false}
  sel = H_
  local bd = 99
  for k = 0, NC * NR - 1 do
    if TER[k] == 1 then local d = abs(k % NC - 6) + abs(k // NC - 4.5) * 1.3 if d < bd then bd, ci, cj = d, k % NC, k // NC end end
  end
  run_sunsets = 0
  sun_show, sun_goal = 0, 0
  drops, tally = {}, nil
  phase = "idle"
  NEG = false invert(false)
  state = "play"
  music(data("day1.xm"), true)
end

function progress()
  return mid(0, (score - mark0) / max(1, mark1 - mark0), 1)
end

function next_type(t, dir)
  for q = 1, NT do
    t = (t - 1 + dir) % NT + 1
    if hand[t] > 0 then return t end
  end
  return t
end
function hand_size() local n = 0 for t = 1, NT do n += hand[t] end return n end
function can_play()
  for t = 1, NT do if hand[t] > 0 and any_valid(t) then return true end end
  return false
end

function AUTO() local bt, bi, bj = best_move({sel}) if bt then ci, cj = bi, bj end end
function best_move(types, tries)
  local bt, bi, bj, bs = nil, 0, 0, -999
  local C = {}
  if tries then
    for q = 1, tries do
      local t = types[flr(rnd(#types)) + 1]
      local i, j = flr(rnd(NC)), flr(rnd(NR))
      if valid(t, i, j) then
        local s = score_at(t, i, j, C)
        if s > bs then bt, bi, bj, bs = t, i, j, s end
      end
    end
    return bt, bi, bj
  end
  for t in all(types) do
    for j = 0, NR - 1 do
      for i = 0, NC - 1 do
        if valid(t, i, j) then
          local s = score_at(t, i, j, C) + rnd(0.5)
          if s > bs then bt, bi, bj, bs = t, i, j, s end
        end
      end
    end
  end
  return bt, bi, bj
end

function place(t, i, j, quiet)
  local k = at(i, j)
  local C = {}
  local pts = score_at(t, i, j, C)
  BLD[k] = t SCO[k] = pts
  if t == B_ then local pc = pier_cell(i, j) if pc then PIER[k] = pc BLD[pc] = -1 end end
  if t == D_ then TER[k] = 1 DIKE[k] = true BLD[k] = 0 end
  if t == F_ or t == B_ or t == D_ then add(STAMPQ, k) end
  SDIRTY = true OBJ_DIRTY = true
  SHOWN[k] = nil
  add(drops, {k = k, f = 0})
  DIRTY = true
  return pts, C
end

-- The sun moves at limited speed without overshoot, so the end of a shadow moves only about a pixel between two shadow pictures.
SUNV, SUNVMAX, SUNCAP = 0, 0.0022, 0.0022
function update_sun()
  local d = sun_goal - sun_show
  if d < -0.01 or abs(d) < 0.0002 then SUNV = 0 if abs(d) < 0.0002 then sun_show = sun_goal end end
  if d ~= 0 then
    local w = 0.07
    local dusk = state == "play" and score >= mark1
    SUNCAP = dusk and min(0.012, SUNCAP + 0.0004) or SUNVMAX
    if dusk then w = 0.14 end
    SUNV = mid(-SUNCAP, SUNV + w * w * d - 2 * w * SUNV, SUNCAP)
    sun_show += SUNV
  end
end

-- A run in progress is kept in the save, after the 64 dget cells.
local SAVE_AT = 512
function save_run()
  local t = {vo = VOLC, k = kind_run, s = score, d = day, m0 = mark0, m1 = mark1, h = hand, hs = hand_seen, co = castle_offered,
    cd = ch_done, rs = run_sunsets, T = {}, B = {}, V = {}, P = {}, D = {}, S = {}, C = {}, I = {}}
  for k = 0, NC * NR - 1 do
    t.T[k + 1], t.B[k + 1], t.V[k + 1], t.S[k + 1] = TER[k], BLD[k], VAR[k], SCO[k]
    t.P[k + 1], t.D[k + 1], t.C[k + 1], t.I[k + 1] = PIER[k] or -1, DIKE[k] and 1 or 0, COMP[k] or 0, INNER[k] and 1 or 0
  end
  local s = serialize(t)
  save_put(SAVE_AT, string.pack("<I4", #s) .. s)
end
function clear_run() save_put(SAVE_AT, string.pack("<I4", 0)) SAVED = nil end
function read_run()
  local h = save_get(SAVE_AT, 4)
  if not h or #h < 4 then return nil end
  local n = string.unpack("<I4", h)
  if n == 0 or n > 60000 then return nil end
  local s = save_get(SAVE_AT + 4, n)
  if not s then return nil end
  local t = deserialize(s)
  if type(t) ~= "table" or not t.T then return nil end
  return t
end
function resume_run(t)
  COVER = true COVER_B, COVER_S = BUILT, SBUILT
  kind_run = t.k kind = t.k KRULE = t.k VOLC = t.vo VCRATER = nil
  for k = 0, NC * NR - 1 do
    TER[k], BLD[k], VAR[k], SCO[k] = t.T[k + 1], t.B[k + 1], t.V[k + 1], t.S[k + 1]
    PIER[k] = t.P[k + 1] >= 0 and t.P[k + 1] or nil
    DIKE[k] = t.D[k + 1] == 1 or nil
    COMP[k] = t.C[k + 1] > 0 and t.C[k + 1] or nil
    INNER[k] = t.I[k + 1] == 1 or nil
  end
  build_ground()
  SHOWN = {} CHIMS, MILLS, LAMPS = {}, {}, {} AHEAD = nil
  CLEARBUF = true STAMPQ = {}
  SDIRTY = true SREB = nil OBJ_DIRTY = true
  DIRTY = true REB = nil OBJ_DIRTY = true
  score, day, mark0, mark1 = t.s, t.d, t.m0, t.m1
  for q = 1, NT do hand[q] = t.h[q] or 0 end
  hand_seen = t.hs
  castle_offered = t.co
  ch_done = t.cd
  run_sunsets = t.rs
  sel = next_type(1, 0) if hand[sel] == 0 then sel = next_type(sel, 1) end
  ci, cj = 6, 4
  sun_show = 0 sun_goal = progress()
  drops, tally = {}, nil
  phase = "idle"
  NEG = false invert(false)
  state = "play"
  if not can_play() then phase = "lastdusk" SINK = 0 end
  music(data(day % 2 == 0 and "day2.xm" or "day1.xm"), true)
end
