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
