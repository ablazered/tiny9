-- name: @NAME@
-- id: @ID@
-- how: Ⓐ hold: dive into the snow
--   release: fly, the wings glide
--   ▲ land on a downslope: faster
--   ★ 3 in a row: a tailwind
--   ◐ each village: more daylight
--   sunset: the ride ends
-- controls: a=dive b=dive left/right=lid up/down=wear
-- screen: 400x240
-- made-with: Tiny9 Lua

-- A crow rides a mayonnaise lid down endless generated snowy hills until sunset. BOT = 1..4 lets a bot of that accuracy
-- play; SEED is the seed of the first ride.
BOT, SEED, FAST = nil, 7, nil
GAME_NAME, GAME_ID = "@NAME@", "@ID@"

local TAU = 2 * math.pi
local CROW_LEN = 44

-- The mountain outlines are traced from photos (ranges.lua).
local PLANES = {
  FAR = {f = 0.12, dy = 25, top = -560, range = 560, per = 3800, ph = 1527},
  MID = {f = 0.30, dy = 23, top = -340, range = 340, per = 2000, ph = -281},
  HILL = {f = 0.60, dy = 6, top = -190, range = 190, per = 1600},
}
local BAYER = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5}
local function tone(n)
  local p = 0
  for i = 0, 15 do if BAYER[i + 1] >= n then p |= 0x8000 >> i end end
  return p
end
local T_FAR, T_MID, T_HILL = tone(3), tone(6), tone(9)

local s, camx, camy = 0.45, 0, 0
