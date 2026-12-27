NC, NR = 13, 10                 -- grid cells: columns, rows (row 0 is the nearest)
CW, CH, SK = 27, 19, 4          -- cell width, cell depth on screen, shift right per row
LZ = 6                          -- land height above the sea (world units)
OXg, OYg = 5, 226
ZS = 1.7                        -- px per unit of height
function P(x, y, z) return OXg + x * CW + y * SK, OYg - y * CH - z * ZS end

TER, BLD, VAR, PIER, COMP, INNER, DIKE, SCO = {}, {}, {}, {}, {}, {}, {}, {}
-- terrain (0 water, 1 grass, 2 trees, 3 rock), building type (0 none, -1 pier), variety 0..1, land component, lagoon, reclaimed, points scored
NT = 15
H_, F_, M_, T_, V_, S_, B_, K_, Q_, L_, I_, R_, O_, D_, C_ = 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
TN = {"HOUSE", "FARM", "MILL", "CHAPEL", "VINEYARD", "SAWMILL", "HARBOR", "MARKET", "QUARRY", "LIGHTHOUSE", "INN", "BRIDGE", "ABBEY", "DIKE", "CASTLE"}
-- Laurels needed to unlock each type. A sunset gives 1 laurel, and a challenge done for the first time gives 2.
TUNLOCK = {0, 0, 0, 0, 3, 6, 10, 14, 19, 19, 25, 31, 38, 45, 53}
TALL = {[M_] = true, [T_] = true, [L_] = true, [C_] = true}
KINDS = {
  {name = "MEADOW", need = 0, land = 62, trees = 0.12, rocks = 2, types = {H_, F_, M_, T_, V_, K_, I_, C_},
    ch = {{"day", 6}, {"count", M_, 3}, {"single", 12}}},
  {name = "FOREST", need = 6, land = 64, trees = 0.42, rocks = 2, types = {H_, S_, F_, T_, O_, M_, K_, C_},
    ch = {{"day", 6}, {"count", S_, 4}, {"single", 14}}},
  {name = "CRAG", need = 19, land = 60, trees = 0.08, rocks = 10, types = {H_, Q_, L_, B_, M_, T_, I_, C_},
    ch = {{"day", 7}, {"count", L_, 2}, {"single", 16}}},
  {name = "TWINS", need = 31, land = 60, trees = 0.14, rocks = 3, types = {H_, B_, R_, F_, K_, L_, I_, C_},
    ch = {{"day", 7}, {"count", R_, 3}, {"single", 16}}},
  {name = "LAGOON", need = 45, land = 58, trees = 0.12, rocks = 2, types = {H_, B_, D_, F_, V_, K_, I_, C_},
    ch = {{"day", 7}, {"count", D_, 3}, {"single", 18}}},
  {name = "ISLETS", need = 62, land = 50, trees = 0.1, rocks = 3, types = {H_, R_, D_, B_, L_, K_, I_, C_},
    ch = {{"day", 8}, {"count", R_, 5}, {"single", 18}}},
  {name = "VOLCANO", need = 72, land = 62, trees = 0.1, rocks = 9, types = {H_, Q_, V_, T_, O_, F_, K_, C_},
    ch = {{"day", 8}, {"count", V_, 4}, {"single", 20}}},
}
KRULE = 1

function at(i, j) if i < 0 or j < 0 or i >= NC or j >= NR then return nil end return j * NC + i end
ORTH = {-1, 0, 1, 0, 0, -1, 0, 1}

local function label(keep)
  local lab, sizes, cells = {}, {}, {}
  local nl = 0
  for k = 0, NC * NR - 1 do
    COMP[k] = nil
    if TER[k] ~= 0 and not lab[k] then
      nl += 1
      local st, n = {k}, 0
      lab[k] = nl cells[nl] = {}
      while #st > 0 do
        local c = st[#st] st[#st] = nil n += 1 add(cells[nl], c)
        local ci, cj = c % NC, c // NC
        for d = 1, 7, 2 do
          local q = at(ci + ORTH[d], cj + ORTH[d + 1])
          if q and TER[q] ~= 0 and not lab[q] then lab[q] = nl st[#st + 1] = q end
        end
      end
      sizes[nl] = n
    end
  end
  local order = {}
  for l = 1, nl do
    local q = #order + 1
    while q > 1 and sizes[order[q - 1]] < sizes[l] do order[q] = order[q - 1] q -= 1 end
    order[q] = l
  end
  for r = 1, nl do
    for c in all(cells[order[r]]) do
      if r > keep or sizes[order[r]] < 3 then TER[c] = 0 else COMP[c] = r end
    end
  end
end

local function find_inner()
  local out, st = {}, {}
  for k = 0, NC * NR - 1 do
    local i, j = k % NC, k // NC
    if (i == 0 or j == 0 or i == NC - 1 or j == NR - 1) and TER[k] == 0 then out[k] = true add(st, k) end
  end
  while #st > 0 do
    local c = st[#st] st[#st] = nil
    local ci, cj = c % NC, c // NC
    for d = 1, 7, 2 do
      local q = at(ci + ORTH[d], cj + ORTH[d + 1])
      if q and TER[q] == 0 and not out[q] then out[q] = true st[#st + 1] = q end
    end
  end
  for k = 0, NC * NR - 1 do INNER[k] = (TER[k] == 0 and not out[k]) or nil end
end

-- Generation runs as a coroutine over several updates (GENJOB). GY yields inside this coroutine until the next update.
function GY() if coroutine.isyieldable() then coroutine.yield() end end

VOLC = -1
function gen_island(kind, seed)
  srand(seed) noise_seed(seed)
  VOLC = -1
  local K = KINDS[kind]
  KRULE = kind
  local cand = {}
  local cx, cy = (NC - 1) / 2, (NR - 1) / 2
  for j = 0, NR - 1 do
    for i = 0, NC - 1 do
      local k = j * NC + i
      TER[k] = 0 BLD[k] = 0 VAR[k] = rnd(1) PIER[k] = nil SCO[k] = 0 DIKE[k] = nil
      if i >= 1 and i <= NC - 2 and j >= 1 and j <= NR - 2 then
        local dx, dy = (i - cx) / (cx - 0.3), (j - cy) / (cy - 0.3)
        local d = sqrt(dx * dx + dy * dy)
        local n = noise(i * 0.27 + 3, j * 0.35)
        local v
        if kind == 4 then
          local dl = sqrt(((i - cx * 0.45) / (cx * 0.55)) ^ 2 + dy * dy)
          local dr = sqrt(((i - cx * 1.55) / (cx * 0.55)) ^ 2 + dy * dy)
          v = 1 - min(dl, dr) + n * 0.7
          if i == flr(cx) then v = -9 end
        elseif kind == 5 then
          v = 1 - abs(d - 0.72) * 2.4 + n * 0.45
          if d < 0.44 then v = -9 end
        elseif kind == 6 then
          v = noise(i * 0.55 + 7, j * 0.6) * 1.4 - d * 0.4 + rnd(0.1)
        elseif kind == 3 then
          v = 1 - d + (noise(i * 0.6 + 9, j * 0.65) - 0.5) * 1.3 + n * 0.3
        else
          v = 1 - d + n * 0.8
        end
        add(cand, {k, v + rnd(0.02)})
        if i == 6 then GY() end
      end
    end
    GY()
  end
  GY()
  table.sort(cand, function(a, b) return a[2] > b[2] end)
  GY()
  for q = 1, min(#cand, K.land) do if cand[q][2] > -5 then TER[cand[q][1]] = 1 end end
  GY()
  label(kind == 4 and 2 or (kind == 6 and 6 or 1))
  GY()
  find_inner()
  local land = {}
  for k = 0, NC * NR - 1 do if TER[k] == 1 then add(land, {k, noise((k % NC) * 0.42 + 40, (k // NC) * 0.47) + rnd(0.05)}) end end
  GY()
  table.sort(land, function(a, b) return a[2] > b[2] end)
  GY()
  for q = 1, flr(#land * K.trees) do TER[land[q][1]] = 2 end
  local nr, tries = 0, 0
  if kind == 7 then
    local best, bd = nil, 99
    for e in all(land) do local c = e[1] local dd = abs(c % NC - cx) + abs(c // NC - cy) if dd < bd then best, bd = c, dd end end
    TER[best] = 3 VOLC = best
    local bi, bj = best % NC, best // NC
    for d = 1, 7, 2 do local q = at(bi + ORTH[d], bj + ORTH[d + 1]) if q and TER[q] ~= 0 and nr < 3 then TER[q] = 3 nr += 1 end end
  end
  while nr < K.rocks and tries < 400 do
    tries += 1
    local c = land[flr(rnd(#land)) + 1][1]
    if TER[c] ~= 3 and (kind ~= 3 or is_shore_cell(c) or rnd(1) < 0.3) then TER[c] = 3 nr += 1 end
  end
end

function is_shore_cell(k)
  local ci, cj = k % NC, k // NC
  for d = 1, 7, 2 do
    local q = at(ci + ORTH[d], cj + ORTH[d + 1])
    if q and TER[q] == 0 and BLD[q] == 0 then return true end
  end
  return false
end
local function water_next_to_land(i, j)
  for d = 1, 7, 2 do
    local q = at(i + ORTH[d], j + ORTH[d + 1])
    if q and (TER[q] ~= 0 or BLD[q] == R_) then return true end
  end
  return false
end

function valid(t, i, j)
  local k = at(i, j)
  if not k or BLD[k] ~= 0 then return false end
  local tr = TER[k]
  if t == R_ or t == D_ then return tr == 0 and water_next_to_land(i, j) and i > 0 and j > 0 and i < NC - 1 and j < NR - 1 end
  if t == Q_ then return tr == 3 and k ~= VOLC end
  if tr ~= 1 and tr ~= 2 then return false end
  if t == B_ or t == L_ then return is_shore_cell(k) end
  if t == C_ then for q = 0, NC * NR - 1 do if BLD[q] == C_ then return false end end end
  if t == O_ then
    for dj = -1, 1 do for di = -1, 1 do local q = at(i + di, j + dj) if q and BLD[q] > 0 then return false end end end
  end
  return true
end

-- Rules: {what, range, points}. "what" is a type, a set of types, "grass", "tree", "water", "rock" or "any".
RULES = {
  {base = 1, {H_, 1, 1}},
  {base = 0, {"grass", 1, 1}},
  {base = 0, {F_, 2, 2}, {M_, 2, -4}},
  {base = 0, {H_, 2, 1}, {T_, 3, -6}},
  {base = 2, {"grass", 1, 1}},                                   -- vineyard, with a rule for the shade of tall buildings
  {base = 0, {"tree", 2, 1}, {H_, 1, -2}},
  {base = 0, {"water", 1, 1}, {H_, 2, 1}, {B_, 2, -5}},
  {base = 0, {K_, 2, -4}},                                       -- market, with a rule for variety
  {base = 0, {"rock", 1, 2}, {H_, 2, 1}},
  {base = 0, {"water", 2, 1}, {B_, 3, 3}, {L_, 4, -8}},
  {base = 0, {{B_, K_}, 2, 3}, {H_, 1, -1}, {I_, 2, -5}},
  {base = 0, {H_, 1, 2}},                                        -- bridge, with a rule for the span
  {base = 3, {"tree", 2, 1}, {"rock", 2, 1}},
  {base = 2},
  {base = 0, {"any", 3, 1}},                                     -- castle, one per island
}
function kind_rules(t)
  if KRULE == 3 and t == M_ then return {"water", 2, 1} end
  if KRULE == 5 and t == B_ then return {"inner", 1, 1} end
  if KRULE == 6 and t == R_ then return {"any", 1, 1} end
  if KRULE == 7 and t == V_ then return {"rock", 1, 2} end
end
local function matches(what, q)
  local b = BLD[q]
  if type(what) == "table" then for w in all(what) do if b == w then return true end end return false end
  if what == "grass" then return TER[q] == 1 and b == 0 end
  if what == "tree" then return TER[q] == 2 and b == 0 end
  if what == "water" then return TER[q] == 0 and b == 0 end
  if what == "inner" then return TER[q] == 0 and b == 0 and INNER[q] end
  if what == "rock" then return TER[q] == 3 and b == 0 end
  if what == "any" then return b > 0 end
  return b == what
end

SHADE = {0, 1, 0, 2, -1, 1, 1, 1}
local PART, TOUCH = {}, {}
for k = 0, 200 do PART[k] = 0 end
local NT_ = 0
local TOT = 0
local function addp(q, v)
  if PART[q] == 0 then NT_ += 1 TOUCH[NT_] = q end
  PART[q] += v TOT += v
end
local function rule(i, j, w, r, v)
  local i0, i1, j0, j1 = max(0, i - r), min(NC - 1, i + r), max(0, j - r), min(NR - 1, j + r)
  for jj = j0, j1 do
    local row = jj * NC
    for ii = i0, i1 do
      if ii ~= i or jj ~= j then
        local q = row + ii
        if matches(w, q) then addp(q, v) end
      end
    end
  end
end
function score_at(t, i, j, C)
  local R = RULES[t]
  NT_ = 0 TOT = R.base
  for ri = 1, #R do rule(i, j, R[ri][1], R[ri][2], R[ri][3]) end
  local kr = kind_rules(t)
  if kr then rule(i, j, kr[1], kr[2], kr[3]) end
  if t == K_ then
    local best, bd = {}, {}
    for dj = -2, 2 do
      for di = -2, 2 do
        local q = at(i + di, j + dj)
        if q and (di ~= 0 or dj ~= 0) then
          local b = BLD[q]
          if b > 0 and b ~= K_ then
            local dd = abs(di) + abs(dj)
            if not best[b] or dd < bd[b] then best[b] = q bd[b] = dd end
          end
        end
      end
    end
    for b, q in pairs(best) do addp(q, 2) end
  end
  if t == V_ then
    for s = 1, 7, 2 do local q = at(i + SHADE[s], j + SHADE[s + 1]) if q and TALL[BLD[q]] then addp(q, -3) end end
  elseif TALL[t] then
    for s = 1, 7, 2 do local q = at(i - SHADE[s], j - SHADE[s + 1]) if q and BLD[q] == V_ then addp(q, -3) end end
  end
  if t == R_ then
    local function land(q) return q and (TER[q] ~= 0 or BLD[q] == R_) end
    if (land(at(i - 1, j)) and land(at(i + 1, j))) or (land(at(i, j - 1)) and land(at(i, j + 1))) then TOT += 4 end
  end
  if t == B_ and KRULE == 4 then
    local me = COMP[at(i, j)]
    for q = 0, NC * NR - 1 do if BLD[q] == B_ and COMP[q] and COMP[q] ~= me then addp(q, 2) end end
  end
  local n = 0
  for z = 1, NT_ do
    local q = TOUCH[z]
    local v = PART[q]
    if v ~= 0 then C[n + 1] = q C[n + 2] = v n += 2 end
    PART[q] = 0
  end
  for q = n + 1, #C do C[q] = nil end
  return TOT, n // 2
end

function rule_range(t)
  local r = 0
  for q = 1, #RULES[t] do r = max(r, RULES[t][q][2]) end
  local kr = kind_rules(t)
  if kr then r = max(r, kr[2]) end
  if t == K_ or t == V_ then r = max(r, 2) end
  return r
end

function pier_cell(i, j)
  local PD = {0, -1, 1, 0, -1, 0, 0, 1}
  for q = 1, 7, 2 do
    local c = at(i + PD[q], j + PD[q + 1])
    if c and TER[c] == 0 and BLD[c] == 0 then return c end
  end
end

function any_valid(t)
  for j = 0, NR - 1 do for i = 0, NC - 1 do if valid(t, i, j) then return true end end end
  return false
end

function grow_trees(n)
  local cand = {}
  for k = 0, NC * NR - 1 do
    if TER[k] == 1 and BLD[k] == 0 and not DIKE[k] then
      local i, j = k % NC, k // NC
      for d = 1, 7, 2 do local q = at(i + ORTH[d], j + ORTH[d + 1]) if q and TER[q] == 2 and BLD[q] == 0 then add(cand, k) break end end
    end
  end
  for q = 1, min(n, #cand) do TER[deli(cand, flr(rnd(#cand)) + 1)] = 2 end
  OBJ_DIRTY = true
end

function challenge_done(c)
  local kd = c[1]
  if kd == "day" then return run_sunsets + 1 >= c[2] end
  if kd == "count" then local n = 0 for k = 0, NC * NR - 1 do if BLD[k] == c[2] then n += 1 end end return n >= c[3] end
  if kd == "single" then for k = 0, NC * NR - 1 do if BLD[k] > 0 and SCO[k] >= c[2] then return true end end end
  return false
end
