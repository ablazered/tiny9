-- playdate.geometry without affine transforms.
local playdate = require("pd_core")
local geo = playdate.geometry
local sqrt, floor = math.sqrt, math.floor
local function class(name)
  local c = { className = name }
  c.__index = c
  return c
end
local point, vec, size, rect, seg, poly = class("point"), class("vector2D"), class("size"), class("rect"), class("lineSegment"), class("polygon")
geo.point, geo.vector2D, geo.size, geo.rect, geo.lineSegment, geo.polygon = point, vec, size, rect, seg, poly

for _, c in ipairs { point, vec } do
  c.new = function(x, y) return setmetatable({ x = x or 0, y = y or 0 }, c) end
  c.unpack = function(self) return self.x, self.y end
  c.copy = function(self) return setmetatable({ x = self.x, y = self.y }, getmetatable(self)) end
  c.__eq = function(a, b) return a.x == b.x and a.y == b.y end
  c.__tostring = function(s) return "(" .. s.x .. ", " .. s.y .. ")" end
  c.offset = function(self, dx, dy) self.x = self.x + dx; self.y = self.y + dy end
  c.offsetBy = function(self, dx, dy) return setmetatable({ x = self.x + dx, y = self.y + dy }, getmetatable(self)) end
  c.lerp = function(a, b, t) return setmetatable({ x = a.x + (b.x - a.x) * t, y = a.y + (b.y - a.y) * t }, getmetatable(a)) end
end
function point:distanceToPoint(p) local dx, dy = p.x - self.x, p.y - self.y; return sqrt(dx * dx + dy * dy) end
function point:squaredDistanceToPoint(p) local dx, dy = p.x - self.x, p.y - self.y; return dx * dx + dy * dy end
point.__add = function(p, v) return point.new(p.x + v.x, p.y + v.y) end
point.__sub = function(a, b) return vec.new(a.x - b.x, a.y - b.y) end
point.__mul = function(p, t) return point.new(p.x * t, p.y * t) end
point.__concat = function(a, b) return seg.new(a.x, a.y, b.x, b.y) end

vec.__add = function(a, b) return vec.new(a.x + b.x, a.y + b.y) end
vec.__sub = function(a, b) return vec.new(a.x - b.x, a.y - b.y) end
vec.__mul = function(a, b) if type(a) == "number" then return vec.new(a * b.x, a * b.y) end if type(b) == "number" then return vec.new(a.x * b, a.y * b) end return a.x * b.x + a.y * b.y end
vec.__div = function(a, s) return vec.new(a.x / s, a.y / s) end
vec.__unm = function(a) return vec.new(-a.x, -a.y) end
function vec:dotProduct(v) return self.x * v.x + self.y * v.y end
function vec:crossProduct(v) return self.x * v.y - self.y * v.x end
function vec:magnitude() return sqrt(self.x * self.x + self.y * self.y) end
function vec:magnitudeSquared() return self.x * self.x + self.y * self.y end
function vec:scale(s) self.x = self.x * s; self.y = self.y * s end
function vec:scaledBy(s) return vec.new(self.x * s, self.y * s) end
function vec:normalize() local m = self:magnitude(); if m > 0 then self.x = self.x / m; self.y = self.y / m end end
function vec:normalized() local m = self:magnitude(); if m == 0 then return vec.new(0, 0) end return vec.new(self.x / m, self.y / m) end
function vec:addVector(v) self.x = self.x + v.x; self.y = self.y + v.y end
function vec:angleBetween(v) return math.deg(math.atan(v.y, v.x) - math.atan(self.y, self.x)) end
function vec:projectedAlong(v) local m = v:magnitudeSquared(); local d = self:dotProduct(v) / m; return vec.new(v.x * d, v.y * d) end
function vec:rightNormal() return vec.new(-self.y, self.x) end
function vec:leftNormal() return vec.new(self.y, -self.x) end
function vec.newPolar(len, angle) local a = math.rad(angle); return vec.new(len * math.sin(a), -len * math.cos(a)) end

function size.new(w, h) return setmetatable({ width = w or 0, height = h or 0 }, size) end
function size:unpack() return self.width, self.height end
function size:copy() return size.new(self.width, self.height) end
size.__eq = function(a, b) return a.width == b.width and a.height == b.height end

function rect.new(x, y, w, h) return setmetatable({ x = x, y = y, width = w, height = h, w = w, h = h }, rect) end
function rect.fromText(s) local x, y, w, h = string.match(s, "([%-%d%.]+)%D+([%-%d%.]+)%D+([%-%d%.]+)%D+([%-%d%.]+)"); return rect.new(x + 0, y + 0, w + 0, h + 0) end
function rect:unpack() return self.x, self.y, self.width, self.height end
function rect:copy() return rect.new(self.x, self.y, self.width, self.height) end
rect.__eq = function(a, b) return a.x == b.x and a.y == b.y and a.width == b.width and a.height == b.height end
rect.__tostring = function(r) return "[(" .. r.x .. ", " .. r.y .. "), (" .. r.width .. ", " .. r.height .. ")]" end
function rect:isEmpty() return self.width == 0 or self.height == 0 end
function rect:isEqual(r) return self == r end
function rect:toPolygon() return poly.new(self.x, self.y, self.x + self.width, self.y, self.x + self.width, self.y + self.height, self.x, self.y + self.height) end
function rect:insetBy(dx, dy) return rect.new(self.x + dx, self.y + dy, self.width - 2 * dx, self.height - 2 * dy) end
function rect:offsetBy(dx, dy) return rect.new(self.x + dx, self.y + dy, self.width, self.height) end
function rect:offset(dx, dy) self.x = self.x + dx; self.y = self.y + dy end
function rect:inset(dx, dy) self.x, self.y, self.width, self.height = self.x + dx, self.y + dy, self.width - 2 * dx, self.height - 2 * dy end
function rect:containsRect(a, b, c, d)
  if type(a) == "table" then a, b, c, d = a.x, a.y, a.width, a.height end
  return a >= self.x and b >= self.y and a + c <= self.x + self.width and b + d <= self.y + self.height
end
function rect:containsPoint(x, y)
  if type(x) == "table" then x, y = x.x, x.y end
  return x >= self.x and y >= self.y and x < self.x + self.width and y < self.y + self.height
end
function rect:intersects(a, b, c, d)
  if type(a) == "table" then a, b, c, d = a.x, a.y, a.width, a.height end
  return self.x < a + c and a < self.x + self.width and self.y < b + d and b < self.y + self.height
end
function rect:intersection(r)
  local x1, y1 = math.max(self.x, r.x), math.max(self.y, r.y)
  local x2, y2 = math.min(self.x + self.width, r.x + r.width), math.min(self.y + self.height, r.y + r.height)
  if x2 <= x1 or y2 <= y1 then return rect.new(0, 0, 0, 0) end
  return rect.new(x1, y1, x2 - x1, y2 - y1)
end
function rect:union(r)
  local x1, y1 = math.min(self.x, r.x), math.min(self.y, r.y)
  return rect.new(x1, y1, math.max(self.x + self.width, r.x + r.width) - x1, math.max(self.y + self.height, r.y + r.height) - y1)
end
function rect:centerPoint() return point.new(self.x + self.width / 2, self.y + self.height / 2) end
function rect:flipRelativeToRect() return self end
function rect:fitsInRect(r) return self.width <= r.width and self.height <= r.height end
function rect.__index(t, k)
  if k == "left" then return t.x elseif k == "top" then return t.y elseif k == "right" then return t.x + t.width elseif k == "bottom" then return t.y + t.height end
  return rect[k]
end

function seg.new(x1, y1, x2, y2) return setmetatable({ x1 = x1, y1 = y1, x2 = x2, y2 = y2 }, seg) end
function seg:unpack() return self.x1, self.y1, self.x2, self.y2 end
function seg:length() local dx, dy = self.x2 - self.x1, self.y2 - self.y1; return sqrt(dx * dx + dy * dy) end
function seg:midPoint() return point.new((self.x1 + self.x2) / 2, (self.y1 + self.y2) / 2) end
function seg:pointOnLine(d) local l = self:length(); local t = l == 0 and 0 or d / l; return point.new(self.x1 + (self.x2 - self.x1) * t, self.y1 + (self.y2 - self.y1) * t) end
function seg:segmentVector() return vec.new(self.x2 - self.x1, self.y2 - self.y1) end
function seg:offset(dx, dy) self.x1, self.x2, self.y1, self.y2 = self.x1 + dx, self.x2 + dx, self.y1 + dy, self.y2 + dy end
function seg:copy() return seg.new(self.x1, self.y1, self.x2, self.y2) end
function seg:intersectsLineSegment(o)
  local d = (self.x2 - self.x1) * (o.y2 - o.y1) - (self.y2 - self.y1) * (o.x2 - o.x1)
  if d == 0 then return false end
  local t = ((o.x1 - self.x1) * (o.y2 - o.y1) - (o.y1 - self.y1) * (o.x2 - o.x1)) / d
  local u = ((o.x1 - self.x1) * (self.y2 - self.y1) - (o.y1 - self.y1) * (self.x2 - self.x1)) / d
  if t < 0 or t > 1 or u < 0 or u > 1 then return false end
  return true, point.new(self.x1 + t * (self.x2 - self.x1), self.y1 + t * (self.y2 - self.y1))
end
function seg:intersectsRect() return false end

function poly.new(...)
  local a = { ... }
  local p = setmetatable({ n = 0 }, poly)
  if type(a[1]) == "number" and #a == 1 then return p end
  for i = 1, #a, 2 do p.n = p.n + 1; p[p.n] = point.new(a[i], a[i + 1]) end
  return p
end
function poly:count() return self.n end
function poly:getPointAt(i) return self[i] end
function poly:setPointAt(i, x, y) self[i] = point.new(x, y) end
function poly:close() self.closed = true end
function poly:isClosed() return self.closed end
function poly:translate(dx, dy) for i = 1, self.n do self[i].x = self[i].x + dx; self[i].y = self[i].y + dy end end
function poly:containsPoint(x, y)
  if type(x) == "table" then x, y = x.x, x.y end
  local inside, j = false, self.n
  for i = 1, self.n do
    local a, b = self[i], self[j]
    if (a.y > y) ~= (b.y > y) and x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x then inside = not inside end
    j = i
  end
  return inside
end
function poly:getBounds()
  local x1, y1, x2, y2 = 1e9, 1e9, -1e9, -1e9
  for i = 1, self.n do local p = self[i]; x1, y1, x2, y2 = math.min(x1, p.x), math.min(y1, p.y), math.max(x2, p.x), math.max(y2, p.y) end
  return x1, y1, x2 - x1, y2 - y1
end
function poly:boundsRect() return rect.new(self:getBounds()) end
function poly:length() local l = 0; for i = 2, self.n do l = l + self[i - 1]:distanceToPoint(self[i]) end return l end
return geo
