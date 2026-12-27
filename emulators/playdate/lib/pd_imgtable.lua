-- The frames of a "name-table-W-H.png" picture are drawn directly from the sheet.
local E = require("pd_engine")
local playdate = require("pd_core")
local assets = require("pd_assets")
local gfx = require("pd_gfx")
require("pd_image")
local make = gfx.make_image
local T = {}
local imagetable = {}
gfx.imagetable = imagetable
function imagetable.new(a, b)
  if type(a) == "number" then return setmetatable({ n = a, cache = {}, d = { cols = a, rows = 1 } }, T) end
  local d = assets.tables[a] or assets.tables[string.gsub(a, "%.png$", "")]
  if not d then return nil, "cannot find image table " .. tostring(a) end
  return setmetatable({ d = d, n = d.cols * d.rows, cache = {} }, T)
end
function T.__index(t, k)
  if type(k) == "number" then return T.getImage(t, k) end
  return T[k]
end
function T.__len(t) return t.n end
function T:getLength() return self.n end
function T:getSize() return self.d.cols, self.d.rows end
function T:getImage(n, y)
  if y then n = (y - 1) * self.d.cols + n end
  local c = self.cache[n]
  if c then return c end
  if n < 1 or n > self.n or not self.d.sh then return nil end
  local d, i = self.d, n - 1
  c = make(d.sh, d.x + i % d.cols * d.cw, d.y + i // d.cols * d.ch, d.cw, d.ch, false)
  self.cache[n] = c
  return c
end
function T:setImage(n, img) self.cache[n] = img end
function T:drawImage(n, x, y, flip) local i = self:getImage(n); if i then i:draw(x, y, flip) end end
function T:load() return true end
function gfx.imagetable.getCellSize(self) return self.d.cw, self.d.ch end
return imagetable
