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

local function disc(px, py, r, c) ovalfill(px - r * CW, py - r * CH, px + r * CW, py + r * CH, c) end
local function ring(px, py, r) oval(px - r * CW, py - r * CH, px + r * CW, py + r * CH, 7) end
local function center(p) return OX + (p[1] + 0.5) * CW, OY + (p[2] + 0.5) * CH end

HINT, HINTT = 0, 0
ONE = nil                                -- the block of the second hint: {x, y, number of blocks on the cell including this block}
OFFER = 0
local IDLE, BEST = 0, 0
NOTE, NOTET = "", 0
local FULL = 0
local STUCK, FULLSTUCK = 1800, 900       -- Times in updates. A hint is offered after one minute, or after 30 seconds when no block is left.
local OFFERED = false

function guide_reset() NOTET, OFFERED = 0, false HINT, HINTT, ONE, IDLE, BEST, OFFER, FULL, TURNED = 0, 0, nil, 0, 0, 0, 0, 0 end

local function steps(L) return min(3, 1 + L.n) end
function ask_hint()
  if TITLE or WON > 0 then return end
  local L = LEVELS[LV]
  local n = steps(L)
  OFFER, HINTT = 0, 0
  if HINT == n then tone(140, 60, WAVE_SQ25, 60) return end
  HINT += 1
  if HINT == 2 then
    local b = L.sol[1]
    for _, c in ipairs(L.sol) do if HT[key(c[1], c[2])] < c[3] then b = c break end end
    ONE = {b[1], b[2], min(b[3], HT[key(b[1], b[2])] + 1)}
  end
  tone(990, 60, WAVE_TRI, 110) tone_at(2, 1320, 90, WAVE_TRI, 90)
end

function guide_update(done)
  IDLE += 1 HINTT += 1
  if NOTET > 0 then NOTET -= 1 end
  FULL = STOCK == 0 and LEVELS[LV].n > 0 and FULL + 1 or 0
  if done > BEST then BEST, IDLE = done, 0 end
  if HINT == 0 and not OFFERED and (IDLE >= STUCK or IDLE >= FULLSTUCK and FULL >= FULLSTUCK) then OFFER, OFFERED = 240, true end
  if OFFER > 0 then OFFER -= 1 end
end

function slip(t, x, y)
  local w = text_width(t)
  x = max(4, min(W - w - 5, floor(x - w / 2))) y = max(3, min(H - 13, floor(y) - 12))
  rectfill(x - 4, y - 3, x + w + 2, y + 11, 0) rect(x - 4, y - 3, x + w + 2, y + 11, 7)
  print(t, x, y, 7)
end
local function over(x, y) return OX + (x + 0.5) * CW, OY + y * CH - 2 end

local function stack() for i = 0, GW * GH - 1 do if HT[i] > 1 then return true end end end
local TIPS = {
  [15] = function()
    slip("Ⓨ Ⓧ turn the shadow onto the plate", over(4, 5.6))
  end,
  [16] = function()
    if STOCK > 0 then slip("Ⓐ places a block. Stripes: its shadow", over(4, 1.4)) end
  end,
  [19] = function()
    if P[1][6] > 0 then slip("Keep the sun plate in the light", over(2, 5.4)) end
  end,
  [17] = function()
    if not stack() then slip("Ⓐ twice: a stack, two rows of shadow", over(4, 1.4)) end
  end,
  [21] = function() slip("A stack of two can shade two plates", over(4, 5.4)) end,
  [18] = function()
    if HT[key(2, 1)] == 0 then slip("Put the block on top of the stone", over(5, 1.4)) end
  end,
  [20] = function() slip("Light passes under the arch", over(4, 5.4)) end,
}

local Q = array(12, "f32")
local function shadow(s, h, k)
  local a, b = max(s[3], h) - h, s[4] - h
  if k then a *= k b *= k end
  local x, y = OX + s[1] * CW, OY + s[2] * CH - h * CZ
  local ax, ay, bx, by = x + a * U * CW, y + a * CH, x + b * U * CW, y + b * CH
  if U >= 0 then
    Q[0] = ax Q[1] = ay Q[2] = ax + CW Q[3] = ay Q[4] = bx + CW Q[5] = by
    Q[6] = bx + CW Q[7] = by + CH Q[8] = bx Q[9] = by + CH Q[10] = ax Q[11] = ay + CH
  else
    Q[0] = ax Q[1] = ay Q[2] = ax + CW Q[3] = ay Q[4] = ax + CW Q[5] = ay + CH
    Q[6] = bx + CW Q[7] = by + CH Q[8] = bx Q[9] = by + CH Q[10] = bx Q[11] = by
  end
end

local NEXT = {}
local function foresee(p, z)
  local x, y, d = p[1] + 0.5, p[2] + 0.5, p[2] - CY
  if p[4] ~= p[3] or d < 0 or d - 0.8 >= z + 1 or d + 0.8 <= z then return 0 end
  if abs(p[1] - CX - U * min(z + 0.5, d)) > 1.5 + abs(U) then return 0 end
  local n = shaded(x, y, NEXT) and 1 or 0
  if n == 0 and not p[3] then return 0 end
  for i = 2, 9 do
    local a, b = x + RIM[i][1], y + RIM[i][2]
    if p[3] then if shaded(a, b, NEXT) then return 2 end
    elseif not shaded(a, b, NEXT) and not shaded(a, b, p[7]) then return 1 end
  end
  return p[3] and n * 2 or 2
end
local function next_plate(p)
  local px, py = center(p)
  if p[6] == 0 then
    disc(px, py, 0.47, 0)
    drawmode("xor") sheet(3) sspr(p[3] and CW + 2 or 0, 0, CW + 1, CH + 1, OX + p[1] * CW, OY + p[2] * CH) sheet(0) drawmode("ink")
  end
  if p[3] then
    local a, b = 0.3 * CW, 0.3 * CH
    line(px - a, py - b, px + a, py + b, 7) line(px - a, py + b, px + a, py - b, 7)
  elseif p[8] == 2 then
    disc(px, py, 0.3, 0)
    line(px - 5, py, px - 2, py + 3, 7) line(px - 2, py + 3, px + 5, py - 4, 7)
  end
end

function draw_next()
  local k = key(CX, CY)
  local z = BT[k] + HT[k]
  if NO[k] or STOCK == 0 or z >= ZMAX then
    for _, p in ipairs(P) do p[8] = 0 end
    return
  end
  NEXT[1] = {CX, CY, z, z + 1}
  shadow(NEXT[1], 0)
  clip(OX, OY, GW * CW + 1, GH * CH + 1)
  fillp(0x8421) polyfill(Q, 7) fillp()
  clip()
  for i, p in ipairs(P) do
    if (T + i) % 3 == 0 then p[8] = foresee(p, z) end
    if p[8] > 0 and p[3] == p[4] then next_plate(p) end
  end
  if z == 0 and not shaded(CX + 0.5, CY + 0.5, S) then
    local x, y = OX + CX * CW, OY + CY * CH
    sheet(1) sspr(x, y, CW + 1, CH + 1, x, y) sheet(0)
  end
end

local function ghost(b)
  local k = key(b[1], b[2])
  local n = b[3] - HT[k]
  if n < 1 then return end
  local x, y = OX + b[1] * CW, OY + b[2] * CH - (BT[k] + HT[k]) * CZ
  local c = T // 12 % 2 * 7
  rectfill(x, y, x + CW, y + CH, 0)
  for i = 0, 3 do rect(x + i, y + i, x + CW - i, y + CH - i, i > 0 and i < 3 and c or 7) end
  local a = x + CW // 2 - (n > 1 and 11 or 5)
  button_icon(BTN_A, a, y + CH // 2 - 4, 7)
  if n > 1 then print("x" .. n, a + 12, y + CH // 2 - 4, 7) end
end

function wanted(k)
  for _, b in ipairs(LEVELS[LV].sol) do if key(b[1], b[2]) == k then return b[3] end end
  return 0
end
function next_step()
  local L = LEVELS[LV]
  local missing, here = false, false
  for _, b in ipairs(HINT == 3 and L.sol or HINT == 2 and {ONE} or {}) do
    if HT[key(b[1], b[2])] < b[3] then missing = true here = here or b[1] == CX and b[2] == CY end
  end
  if missing then return STOCK == 0 and "back" or here and "put" or "move" end
  if HINT > 0 and U < L.sun[1] then return "left" elseif HINT > 0 and U > L.sun[2] then return "right" end
end
local STEPS = {
  back = "Ⓑ takes back a crossed block", move = "Move the frame to a cell with Ⓐ", put = "Ⓐ places the block here",
  left = "Hold Ⓨ: the sun between the posts", right = "Hold Ⓧ: the sun between the posts",
}

local function sun_x(u) return W / 2 - u / UMAX * (W / 2 - 24) end
function draw_guide(sx, sy)
  local L = LEVELS[LV]
  if HINT > 0 then
    local a, b = sun_x(L.sun[2]), sun_x(L.sun[1])
    local inside = U >= L.sun[1] and U <= L.sun[2]
    for _, x in ipairs({a - 10, b + 8}) do rectfill(x - 1, 2, x + 3, WY, 0) rectfill(x, 3, x + 2, WY, 7) end
    if not inside then
      local d = sx > b and -1 or 1
      local k = T // 6 % 3
      for i = 0, 2 do
        local x = sx + d * (18 + i * 7 + k * 2)
        line(x, sy - 4, x + d * 4, sy, 7) line(x + d * 4, sy, x, sy + 4, 7) line(x + d, sy - 4, x + d * 5, sy, 7) line(x + d * 5, sy, x + d, sy + 4, 7)
      end
    end
  end
  local step = next_step()
  if HINT == 2 then ghost(ONE)
  elseif HINT == 3 then for _, b in ipairs(L.sol) do ghost(b) end end
  if HINT == 3 or step == "back" then
    for i = 1, #S do
      local s = S[i]
      if s[5] == 2 and s[4] - s[3] > wanted(key(s[1], s[2])) then
        local x, y = OX + s[1] * CW, OY + s[2] * CH - s[4] * CZ
        for d = 0, 2 do line(x + 7 + d, y + 5, x + CW - 9 + d, y + CH - 5, 7) line(x + CW - 9 + d, y + 5, x + 7 + d, y + CH - 5, 7) end
      end
    end
  end
  if NOTET > 0 then slip(NOTE, W / 2, H - 4)
  elseif step then slip(HINT .. "/" .. steps(L) .. "  " .. STEPS[step], W / 2, H - 4)
  elseif HINT > 0 and HINT < steps(L) and HINTT > 90 then slip("SELECT: the next hint", W / 2, H - 4)
  elseif FULL > 150 and not TOOK then slip("Ⓑ takes a block back", W / 2, H - 4)
  elseif OFFER > 0 then slip("Stuck? SELECT shows a hint", W / 2, H - 4)
  elseif TIPS[L.id] and solved(LV) == 0 then TIPS[L.id]() end
end
-- Drawing. The still parts are painted once into sheet 1. Each frame copies them and draws over the copy.

WIN_END = 112
local seed = 1
local function R(n) seed = (seed * 1103515 + 12345) % 2147483 return seed % n end
local CAT = {sprite{
  "..............#....#....",
  "..............##..##....",
  "..............######....",
  ".............########...",
  "....########.#o##o###...",
  "..###################...",
  ".####################...",
  ".###################....",
  "####################....",
  "##.###############......",
  "##..##..##..##.###......",
}, sprite{
  "..............#....#....",
  "..............##..##....",
  "..............######....",
  ".............########...",
  "....########.########...",
  "..###################...",
  ".####################...",
  ".###################....",
  ".###################....",
  "...###############......",
  "....##..##..##.###......",
}}
local BIRD = {sprite{
  "........###..",
  ".......##o##.",
  ".......#####o",
  "....#######..",
  "..#########..",
  "####.#####...",
  "##....###....",
  "......#.#....",
  "......#.#....",
}, sprite{
  "##.......##..",
  ".###....###..",
  "..####.####..",
  "...########..",
  "#..#########o",
  "##########o..",
  "...#####.....",
  ".............",
  ".............",
}, sprite{
  ".............",
  ".............",
  ".........###.",
  "#...########o",
  "###########..",
  "..########...",
  ".#######.....",
  "####.........",
  "##...........",
}}
local LEAF = {sprite{"..##", ".###", "###.", "#..."}, sprite{"....", "####", ".##.", "...."}, sprite{"##..", "###.", ".###", "...#"}}

function make_stone()
  cls(0)
  seed = 5
  for k = 0, 5 do
    local x = k * (CW + 2)
    local old = k < 3
    fillp(old and 0x5A5A or 0x7D7D) rectfill(x, 0, x + CW, CZ, 7) fillp()
    line(x + 1, 1, x + CW - 1, 1, 0) line(x + 1, 1, x + 1, CZ - 1, 0)
    for i = 1, old and 5 or 3 do
      local a, b = x + 4 + R(CW - 9), 3 + R(max(1, CZ - 7))
      line(a, b, a + 3, b + 2, old and 0 or 7)
    end
    if old then
      local a = x + 6 + R(CW - 12)
      line(a, 0, a - 2, CZ // 2, 7) line(a - 2, CZ // 2, a + 1, CZ - 2, 7)
      line(a + 1, 0, a - 1, CZ // 2, 0)
    end
    rect(x, 0, x + CW, CZ, 7)
  end
  for k = 0, 2 do
    local x, y = k * (CW + 2), CZ + 2
    for i = 1, 7 do local a, b = x + 4 + R(CW - 8), y + 3 + R(CH - 6) line(a, b, a + R(3), b, 7) end
    line(x + 3, y + CH - 3, x + CW - 3, y + CH - 3, 7)
    line(x + CW - 3, y + 4, x + CW - 3, y + CH - 3, 7)
  end
  sheet(2, 6 * (CW + 2), CZ + CH + 4) grab(2, 0, 0, 0, 0, 6 * (CW + 2), CZ + CH + 4) sheet(0)
  cls(0)
end

local function tuft(x, y)
  line(x, y, x - 2, y - 3, 7) line(x, y, x, y - 4, 7) line(x, y, x + 2, y - 3, 7)
end
local function seam(x0, y0, x1, y1)
  local n = 4
  local px, py = x0, y0
  for i = 1, n do
    local x, y = x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n
    if i < n then if x0 == x1 then x += R(3) - 1 else y += R(3) - 1 end end
    if R(9) > 0 then line(px, py, x, y, 7) end
    px, py = x, y
  end
end
local function paint_back(y)
  for i = 0, 2 do
    local x = W * (0.12 + 0.36 * i) + R(20)
    local r = W * 0.17 + R(20)
    ovalfill(x - r, WY - 9 - R(4), x + r, WY + 20, 0)
    oval(x - r, WY - 9, x + r, WY + 20, 7)
  end
  for i = 0, 3 do
    local x = ({0.055, 0.1, 0.9, 0.95})[i + 1] * W
    local h = 14 + R(6)
    ovalfill(x - 4, WY - h, x + 4, WY + 6, 7)
  end
  rectfill(0, WY, W, y, 0)
  fillp(0x7FDF) rectfill(0, WY + 7, W, y, 7) fillp()
  line(0, WY, W, WY, 7) line(0, WY + 5, W, WY + 5, 7) line(0, WY + 6, W, WY + 6, 7)
  local x = -R(20)
  while x < W do x += 30 + R(16) line(x, WY, x, WY + 5, 7) end
  local row, ch = 0, 8
  for yy = WY + 6, y - 5, ch do
    x = -R(30)
    line(0, yy + ch, W, yy + ch, 7)
    while x < W do
      x += 18 + R(14)
      line(x, yy, x, yy + ch, 7)
      if R(4) == 0 then fillp(0x7D7D) rectfill(x + 1, yy + 1, x + 14, yy + ch - 1, 7) fillp() end
    end
  end
  for i = 0, 5 do
    local a = i % 2 == 0 and R(W // 6) or W - R(W // 6)
    for k = 1, 16 do local r = R(3) circfill(a + R(22) - 11, WY + 4 + R(1 + (k * 5) % max(4, y - WY - 6)), r // 2 + 1, 7) end
  end
end
local function paint_ground(y)
  rectfill(0, y, W, H, 0)
  fillp(0x7D7D) rectfill(0, y, W, y + 3, 7) fillp()
  for i = 1, W * (H - y) // 420 do
    local a, b = R(W), y + 8 + R(max(1, H - y - 8))
    if R(3) == 0 then tuft(a, b) elseif R(2) == 0 then line(a, b, a + 1, b, 7) else oval(a, b, a + 3, b + 2, 7) end
  end
end

function paint_court()
  cls(0)
  seed = LV * 977 + 13
  local x1, y1 = OX + GW * CW, OY + GH * CH
  paint_back(OY - 8) paint_ground(OY - 8)
  rectfill(OX - 8, OY - 8, x1 + 8, y1 + 15, 0)
  fillp(0x5A5A) rectfill(OX - 7, y1 + 7, x1 + 7, y1 + 14, 7) fillp()
  rect(OX - 7, OY - 7, x1 + 7, y1 + 14, 7) rect(OX - 7, OY - 7, x1 + 7, y1 + 7, 7)
  for x = OX - 7 + CW, x1, CW + CW // 2 do
    line(x, OY - 7, x, OY - 1, 7) line(x + 9, y1 + 1, x + 9, y1 + 14, 7)
  end
  for y = OY + CH, y1 - 4, CH + CH // 2 do line(OX - 7, y, OX - 1, y, 7) line(x1 + 1, y + 7, x1 + 7, y + 7, 7) end
  rect(OX - 1, OY - 1, x1 + 1, y1 + 1, 7)
  for y = 0, GH - 1 do for x = 0, GW - 1 do
    local px, py = OX + x * CW, OY + y * CH
    if x > 0 then seam(px, py, px, py + CH) end
    if y > 0 then seam(px, py, px + CW, py) end
    local plate = NO[key(x, y)] and LEVELS[LV][y + 1]:sub(x + 1, x + 1) ~= "#"
    if not plate then
      local k = R(9)
      if k == 0 then
        local a = px + 5 + R(CW - 10)
        line(a, py, a + 3, py + CH // 3, 7) line(a + 3, py + CH // 3, a - 2, py + CH * 2 // 3, 7)
        line(a + 3, py + CH // 3, a + 9, py + CH // 2, 7)
      elseif k == 1 then
        line(px + CW - 8, py, px + CW, py + 6, 7)
      elseif k < 5 then
        for i = 1, 4 do pset(px + 4 + R(CW - 8), py + 4 + R(CH - 7), 7) end
      end
    end
    if x > 0 and y > 0 and R(4) == 0 then tuft(px + R(5) - 2, py + 1) end
  end end
  for y = 0, GH - 1 do for x = 0, GW - 1 do
    if NO[key(x, y)] and LEVELS[LV][y + 1]:sub(x + 1, x + 1) == "#" then
      local x0, y0 = OX + x * CW, OY + y * CH
      rectfill(x0 + 1, y0 + 1, x0 + CW - 1, y0 + CH - 1, 0) rect(x0 + 2, y0 + 2, x0 + CW - 2, y0 + CH - 2, 7)
      for i = 1, CW * CH // 26 do
        local a, b = x0 + 4 + R(CW - 10), y0 + 4 + R(CH - 9)
        oval(a, b, a + 2 + R(2), b + 2, 7)
      end
    end
  end end
  for _, p in ipairs(P) do
    local px, py = center(p)
    disc(px, py, 0.47, 0)
  end
  sheet(1, W, H) grab(1, 0, 0, 0, 0, W, H) sheet(0)
  cls(0)
  for i = 0, 1 do
    local px, py = CW // 2 + i * (CW + 2), CH // 2
    if i == 1 then
      ring(px, py, 0.17)
      for k = 0, 11 do
        local a = k * TAU / 12
        line(px + cos(a) * 0.24 * CW, py + sin(a) * 0.24 * CH, px + cos(a) * 0.4 * CW, py + sin(a) * 0.4 * CH, 7)
      end
    else
      ring(px, py, 0.43) ring(px, py, 0.4) ring(px, py, 0.22)
      for k = 0, 11 do
        local a = k * TAU / 12
        line(px + cos(a) * 0.3 * CW, py + sin(a) * 0.3 * CH, px + cos(a) * 0.4 * CW, py + sin(a) * 0.4 * CH, 7)
      end
      line(px, py, px, py - 0.18 * CH, 7)
    end
  end
  sheet(3, 2 * (CW + 2), CH + 2) grab(3, 0, 0, 0, 0, 2 * (CW + 2), CH + 2) sheet(0)
  cls(0)
  CATX = nil
  for k = 0, GW - 2 do
    local x = (LV * 4 + k) % (GW - 1)
    local free = true
    for y = 0, 2 do if BT[key(x, y)] > 0 or BT[key(x + 1, y)] > 0 then free = false end end
    if free then CATX = OX + x * CW + 6 break end
  end
  BIRDX, BIRDT = (LV % 2 == 0) and OX - 26 or W - OX + 12, 0
end

local function draw_sun(high)
  local e = abs(U) / UMAX
  local sx, sy = W / 2 - U / UMAX * (W / 2 - 24), high or 15 + e * e * (WY - 14)
  clip(0, 0, W, WY)
  if e > 0.55 then
    for i = 0, floor((e - 0.55) * 14) do
      local y = WY - 3 - i * 3
      fillp(i % 2 == 0 and 0x3C3C or 0xC3C3) line(0, y, W, y, 7) fillp()
    end
  end
  circfill(sx, sy, 9, 0) circ(sx, sy, 7, 7) circ(sx, sy, 6, 7)
  for i = 0, 11 do
    local a = i * TAU / 12 + T * 0.004
    line(sx + cos(a) * 10, sy + sin(a) * 10, sx + cos(a) * 13, sy + sin(a) * 13, 7)
  end
  clip()
  return sx, sy
end

local function solid(s)
  local x, y = OX + s[1] * CW, OY + s[2] * CH
  if s[3] == 2 and s[5] == 1 then
    for i = 0, 1 do
      local a = x + i * (CW - 5)
      rectfill(a, y + CH - 2 * CZ, a + 5, y + CH, 0)
      fillp(0x5A5A) rectfill(a, y + CH - 2 * CZ, a + 5, y + CH, 7) fillp()
      rect(a, y + CH - 2 * CZ, a + 5, y + CH, 7)
    end
  end
  local top, bot = y - s[4] * CZ, y + CH - s[3] * CZ
  rectfill(x, top + CH, x + CW, bot, 0)
  sheet(2)
  for z = 0, s[4] - s[3] - 1 do
    sspr(((s[1] * 2 + s[2] + z) % 3 + (s[5] == 2 and 3 or 0)) * (CW + 2), 0, CW + 1, CZ + 1, x, bot - (z + 1) * CZ)
  end
  rectfill(x, top, x + CW, top + CH, 0)
  sspr((s[1] + s[2]) % 3 * (CW + 2), CZ + 2, CW + 1, CH + 1, x, top)
  sheet(0)
  clip(x, top, CW + 1, CH + 1)
  for i = 1, #s[6] do
    local o = s[6][i]
    local d = o[4] - s[4]
    if abs(s[1] - o[1]) < abs(U) * d + 1 then shadow(o, s[4]) polyfill(Q, 7) end
  end
  if s[5] == 2 then
    drawmode("xor") rect(x + 6, top + 5, x + CW - 6, top + CH - 6, 7) drawmode("ink")
  end
  clip()
  rect(x, top, x + CW, top + CH, 7)
end

local function label(t, x, y)
  rectfill(x - 2, y - 2, x + text_width(t) + 1, y + 9, 0) print(t, x, y, 7)
end

local function hour(i) return TAU / 2 * (0.94 - 0.88 * (i - 1) / (#LEVELS - 1)) end
function dial_u(i) return mid(-UMAX, cos(hour(i)) / max(0.2, sin(hour(i))) * 0.9, UMAX) end
local function dial_marks(cx, cy, rx, ry, pick)
  for i = 0, 40 do
    local a, b = i * TAU / 82, (i + 1) * TAU / 82
    for r = 0, 1 do line(cx + cos(a) * (rx - r * 3), cy + sin(a) * (ry - r * 2), cx + cos(b) * (rx - r * 3), cy + sin(b) * (ry - r * 2), 7) end
  end
  line(cx - rx, cy, cx + rx, cy, 7)
  for i = 1, #LEVELS do
    local a = hour(i)
    line(cx + cos(a) * rx * 0.3, cy + sin(a) * ry * 0.3, cx + cos(a) * rx, cy + sin(a) * ry, 7)
  end
  for i = 0, 20 do
    local a, b = i * TAU / 42, (i + 1) * TAU / 42
    line(cx + cos(a) * rx * 0.3, cy + sin(a) * ry * 0.3, cx + cos(b) * rx * 0.3, cy + sin(b) * ry * 0.3, 7)
  end
end
-- a: shadow direction. k: shadow length, 0 to 1. z: how far the gnomon stands out of the ground, 0 to 1.
local function gnomon(cx, cy, rx, ry, a, k, z)
  local h = ry * 0.62 * z
  if k > 0 then
    local x, y = cx + cos(a) * rx * k, cy + sin(a) * ry * k
    local nx, ny = -sin(a) * 7, cos(a) * 4
    polyfill({cx - nx, cy - ny, cx + nx, cy + ny, x + nx * 0.15, y + ny * 0.25, x - nx * 0.15, y - ny * 0.25}, 7)
  end
  rectfill(cx - 9, cy - 3, cx + 9, cy + 3, 0) rect(cx - 9, cy - 3, cx + 9, cy + 3, 7)
  if h > 2 then
    polyfill({cx - 7, cy, cx + 7, cy, cx, cy - h}, 0)
    fillp(0x5A5A) polyfill({cx, cy, cx + 7, cy, cx, cy - h}, 7) fillp()
    poly({cx - 7, cy, cx + 7, cy, cx, cy - h}, 7)
  end
end

local function win_dial(cx, cy, rx, ry, q)
  local a, b = (rx + 16) * q, (ry + 10) * q
  ovalfill(cx - a, cy - b * 0.2, cx + a, cy + b, 0) oval(cx - a, cy - b * 0.2, cx + a, cy + b, 7)
end

local DX, DY, DR, DV
function paint_title()
  cls(0)
  seed = 41
  local y = floor(H * 0.42)
  local wy = WY
  WY = floor(H * 0.27)
  paint_back(y) paint_ground(y)
  WY = wy
  DX, DY, DR, DV = W // 2, y + floor(H * 0.09), floor(min(W * 0.43, H * 0.72)), floor(H * 0.38)
  local a, b = DR + 18, DV + 8
  ovalfill(DX - a, DY - b * 0.22 + 9, DX + a, DY + b + 9, 0)
  fillp(0x5A5A) ovalfill(DX - a, DY - b * 0.22 + 9, DX + a, DY + b + 9, 7) fillp()
  oval(DX - a, DY - b * 0.22 + 9, DX + a, DY + b + 9, 7)
  ovalfill(DX - a, DY - b * 0.22, DX + a, DY + b, 0) oval(DX - a, DY - b * 0.22, DX + a, DY + b, 7)
  oval(DX - a + 4, DY - b * 0.22 + 2, DX + a - 4, DY + b - 3, 7)
  dial_marks(DX, DY, DR - 26, DV - 20)
  sheet(1, W, H) grab(1, 0, 0, 0, 0, W, H) sheet(0)
end
local function draw_title()
  sheet(1) sspr(0, 0, W, H, 0, 0) sheet(0)
  local wy = WY
  WY = floor(H * 0.27) draw_sun(WY - 13 + (U / UMAX) ^ 2 * 9) WY = wy
  font(2)
  local tw = text_width("GNOMON") * 3
  text_outline("GNOMON", (W - tw) // 2, max(2, floor(H * 0.03)), 7, 3, H < 200 and 2 or 3)
  font(0)
  local a = hour(PICK)
  local t = (dial_u(PICK) - U) * 0.22
  gnomon(DX, DY, DR - 32, DV - 24, a + t, 0.98, 1)
  local open = last_open()
  for i = 1, #LEVELS do
    local x, y = DX + cos(hour(i)) * (DR - 8), DY + sin(hour(i)) * (DV - 8)
    if i > open then rectfill(x - 1, y - 1, x + 1, y + 1, 7)
    else
      local n = tostring(i)
      local w = text_width(n)
      if i == PICK then rectfill(x - w / 2 - 4, y - 7, x + w / 2 + 3, y + 6, 7) print(n, x, y - 4, 0, "center")
      else print(n, x, y - 4, 7, "center") end
      if solved(i) > 0 then
        local q, r = DX + cos(hour(i)) * (DR - 26), DY + sin(hour(i)) * (DV - 20)
        circfill(q, r, 3, 7)
        if solved(i) == 2 then circfill(q, r, 2, 0) end
      end
    end
  end
  local all = true
  for i = 1, #LEVELS do all = all and solved(i) > 0 end
  if (T // 20) % 3 > 0 then
    local n = all and "The day is full  Ⓐ" or "◄► level   Ⓐ start"
    label(n, (W - text_width(n)) // 2, H - 12)
  end
end

local function draw_win()
  local k = max(0, 1 - max(0, WON - 16) / 20)
  if k > 0 then
    clip(OX, OY, GW * CW + 1, GH * CH + 1)
    for i = 1, #S do if S[i][3] == 0 or k == 1 then shadow(S[i], 0, k) polyfill(Q, 7) end end
    clip()
  end
end
local function draw_life(sx)
  if CATX then
    local b = (T // 6) % 40
    spr(CAT[(T // 26) % 3 == 0 and 2 or 1], CATX, WY - 10)
    if b < 1 then rectfill(CATX + 13, WY - 6, CATX + 20, WY - 6, 7) end
  end
  if BIRDT == 0 then
    spr(BIRD[1], BIRDX, OY + CH * 3 + ((T // 9) % 11 == 0 and 1 or 0))
    if abs(UV) > 0.05 then BIRDT = 1 end
  else
    BIRDT += 1
    local d = BIRDX < W / 2 and -1 or 1
    if BIRDT < 40 then spr(BIRD[2 + (T // 3) % 2], BIRDX + d * BIRDT * 1.5, OY + CH * 3 - BIRDT * 4) end
    if BIRDT > 420 then BIRDT = 0 end
  end
  local t = T % 700
  if t < 150 then
    local x = (T // 700 + LV) % 2 == 0 and OX // 2 or W - OX // 2
    spr(LEAF[1 + (t // 10) % 3], x + sin(t * 0.09) * 9, OY - 6 + t * (H - OY) / 150)
  end
end

local function plate(p)
  local px, py = center(p)
  if p[3] then
    if p[4] then disc(px, py, 0.17, 7)
    else
      disc(px, py, 0.47, 7) disc(px, py, 0.43, 0)
      drawmode("xor") sheet(3) sspr(CW + 2, 0, CW + 1, CH + 1, OX + p[1] * CW, OY + p[2] * CH) sheet(0) drawmode("ink")
      local a, b = 0.3 * CW, 0.3 * CH
      for d = -1, 1 do line(px - a + d, py - b, px + a + d, py + b, 7) line(px - a + d, py + b, px + a + d, py - b, 7) end
    end
  elseif p[4] then
    local r = 0.38 + p[5] * 0.006
    disc(px, py, r + 0.05, 7) disc(px, py, r, 0)
    for d = -1, 1 do line(px - 6, py + d, px - 2, py + 4 + d, 7) line(px - 2, py + 4 + d, px + 6, py - 4 + d, 7) end
  elseif p[6] > 0 and p[8] < 2 then
    disc(px, py, 0.22, 0) clip(px, 0, CW, H) disc(px, py, 0.22, 7) clip() ring(px, py, 0.22)
  end
end

function _draw()
  if FADE == 16 then rectfill(0, 0, W - 1, H - 1, 7) return end
  if TITLE then draw_title()
  else
    sheet(1) sspr(0, 0, W, H, 0, 0) sheet(0)
    if WON == 56 then
      local cx, cy, rx, ry = OX + GW * CW // 2, OY + CH, floor(CW * 3.7), floor(CH * 4.2)
      clip(OX, 0, GW * CW + 1, H)
      win_dial(cx, cy, rx, ry, 1) dial_marks(cx, cy, rx, ry)
      clip()
      grab(1, 0, 0, 0, 0, W, H)
    end
    local down = WON > 34 and min(1, (WON - 34) / 14) or 0
    if WON > 0 then draw_win()
    else
      clip(OX, OY, GW * CW + 1, GH * CH + 1)
      for i = 1, #S do
        local s = S[i]
        shadow(s, 0) polyfill(Q, 7)
        if s[3] == 2 and s[5] == 1 then
          local x, y = OX + s[1] * CW + 2, OY + s[2] * CH + CH
          for k = 0, 1 do for d = 0, 1 do line(x + d + k * (CW - 5), y, x + d + k * (CW - 5) + 2 * U * CW, y + 2 * CH, 7) end end
        end
      end
      clip()
    end
    local plates = WON < 56 and P or {}
    drawmode("xor") sheet(3)
    for _, p in ipairs(plates) do
      if p[3] == p[4] then sspr(p[3] and CW + 2 or 0, 0, CW + 1, CH + 1, OX + p[1] * CW, OY + p[2] * CH) end
    end
    sheet(0) drawmode("ink")
    if WON == 0 then draw_next() end
    for _, p in ipairs(plates) do plate(p) end
    local sx, sy = draw_sun()
    draw_life()
    if down == 0 then for i = 1, #S do solid(S[i]) end
    elseif down < 1 then
      for i = 1, #S do
        local s = S[i]
        local x, y = OX + s[1] * CW, OY + s[2] * CH + CH
        clip(x, 0, CW + 1, y + 1)
        local z = s[4] s[4] = z * (1 - down)
        if s[3] == 0 then
          local top = y - CH - s[4] * CZ
          rectfill(x, top, x + CW, y, 0) fillp(s[5] == 1 and 0x5A5A or 0x7D7D) rectfill(x, top + CH, x + CW, y, 7) fillp()
          rect(x, top, x + CW, top + CH, 7) rect(x, top + CH, x + CW, y, 7)
        end
        s[4] = z
        clip()
      end
    end
    if WON < 34 then
      drawmode("xor")
      for _, h in ipairs(BEHIND) do
        local p, s = h[1], h[2]
        local px, py = center(p)
        clip(OX + s[1] * CW + 1, OY + s[2] * CH - s[4] * CZ + 1, CW - 1, (s[4] - s[3]) * CZ + CH - 1)
        ring(px, py, 0.36) if p[4] then disc(px, py, 0.13, 7) end
        clip()
      end
      drawmode("ink")
    end
    if WON > 44 then
      local z = min(1, (WON - 44) / 12)
      local cx, cy, rx, ry = OX + GW * CW // 2, OY + CH, floor(CW * 3.7), floor(CH * 4.2)
      clip(OX, 0, GW * CW + 1, H)
      local q = z * z * (3 - 2 * z)
      if z < 1 then win_dial(cx, cy, rx, ry, q)
      else
        local t = min(1, (WON - 56) / 24)
        t = t * t * (3 - 2 * t)
        local from = U < 0 and TAU / 2 * 0.95 or TAU / 2 * 0.05
        local a = from + (hour(LV) - from) * t
        gnomon(cx, cy, rx - 5, ry - 4, a, min(1, (WON - 56) / 8) * 0.95, 1)
        for i = 1, #LEVELS do
          local x, y = cx + cos(hour(i)) * (rx + 7), cy + sin(hour(i)) * (ry + 4)
          if i == LV and t > 0.97 then
            circfill(x, y, 5 + max(0, 90 - WON) // 4, 7) circfill(x, y, 2, 0)
          elseif i == LV or solved(i) == 0 then rectfill(x, y, x + 1, y + 1, 7)
          else circfill(x, y, 3, 7) if solved(i) == 2 then circfill(x, y, 2, 0) end end
        end
      end
      clip()
    end
    if WON > 60 then slip("Level " .. LV .. " solved", W / 2, H - 4) end
    if WON == 0 then
      if LEVELS[LV].n > 0 then
      local z = BT[key(CX, CY)] + HT[key(CX, CY)]
      local x, y = OX + CX * CW, OY + CY * CH - z * CZ
      drawmode("xor")
      local k = (T // 8) % 2
      for d = 0, 1 do rect(x - 1 - k - d, y - 1 - k - d, x + CW + 1 + k + d, y + CH + 1 + k + d, 7) end
      drawmode("ink")
      if NO[key(CX, CY)] then
        local a, b = x + CW // 2, y + CH // 2
        circfill(a, b, 7, 0) circ(a, b, 7, 7)
        for d = 0, 1 do line(a - 3 + d, b - 3, a + 3 + d, b + 3, 7) line(a + 3 + d, b - 3, a - 3 + d, b + 3, 7) end
      end
      end
      sheet(2)
      for i = 1, STOCK do
        local yy = H - 18 - (i - 1) * 18
        rectfill(5, yy - 2, 22, yy + 14, 0) rect(6, yy - 1, 21, yy + 4, 7)
        fillp(0x7D7D) rectfill(6, yy + 4, 21, yy + 13, 7) fillp() rect(6, yy + 4, 21, yy + 13, 7)
      end
      sheet(0)
      if LV < 6 and HINT == 0 and LEVELS[LV].id ~= 16 and TURNED < 40 and solved(LV) == 0 then label("Ⓨ◄", sx - 38, sy - 4) label("►Ⓧ", sx + 20, sy - 4) end
      draw_guide(sx, sy)
    end
  end
  local f = WON > WIN_END - 16 and (WON - WIN_END + 16) / 16 or FADE / 16
  if f > 0 then dither(min(1, f)) rectfill(0, 0, W - 1, H - 1, 7) dither() end
end
