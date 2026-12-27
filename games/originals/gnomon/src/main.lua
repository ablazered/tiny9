-- name: Gnomon
-- id: gnomon
-- how: Ⓨ Ⓧ turn the sun
--   Ⓐ put a block, Ⓑ take it back
--   shade every round plate at once
--   keep sun plates in the light
--   stripes: the next block's shadow
--   SELECT: a hint, three steps
-- controls: x/y=turn the sun a=put a block b=take a block select=hint
-- screen: min 384x168
-- made-with: Tiny9 Lua

-- main.lua: the levels, the rule and the flow of the game; guide.lua: the lines of the first levels and the hints;
-- look.lua draws the court. build.sh joins the three.
-- The court is seen from the front and above, square to the screen: only tops and front faces are visible. The sun is
-- behind the court, so shadows fall toward the player and every front face is in the shade. A solid of height z casts
-- its shadow z rows down and z * U cells aside (U: the sun): the height decides how far, the sun decides where.

GW, GH = 9, 6
ZMAX, UMAX = 4, 2.6
local W, H, CW, CH, CZ, OX, OY, WY
local TAU = 2 * math.pi
local floor, max, min, abs, sin, cos = math.floor, math.max, math.min, math.abs, math.sin, math.cos

-- id: the place of the level in the save. sun, sol: the solution for the hints, a range of the sun and {x, y, blocks}.
LEVELS = {
  {id = 15, n = 0, u = 1.3, cur = {6, 2}, sun = {-1.34, -0.90}, sol = {},
   ".........",
   "....2....",
   ".........",
   "..o......",
   ".........",
   "........."},
  {id = 16, n = 1, u = 0.0, cur = {3, 2}, sun = {-0.41, 0.41}, sol = {{5, 2, 1}},
   ".........",
   ".........",
   ".........",
   ".....o...",
   ".........",
   "........."},
  {id = 1, n = 1, u = -1.3, cur = {4, 2}, sun = {0.90, 1.34}, sol = {{5, 3, 1}},
   ".........",
   "..2......",
   ".........",
   "....o....",
   "......o..",
   "........."},
  {id = 19, n = 0, u = -1.0, cur = {4, 3}, sun = {0.90, 1.34}, sol = {},
   ".........",
   "....2....",
   ".........",
   "..*...o..",
   ".........",
   "........."},
  {id = 3, n = 1, u = 1.3, cur = {4, 1}, sun = {-1.34, -0.90}, sol = {{8, 3, 1}},
   ".........",
   ".........",
   "....2....",
   ".....*...",
   "..o....o.",
   "........."},
  {id = 17, n = 2, u = 1.0, cur = {3, 2}, sun = {0.90, 1.34}, sol = {{2, 2, 2}},
   ".........",
   ".........",
   ".........",
   "#########",
   "...#o#...",
   "........."},
  {id = 18, n = 1, u = -1.3, cur = {4, 2}, sun = {0.60, 0.84}, sol = {{2, 1, 1}},
   ".........",
   "..2......",
   ".........",
   "#########",
   "...#o#...",
   "........."},
  {id = 20, n = 0, u = 1.3, cur = {6, 2}, sun = {-0.10, 0.10}, sol = {},
   ".........",
   "....^....",
   "....*....",
   "....o....",
   ".........",
   "........."},
  {id = 6, n = 1, u = -1.3, cur = {4, 2}, sun = {1.40, 1.83}, sol = {{1, 4, 1}},
   ".^.......",
   ".........",
   "3..*.....",
   ".........",
   "..o......",
   "..o......"},
  {id = 21, n = 2, u = -1.3, cur = {4, 3}, sun = {0.90, 1.34}, sol = {{5, 1, 2}},
   ".........",
   ".2.......",
   "......o..",
   "...o...o.",
   ".........",
   "........."},
  {id = 5, n = 2, u = -1.3, cur = {4, 1}, sun = {0.94, 1.21}, sol = {{5, 2, 1}, {6, 0, 1}},
   ".........",
   ".......o.",
   ".3.......",
   "....2.o..",
   ".........",
   "....o...."},
  {id = 2, n = 2, u = 1.3, cur = {4, 2}, sun = {-2.32, -1.94}, sol = {{5, 0, 2}},
   ".........",
   "...o...3.",
   ".o.......",
   ".........",
   ".o.......",
   "........."},
  {id = 7, n = 2, u = 1.3, cur = {4, 2}, sun = {-0.13, 0.13}, sol = {{6, 4, 1}, {7, 1, 1}},
   ".........",
   ".....##..",
   ".......o.",
   "...3.....",
   ".........",
   "...o..o.."},
  {id = 8, n = 2, u = 1.3, cur = {4, 2}, sun = {-1.83, -1.40}, sol = {{8, 0, 2}},
   ".........",
   "......oo.",
   "..^..o...",
   ".........",
   "......*..",
   "........."},
  {id = 4, n = 2, u = -1.3, cur = {4, 2}, sun = {2.40, 2.60}, sol = {{0, 5, 1}, {5, 4, 1}},
   ".........",
   ".........",
   ".........",
   ".........",
   "......o..",
   ".o.....o."},
  {id = 11, n = 3, u = -1.3, cur = {3, 2}, sun = {0.90, 1.34}, sol = {{0, 4, 1}, {5, 1, 2}},
   "2........",
   ".o.......",
   "....*.o..",
   ".......o.",
   ".........",
   ".o......."},
  {id = 10, n = 3, u = 1.3, cur = {4, 2}, sun = {-2.60, -2.40}, sol = {{2, 2, 1}, {8, 2, 1}, {8, 4, 1}},
   "...3.....",
   "...*.....",
   ".o.....o.",
   "...*.....",
   ".......o.",
   "........."},
  {id = 9, n = 3, u = 1.3, cur = {4, 2}, sun = {-0.47, -0.32}, sol = {{6, 1, 3}},
   "....3....",
   ".........",
   ".........",
   "...o*o...",
   ".....o...",
   "........."},
  {id = 12, n = 3, u = 1.3, cur = {3, 2}, sun = {-0.75, -0.60}, sol = {{4, 1, 2}, {5, 1, 1}},
   "...2.....",
   "...o.....",
   "....o..^3",
   "...o*..o.",
   ".........",
   ".....o..."},
  {id = 13, n = 4, u = -1.3, cur = {4, 2}, sun = {1.32, 1.73}, sol = {{0, 1, 2}, {5, 4, 2}},
   "......2..",
   ".^.....o.",
   "..o......",
   "...o.....",
   ".......*.",
   "......oo."},
  {id = 14, n = 4, u = 1.3, cur = {4, 1}, sun = {-0.13, 0.13}, sol = {{1, 2, 1}, {5, 0, 1}, {5, 2, 1}, {6, 0, 1}},
   ".......#.",
   ".....oo..",
   "#........",
   ".o...o.3.",
   ".........",
   ".......o."},
}

-- S: solids {x,y,z0,z1,kind (1 stone, 2 block),shaders}. P: plates {x,y,sun,on,glow,shade,shaders,foresee()}. BT/HT: stone/block height. NO: no build
S, P, HT, BT, NO, BEHIND = {}, {}, {}, {}, {}, {}
U, UV, STOCK, LV, WON, T = 0, 0, 0, 1, 0, 0
TURNED, FADE = 0, 0
TITLE, PICK = true, 1
CX, CY = 1, 1
local fixed = {}
local function key(x, y) return y * GW + x end

local function resort()
  S = {}
  for _, s in ipairs(fixed) do S[#S + 1] = s end
  for y = 0, GH - 1 do for x = 0, GW - 1 do
    local h = HT[key(x, y)]
    local b = BT[key(x, y)]
    if h > 0 then S[#S + 1] = {x, y, b, b + h, 2} end
  end end
  table.sort(S, function(a, b) if a[2] ~= b[2] then return a[2] < b[2] end if a[3] ~= b[3] then return a[3] < b[3] end return a[1] < b[1] end)
  for _, p in ipairs(P) do
    local near = {}
    for i = 1, #S do
      local s = S[i]
      local d = p[2] - s[2] + 0.8
      if d > 0 and d - 1.6 < s[4] and d > s[3] and abs(p[1] - s[1]) < UMAX * min(s[4], d) + 1 then near[#near + 1] = s end
    end
    p[7] = near
  end
  for i = 1, #S do
    local s, near = S[i], {}
    for k = 1, #S do
      local o = S[k]
      local d = o[4] - s[4]
      if d > 0 and o[2] <= s[2] and s[2] - o[2] < d + 1 then near[#near + 1] = o end
    end
    s[6] = near
  end
  BEHIND = {}
  for _, p in ipairs(P) do for i = 1, #S do
    local s = S[i]
    if s[1] == p[1] and s[2] > p[2] and s[4] * CZ > (s[2] - p[2] - 0.5) * CH and s[3] * CZ < (s[2] - p[2] + 0.5) * CH then
      BEHIND[#BEHIND + 1] = {p, s}
      break
    end
  end end
end

function shaded(x, y, by)
  for i = 1, #by do
    local s = by[i]
    local a, b = max(s[3], y - s[2] - 1), min(s[4], y - s[2])
    if b > a then
      if U > 0.001 then a, b = max(a, (x - s[1] - 1) / U), min(b, (x - s[1]) / U)
      elseif U < -0.001 then a, b = max(a, (x - s[1]) / U), min(b, (x - s[1] - 1) / U)
      elseif x < s[1] or x > s[1] + 1 then b = a end
      if b > a then return true end
    end
  end
  return false
end
local RIM = {{0, 0}}
for i = 0, 7 do RIM[i + 2] = {cos(i * TAU / 8) * 0.29, sin(i * TAU / 8) * 0.29} end
local function cover(p)
  local n, x, y, by = 0, p[1] + 0.5, p[2] + 0.5, p[7]
  for i = 1, 9 do
    if shaded(x + RIM[i][1], y + RIM[i][2], by) then n += 1 end
    if n > 0 and n < i then return n end
  end
  return n
end

function load_level(i)
  LV = i
  local L = LEVELS[i]
  fixed, P, HT, BT, NO = {}, {}, {}, {}, {}
  for y = 0, GH - 1 do for x = 0, GW - 1 do
    HT[key(x, y)], BT[key(x, y)] = 0, 0
    local c = L[y + 1]:sub(x + 1, x + 1)
    if c == "o" or c == "*" then P[#P + 1] = {x, y, c == "*", false, 0, 0, {}, 0} end
    if c == "#" or c == "o" or c == "*" then NO[key(x, y)] = true end
    if tonumber(c) then fixed[#fixed + 1] = {x, y, 0, tonumber(c), 1} BT[key(x, y)] = tonumber(c) end
    if c == "^" then fixed[#fixed + 1] = {x, y, 2, 3, 1} BT[key(x, y)] = 3 end
  end end
  U, UV, STOCK, WON, PUT = L.u, 0, L.n, 0, {}
  CX, CY = L.cur[1], L.cur[2]
  resort()
  paint_court()
end

-- Save slot 2 + id: 1 if the level is solved, 2 if solved with a hint. Slot 0: the id of the level in play.
function solved(i) return dget(2 + LEVELS[i].id) end
function last_open()
  local n = 3
  for i = 1, #LEVELS do
    if solved(i) > 0 then n = max(n, i + 3) end
  end
  return min(#LEVELS, n)
end
local function unsolved(i)
  for k = i, #LEVELS do if solved(k) == 0 then return k end end
end
local function open_level(i)
  dset(0, LEVELS[i].id)
  guide_reset()
  load_level(i)
end
local menus
local function open_title(i)
  TITLE, PICK, FADE, WON = true, i, 16, 0
  U = dial_u(i)
  paint_title()
  menus()
end
function menus()
  if TITLE then menuitem(1) menuitem(2) menuitem(3) return end
  menuitem(1, "Show a hint", ask_hint)
  menuitem(2, "Clear the blocks", function() load_level(LV) end)
  menuitem(3, "Choose a level", function() open_title(LV) end)
end

function _init()
  W, H = SCREEN_W, SCREEN_H
  texticons()
  CH = floor(H * 0.108)
  CW, CZ = min(floor(CH * 1.42), (W - 60) // GW), floor(CH * 0.72)
  OX, OY = (W - GW * CW) // 2, H - GH * CH - floor(H * 0.09)
  WY = floor(OY * 0.52)
  make_stone()
  local last = 1
  for i = 1, #LEVELS do if LEVELS[i].id == dget(0) then last = i end end
  open_title(last)
  FADE = 0
  local song = data("court.xm")
  if song then music(song, true) end
end

HELD = 0
STAY = 0
PUT = {}
TOOK, FIRST = false, false
local function control()
  local d = (btn(BTN_Y) and 1 or 0) - (btn(BTN_X) and 1 or 0)
  if d ~= 0 then TURNED += 1 end
  HELD = d ~= 0 and HELD + 1 or 0
  UV = UV * 0.72 + d * (HELD < 7 and 0.005 or 0.0155)
  if abs(UV) < 0.0015 then UV = 0 end
  local u0 = U
  U = mid(-UMAX, U + UV, UMAX)
  if floor(u0 * 8) ~= floor(U * 8) then tone(1500, 8, WAVE_TRI, 40) end
  if btnp(BTN_LEFT, 8, 3) then CX = max(0, CX - 1) end
  if btnp(BTN_RIGHT, 8, 3) then CX = min(GW - 1, CX + 1) end
  if btnp(BTN_UP, 8, 3) then CY = max(0, CY - 1) end
  if btnp(BTN_DOWN, 8, 3) then CY = min(GH - 1, CY + 1) end
  if btnp(BTN_SELECT, -1) then ask_hint() end
  local k = key(CX, CY)
  local h = HT[k]
  if btnp(BTN_A, -1) then
    if not NO[k] and STOCK > 0 and BT[k] + h < ZMAX then HT[k] = h + 1 STOCK -= 1 PUT[#PUT + 1] = k resort() tone(330 + 60 * (BT[k] + h), 50, WAVE_TRI, 150)
    else
      tone(140, 60, WAVE_SQ25, 60)
      if LEVELS[LV].n > 0 then
        NOTE = NO[k] and (LEVELS[LV][CY + 1]:sub(CX + 1, CX + 1) == "#" and "No blocks on gravel" or "No blocks on a plate")
          or STOCK == 0 and "No blocks left. Ⓑ takes one back" or "Four high is the most"
        NOTET = 75
      end
    end
  end
  if btnp(BTN_B, -1) and #PUT > 0 then
    local i = #PUT
    if next_step() == "back" then while HT[PUT[i]] <= wanted(PUT[i]) do i -= 1 end
    elseif HT[k] > 0 then while PUT[i] ~= k do i -= 1 end end
    local at = table.remove(PUT, i)
    CX, CY = at % GW, at // GW
    HT[at] -= 1 STOCK += 1 resort() TOOK = true tone(220, 50, WAVE_TRI, 150)
  end
end

function _update()
  T += 1
  if FADE > 0 then FADE -= 1 end
  if TITLE then
    local d = (btnp(BTN_RIGHT, 8, 4) and 1 or 0) - (btnp(BTN_LEFT, 8, 4) and 1 or 0)
    local n = max(1, min(last_open(), PICK + d))
    if n ~= PICK then PICK = n tone(1500, 8, WAVE_TRI, 60) end
    U += (dial_u(PICK) - U) * 0.25
    if btnp(BTN_A, -1) then TITLE = false FADE = 16 open_level(PICK) menus() tone(440, 90, WAVE_TRI, 150) end
    return
  end
  if WON > 0 then
    if WON == 13 and STAY < 18 then STAY += 1 return end
    WON += 1
    if WON == 66 then tone(880, 260, WAVE_TRI, 130) tone_at(4, 1320, 400, WAVE_TRI, 100) end
    if WON > WIN_END then
      local n = FIRST and unsolved(LV + 1) or LV + 1
      if FIRST and not n or n > #LEVELS then open_title(LV) else FADE = 16 open_level(n) menus() end
    end
    return
  end
  control()
  local all, done = true, 0
  for i = 1, #P do
    local p = P[i]
    p[6] = cover(p)
    local on = p[6] == (p[3] and 0 or 9)
    if on and not p[4] then p[5] = 12 tone(660, 90, WAVE_TRI, 130) end
    p[4] = on
    if p[5] > 0 then p[5] -= 1 end
    all = all and on
    if on then done += 1 end
  end
  if all then
    WON, STAY, FIRST = 1, 0, solved(LV) == 0
    if HINT == 0 then dset(2 + LEVELS[LV].id, 1) elseif FIRST then dset(2 + LEVELS[LV].id, 2) end
    jingle("win")
  else guide_update(done) end
end

