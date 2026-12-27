-- Lid factors (Mayo lid = 1): speed limit (vmax), glide, dive, bad landing loss (bad), tailwind length (tail), start speed (start).
LIDS = {
  {name = "Mayo lid", vmax = 1, glide = 1, dive = 1, bad = 1, tail = 1, start = 1},
  {name = "Bottle cap", vmax = 0.95, glide = 0.8, dive = 1, bad = 1, tail = 1, start = 1},     -- A lower glide value means a slower fall.
  {name = "Tin lid", vmax = 1.15, glide = 1, dive = 1, bad = 1.05, tail = 1, start = 1},
  {name = "Pot lid", vmax = 0.92, glide = 1.15, dive = 1.1, bad = 1, tail = 1, start = 1},
  {name = "Cookie tin lid", vmax = 0.85, glide = 0.95, dive = 1, bad = 1, tail = 1.15, start = 1},
  {name = "Gold lid", vmax = 1, glide = 1, dive = 1, bad = 1, tail = 1, start = 1},
}
LID_AT = {1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6}
WEAR_AT = {0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 4}

M_PER_UNIT = 1 / 50
local function m(x) return math.floor(x * M_PER_UNIT) end

-- Goal: counter function, target, text. Counts are per run. A level opened mid-ride counts from then (BASE), except for ABS counters.
local function dist() return m(C.x) end
local function far() return m(C.x) end
local function vill() return RUN.villages end
local function land() return land_at(C.x) end
local function streak() return RUN.streak end
local function air() return C.air and C.t_air / 60 or 0 end
local CNT = {}
local function count(f)
  CNT[f] = CNT[f] or function() return RUN[f] end
  return CNT[f]
end
local UNIT = {[streak] = "in a row", [vill] = "villages", [air] = "s in the air", [count("wires")] = "wires",
              [count("tails")] = "tailwinds", [count("roofs")] = "roofs", [count("jumps")] = "big jumps"}
local G = {
  {{dist, 1500, "Ride 1500 m"}, {streak, 5, "5 good landings in a row"}, {vill, 1, "Reach a village"}},
  {{count("tails"), 3, "3 tailwinds in one ride"}, {count("wires"), 1, "Slide along a wire"}, {dist, 2000, "Ride 2000 m"}},
  {{vill, 2, "Reach 2 villages"}, {streak, 8, "8 good landings in a row"}, {count("roofs"), 3, "Land on 3 roofs"}},
  {{land, 3, "Reach the roofs"}, {count("tails"), 10, "10 tailwinds in one ride"}, {dist, 2300, "Ride 2300 m"}},
  {{count("wires"), 3, "Slide along 3 wires"}, {streak, 10, "10 good landings in a row"}, {air, 2, "2 seconds in the air"}},
  {{count("chasms"), 1, "Fly over the river"}, {count("jumps"), 2, "Clear 2 big jumps"}, {dist, 2600, "Ride 2600 m"}},
  {{vill, 3, "Reach 3 villages"}, {streak, 12, "12 good landings in a row"}, {air, 3, "3 seconds in the air"}},
  {{count("tails"), 15, "15 tailwinds in one ride"}, {count("roofs"), 6, "Land on 6 roofs"}, {dist, 3000, "Ride 3000 m"}},
  {{land, 5, "Reach the high pass"}, {streak, 14, "14 good landings in a row"}, {count("jumps"), 2, "Clear 2 big jumps"}},
  {{land, 6, "Reach the night ridge"}, {streak, 16, "16 good landings in a row"}, {air, 4, "4 seconds in the air"}},
}
LEVELS = #G
GOALS = setmetatable({table.unpack(G)}, {__index = function(t, l)
  if SAVE.t_dist == 0 then SAVE.t_dist, SAVE.t_streak = SAVE.best + 300, SAVE.streak + 3 end
  local n = math.min(4, l - LEVELS)
  rawset(t, l, {{far, SAVE.t_dist, "Ride " .. SAVE.t_dist .. " m"}, {streak, SAVE.t_streak, SAVE.t_streak .. " good landings in a row"},
          {count("chasms"), n, n == 1 and "Fly over a river" or "Fly over " .. n .. " rivers"}})
  return rawget(t, l)
end})
VALVE = 3                             -- After this many rides at one level, two of its three goals are enough to open the next level.

-- the save: 64 numbers
-- 0 the save format (1), 1 the nest level (1 .. LEVELS + 1), 2..4 the goals of the level that are done,
-- 5 the best distance in m, 6 the furthest land, 7 the lid chosen, 8 the best streak, 9 the rides, 10 the thing worn
-- (0: none), 11 the rides at this level, 12 and 13 the distance and the streak asked for after level 10
SAVE = {}
function save_load()
  if dget(0) ~= 1 then
    for i = 0, 13 do dset(i, 0) end
    dset(0, 1) dset(1, 1) dset(7, 1)
  end
  SAVE = {level = dget(1), done = {dget(2) == 1, dget(3) == 1, dget(4) == 1}, best = dget(5), land = math.max(1, dget(6)),
          lid = math.max(1, dget(7)), streak = dget(8), rides = dget(9), wear = dget(10),
          lrides = dget(11), t_dist = dget(12), t_streak = dget(13)}
end
function save_write()
  dset(1, SAVE.level)
  for i = 1, 3 do dset(1 + i, SAVE.done[i] and 1 or 0) end
  dset(5, SAVE.best) dset(6, SAVE.land) dset(7, SAVE.lid) dset(8, SAVE.streak) dset(9, SAVE.rides) dset(10, SAVE.wear)
  dset(11, SAVE.lrides) dset(12, SAVE.t_dist) dset(13, SAVE.t_streak)
end
function lids_open() return LID_AT[math.min(SAVE.level, #LID_AT)] end
function wears_open() return WEAR_AT[math.min(SAVE.level, #WEAR_AT)] end

local ABS = {[land] = true, [streak] = true, [air] = true, [far] = true}
local BASE = {0, 0, 0}
function goals_start(at)
  for i = 1, 3 do
    local f = GOALS[SAVE.level][i][1]
    BASE[i] = at and not ABS[f] and f() or 0
  end
end
function goal_value(i)
  local f = GOALS[SAVE.level][i][1]
  return f() - (ABS[f] and 0 or BASE[i])
end

function goals_check()
  local g = GOALS[SAVE.level]
  for i = 1, 3 do
    if not SAVE.done[i] and goal_value(i) >= g[i][2] then
      SAVE.done[i] = true
      save_write()
      return i
    end
  end
end
-- Returns {lid = the new lid} or {wear = the index of the new item}, or true when only the level opens.
function level_open()
  local lb, wb = lids_open(), wears_open()
  SAVE.level += 1
  SAVE.done, SAVE.lrides = {false, false, false}, 0
  if SAVE.level > LEVELS then SAVE.t_dist, SAVE.t_streak = SAVE.best + 300, SAVE.streak + 3 rawset(GOALS, SAVE.level, nil) end
  save_write()
  if lids_open() > lb then return {lid = LIDS[lids_open()]} end
  if wears_open() > wb then return {wear = wears_open()} end
  return true
end
function level_up()
  SAVE.lrides += 1
  if goals_done() == 2 and SAVE.lrides >= VALVE then return level_open() end
  save_write()
end
function goals_done()
  local d = 0
  for i = 1, 3 do if SAVE.done[i] then d += 1 end end
  return d
end
function valve_open() return SAVE.lrides >= VALVE and goals_done() < 3 end
function meters(x) return m(x) end
function goal_counter(i, all)
  local g = GOALS[SAVE.level][i]
  local u = UNIT[g[1]] or all and (g[1] == dist or g[1] == far) and "m"
  if not u or g[2] <= 1 then return nil end
  local v = mid(0, goal_value(i), g[2])
  if g[1] == air then return string.format("%.1f/%g %s", v, g[2], u) end
  return math.floor(v) .. "/" .. g[2] .. " " .. u
end
function goal_focus()
  local best, bi = -1, nil
  for i = 1, 3 do
    if not SAVE.done[i] then
      local g = GOALS[SAVE.level][i]
      local r = goal_value(i) / g[2]
      if r > best then best, bi = r, i end
    end
  end
  return bi
end
function tick(x, y, c)
  for d = 0, 1 do line(x, y + 3 + d, x + 2, y + 5 + d, c) line(x + 2, y + 5 + d, x + 7, y + d, c) end
end
