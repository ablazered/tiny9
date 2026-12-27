local E = require("pd_engine")
local playdate = require("pd_core")
local gfx = playdate.graphics
local sin, cos, sqrt, pi, abs, asin = math.sin, math.cos, math.sqrt, math.pi, math.abs, math.asin
local ef = {}
playdate.easingFunctions = ef
function ef.linear(t, b, c, d) return c * t / d + b end
local function make(name, f_in)
  ef["in" .. name] = function(t, b, c, d, ...) return c * f_in(t / d, ...) + b end
  ef["out" .. name] = function(t, b, c, d, ...) return c * (1 - f_in(1 - t / d, ...)) + b end
  ef["inOut" .. name] = function(t, b, c, d, ...)
    local u = t / d * 2
    if u < 1 then return c / 2 * f_in(u, ...) + b end
    return c / 2 * (2 - f_in(2 - u, ...)) + b
  end
  ef["outIn" .. name] = function(t, b, c, d, ...)
    local u = t / d * 2
    if u < 1 then return c / 2 * (1 - f_in(1 - u, ...)) + b end
    return c / 2 * (1 + f_in(u - 1, ...)) + b
  end
end
make("Quad", function(u) return u * u end)
make("Cubic", function(u) return u * u * u end)
make("Quart", function(u) return u ^ 4 end)
make("Quint", function(u) return u ^ 5 end)
make("Sine", function(u) return 1 - cos(u * pi / 2) end)
make("Expo", function(u) return u == 0 and 0 or 2 ^ (10 * (u - 1)) end)
make("Circ", function(u) return 1 - sqrt(1 - u * u) end)
make("Back", function(u, s) s = s or 1.70158; return u * u * ((s + 1) * u - s) end)
make("Bounce", function(u)
  u = 1 - u
  local v
  if u < 1 / 2.75 then v = 7.5625 * u * u
  elseif u < 2 / 2.75 then u = u - 1.5 / 2.75; v = 7.5625 * u * u + 0.75
  elseif u < 2.5 / 2.75 then u = u - 2.25 / 2.75; v = 7.5625 * u * u + 0.9375
  else u = u - 2.625 / 2.75; v = 7.5625 * u * u + 0.984375 end
  return 1 - v
end)
make("Elastic", function(u, a, p)
  if u == 0 then return 0 elseif u >= 1 then return 1 end
  p = p or 0.3
  local s = p / 4
  return -(2 ^ (10 * (u - 1)) * sin((u - 1 - s) * 2 * pi / p))
end)

local animator = {}
local Animator = {}
Animator.__index = Animator
gfx.animator = animator
local function lerp(a, b, t)
  if type(a) == "number" then return a + (b - a) * t end
  return a:lerp(b, t)
end
function animator.new(duration, startValue, endValue, easing, startTimeOffset)
  local a = setmetatable({ duration = duration, s = startValue, e = endValue, easing = easing or ef.linear,
    offset = startTimeOffset or 0, repeatCount = 0, reverses = false, t0 = playdate.getCurrentTimeMilliseconds(), delay = 0 }, Animator)
  a.easingFunction = a.easing
  return a
end
function Animator:elapsed()
  if self.paused_at then return self.paused_at end
  return playdate.getCurrentTimeMilliseconds() - self.t0 + self.offset - self.delay
end
function Animator:valueAtTime(ms)
  local d = self.duration
  if ms < 0 then ms = 0 end
  local cycles = ms / d
  local loop = E.floor(cycles)
  local n = self.repeatCount
  if n >= 0 and loop > n then ms, loop = d, n; cycles = n + 1 end
  local p = ms - loop * d
  if n >= 0 and loop >= n and cycles > n then p = d end
  if self.reverses and loop % 2 == 1 then p = d - p end
  local b, c = 0, 1
  local t = self.easing(p, 0, 1, d)
  return lerp(self.s, self.e, t)
end
function Animator:currentValue() return self:valueAtTime(self:elapsed()) end
function Animator:progress() return math.min(1, math.max(0, self:elapsed() / self.duration)) end
function Animator:ended()
  if self.repeatCount < 0 then return false end
  return self:elapsed() >= self.duration * (self.repeatCount + 1)
end
function Animator:reset(d) if d then self.duration = d end; self.t0 = playdate.getCurrentTimeMilliseconds(); self.offset = 0 end
function Animator:setPaused(p) self.paused_at = p and self:elapsed() or nil end
function Animator:setRepeatCount(n) self.repeatCount = n end
function Animator:setReverses(r) self.reverses = r end
function Animator:setEasingFunction(f) self.easing = f; self.easingFunction = f end
function Animator:getEasingFunction() return self.easing end
animator.__index = animator

local anim = {}
gfx.animation = { loop = {} }
local Loop = {}
Loop.__index = Loop
function gfx.animation.loop.new(delay, imageTable, shouldLoop)
  local l = setmetatable({ delay = delay or 100, imageTable = imageTable, loop = shouldLoop and true or false, paused = false, startFrame = 1,
    frame = 1, t0 = playdate.getCurrentTimeMilliseconds() }, Loop)
  l.endFrame = imageTable and imageTable:getLength() or 1
  return l
end
function Loop:setImageTable(t) self.imageTable = t; self.endFrame = t:getLength() end
function Loop:isValid() return self.loop or self.frame < self.endFrame end
function Loop:image()
  if not self.paused and self.imageTable then
    local n = self.endFrame - self.startFrame + 1
    local f = E.floor((playdate.getCurrentTimeMilliseconds() - self.t0) / self.delay)
    if self.loop then self.frame = self.startFrame + f % n else self.frame = math.min(self.endFrame, self.startFrame + f) end
  end
  return self.imageTable:getImage(self.frame)
end
function Loop:draw(x, y, flip) local i = self:image(); if i then i:draw(x, y, flip) end end
return anim
