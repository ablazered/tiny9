-- With "crank": "xy" in games.json, X turns the crank clockwise and Y counterclockwise.
local E = require("pd_engine")
local playdate = require("pd_core")
local assets = require("pd_assets")
local BIT = { left = 1, right = 2, up = 4, down = 8, a = 16, b = 32 }
local IDX = { [1] = 0, [2] = 1, [4] = 2, [8] = 3, [16] = 4, [32] = 5 }
local NAMES = { "left", "right", "up", "down", "a", "b" }
local cur, pressed, released = 0, 0, 0
local function mask(b) return type(b) == "string" and BIT[string.lower(b)] or b end

function playdate.buttonIsPressed(b) return (cur & mask(b)) ~= 0 end
function playdate.buttonJustPressed(b) return (pressed & mask(b)) ~= 0 end
function playdate.buttonJustReleased(b) return (released & mask(b)) ~= 0 end
function playdate.getButtonState() return cur, pressed, released end

local handlers = {}
playdate.inputHandlers = {
  push = function(h) handlers[#handlers + 1] = h end,
  pop = function() table.remove(handlers) end,
  replace = function(h) handlers[#handlers] = h end,
}
local mapped = assets.config.crank == "xy"
local pos, change, held = 0, 0, 0
local HOLD_FRAMES = 30
local held_a, held_b = 0, 0
local docked = not mapped
function playdate.isCrankDocked() return docked end
function playdate.getCrankPosition() return pos end
function playdate.getCrankChange() return change, change end
function playdate.setCrankSoundsDisabled() return true end
function playdate.getCrankTicks(n)
  local a = (pos - change) % 360
  local b = a + change
  local unit = 360 / n
  local ta, tb = E.floor(a / unit), E.floor(b / unit)
  return tb - ta
end

function playdate.input_update()
  local c = 0
  local new = 0
  for m, idx in pairs(IDX) do if E.btn(idx) then new = new | m end end
  pressed, released = new & ~cur, cur & ~new
  cur = new
  change = 0
  if mapped then
    local dir = (E.btn(6) and 1 or 0) - (E.btn(7) and 1 or 0)
    if dir ~= 0 then held = held + 1 else held = 0 end
    change = dir * (held > 30 and 12 or 6)
    pos = (pos + change) % 360
    if change ~= 0 and (handlers[#handlers] or playdate).cranked then (handlers[#handlers] or playdate).cranked(change, change) end
  end
  local cb
  local tgt = handlers[#handlers] or playdate
  for i = 1, 6 do
    local m = BIT[NAMES[i]]
    local nm = NAMES[i]
    local up = (nm == "a" and "A" or nm == "b" and "B" or nm)
    if (pressed & m) ~= 0 then cb = tgt[up .. "ButtonDown"]; if cb then cb() end end
    if (released & m) ~= 0 then cb = tgt[up .. "ButtonUp"]; if cb then cb() end end
  end
  held_a = (cur & 16) ~= 0 and held_a + 1 or 0
  held_b = (cur & 32) ~= 0 and held_b + 1 or 0
  if held_a == HOLD_FRAMES and tgt.AButtonHeld then tgt.AButtonHeld() end
  if held_b == HOLD_FRAMES and tgt.BButtonHeld then tgt.BButtonHeld() end
end
return playdate
