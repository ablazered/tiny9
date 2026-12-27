-- Timer time advances by a fixed 1000/30 ms per update.
local E = require("pd_engine")
local playdate = require("pd_core")
require("pd_anim")
local timer = {}
playdate.timer = timer
local Timer = {}
Timer.__index = Timer
local live, last = {}, 0
local ef = playdate.easingFunctions
local function now() return playdate.getCurrentTimeMilliseconds() end
function timer.new(duration, a, ...)
  local t = setmetatable({ duration = duration, delay = 0, repeats = false, reverses = false, paused = false, discardOnCompletion = true,
    easingFunction = ef.linear, currentTime = 0, active = true }, Timer)
  if type(a) == "function" then
    t.timerEndedCallback = a
    if select("#", ...) > 0 then t.timerEndedArgs = table.pack(...) end
  elseif type(a) == "number" then
    local b, c = ...
    t.startValue, t.endValue, t.easingFunction = a, b, c or ef.linear
  end
  t.value = t.startValue or 0
  t.t0 = now()
  t.last = t.t0
  live[#live + 1] = t
  return t
end
function Timer:pause() self.paused = true end
function Timer:start() self.paused = false; self.last = now() end
function Timer:reset() self.currentTime = 0; self.value = self.startValue or 0; self.last = now() end
function Timer:remove() self.active = false; self.removed = true end
function timer.performAfterDelay(delay, cb, ...) return timer.new(delay, cb, ...) end
local function ended(t)
  local cb = t.timerEndedCallback
  if not cb then return end
  local args = t.timerEndedArgs
  if args then cb(table.unpack(args, 1, args.n)) else cb(t) end
end
function timer.keyRepeatTimerWithDelay(delay, period, cb, ...)
  local args = table.pack(...)
  local first = true
  local t = timer.new(delay)
  t.discardOnCompletion = false
  t.timerEndedCallback = function(tm)
    if first then first = false; tm.duration, tm.repeats, tm.paused, tm.currentTime = period, true, false, 0 end
    cb(table.unpack(args, 1, args.n))
  end
  cb(table.unpack(args, 1, args.n))
  return t
end
function timer.keyRepeatTimer(cb, ...) return timer.keyRepeatTimerWithDelay(300, 100, cb, ...) end
function timer.allTimers() local r = {}; for _, t in ipairs(live) do if t.active then r[#r + 1] = t end end return r end
function timer.clearAllTimers() for _, t in ipairs(live) do t.active = false end; live = {} end
function timer.updateTimers()
  local n = now()
  local dt = n - last
  last = n
  local list = live
  live = {}
  for _, t in ipairs(list) do
    if t.active then
      live[#live + 1] = t
      if not t.paused then
        local step = n - t.last
        t.last = n
        if t.delay > 0 then t.delay = t.delay - step; step = 0 end
        t.currentTime = t.currentTime + step
        local ct = t.currentTime
        if ct > t.duration then ct = t.duration end
        if t.endValue ~= nil then
          local p = t.reverses and t.reversed and t.duration - ct or ct
          t.value = t.easingFunction(p, t.startValue, t.endValue - t.startValue, t.duration)
        end
        if t.updateCallback then t.updateCallback(t) end
        if t.currentTime >= t.duration then
          if t.repeats then
            if t.reverses then t.reversed = not t.reversed end
            t.currentTime = t.currentTime - t.duration
            ended(t)
          else
            t.currentTime = t.duration
            if t.endValue ~= nil then t.value = t.endValue end
            t.paused = true
            if t.discardOnCompletion then t.active = false end
            ended(t)
          end
        end
      end
    end
  end
end
Timer.__index = function(t, k)
  if k == "timeLeft" then return t.duration - t.currentTime end
  return Timer[k]
end

local ft = {}
playdate.frameTimer = ft
local FT = {}
FT.__index = FT
local flive = {}
function ft.new(duration, a, b, c)
  local t = setmetatable({ duration = duration, frame = 0, repeats = false, paused = false, discardOnCompletion = true,
    easingFunction = ef.linear, active = true, delay = 0 }, FT)
  if type(a) == "function" then t.timerEndedCallback = a elseif type(a) == "number" then t.startValue, t.endValue, t.easingFunction = a, b, c or ef.linear end
  t.value = t.startValue or 0
  flive[#flive + 1] = t
  return t
end
function FT:pause() self.paused = true end
function FT:start() self.paused = false end
function FT:reset() self.frame = 0 end
function FT:remove() self.active = false end
function ft.allTimers() return flive end
function ft.updateTimers()
  local list = flive
  flive = {}
  for _, t in ipairs(list) do
    if t.active then
      flive[#flive + 1] = t
      if not t.paused then
        if t.delay > 0 then t.delay = t.delay - 1 else
          t.frame = t.frame + 1
          if t.endValue then t.value = t.easingFunction(math.min(t.frame, t.duration), t.startValue, t.endValue - t.startValue, t.duration) end
          if t.updateCallback then t.updateCallback(t) end
          if t.frame >= t.duration then
            if t.repeats then t.frame = 0 else t.paused = true; if t.discardOnCompletion then t.active = false end end
            if t.timerEndedCallback then t.timerEndedCallback(t) end
          end
        end
      end
    end
  end
end
return timer
