-- name: Liero
-- id: liero
-- Liero (Joosa Riekkinen, 1998, DOS): a recreation for the engine. Rules and numbers from OpenLiero
-- (BSD-2 code, WTFPL data); see README.md. The game logic runs at 70 ticks per second like the original: every 30 fps
-- frame runs 2, 2, 3 ticks (7 ticks per 3 frames), so every OpenLiero speed, gravity and delay is used unchanged.
-- Positions and velocities are 16.16 fixed point integers (32 bit); divisions truncate toward zero like C (td).
-- how: Forty weapons, four game modes
--   Dig through the level
--   start + left/right: change weapon
--   start + B: throw rope
-- controls: left/right=walk up/down=aim A=fire B=jump select=dig start=next weapon
-- screen: min 384x168
local LW, LH, NW = 504, 350, 16                        -- NW is the number of 32-bit words per level row. The last 8 bits of a row are unused. The level size 504x350 is from OpenLiero Level.
local SW, SH = width(), height()
local VW, VH = SW, SH - 26
local LEFT, RIGHT, UP, DOWN, A, B, START, SELECT = BTN_LEFT, BTN_RIGHT, BTN_UP, BTN_DOWN, BTN_A, BTN_B, BTN_START, BTN_SELECT
local FR = 65536
local TICKS = { 2, 2, 3 }                              -- Ticks per frame: 7 per 3 frames, which is 70 Hz at 30 fps.
local K = {                                            -- The constants are from OpenLiero TC/openliero/tc.cfg [constants].
  NRInitialLength = 4000, NRAttachLength = 450, NRMinLength = 170, NRMaxLength = 4000,
  MinBounce = 53248, WormGravity = 1500, WalkVel = 3000, MaxVel = 29184, JumpForce = 56064,
  MaxAimVel = 70000, AimAcc = 4000, NinjaropeGravity = 1000, WormFricMult = 89, WormFricDiv = 100,
  AimFricMult = 83, AimFricDiv = 100, NRThrowVel = 2, NRForceShl = 2, NRForceDiv = 3, NRForceLenShl = 4,
  AimMaxRight = 116, AimMinRight = 64, AimMaxLeft = 12, AimMinLeft = 64, NRPullVel = 24, NRReleaseVel = 24,
  HEALTH = 100, LIVES = 15, DEAD_TICKS = 150,
}
local RD, RL, RU, RR = 1, 2, 3, 4                      -- The reaction directions are OpenLiero's RFDown, RFLeft, RFUp, RFRight.

local function itof(i) return i * FR end
local function ftoi(f) return f // FR end
local function td(a, b) if a < 0 then return -((-a) // b) end return a // b end
local function clamp(v, lo, hi) return v < lo and lo or (v > hi and hi or v) end
local function iabs(v) return v < 0 and -v or v end

-- 128 directions: 0 = down, 32 = left, 64 = up, 96 = right. DX = -sin and DY = cos in 16.16 fixed point, made with OpenLiero's integer Taylor routine (math.cpp precomputeTables).
local DX, DY = {}, {}

local function vlen(x, y) return math.floor(math.sqrt(x * x + y * y)) end

local Wm, Rp, Ai, Rn, Hud = {}, {}, {}, {}, {}
local Gm = { worms = {}, wo = {}, no = {}, so = {}, state = "title", tick_n = 0, frame = 0, shake = 0 }
local Snd = { on = true }
