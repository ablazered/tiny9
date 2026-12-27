-- CoreLibs/object: written from the documented behavior.
local META = { "__tostring", "__eq", "__lt", "__le", "__concat", "__len", "__add", "__sub", "__mul", "__div", "__unm" }
local Object = { className = "Object" }
Object.__index = Object

local function instantiate(cls, ...)
  local o = setmetatable({}, cls)
  local init = o.init
  if init then init(o, ...) end
  return o
end

local function inherit(c, parent)
  c.super = parent
  setmetatable(c, { __index = parent, __call = instantiate })
  for _, m in ipairs(META) do
    local pm = parent[m]
    if pm and rawget(c, m) == nil then c[m] = pm end
  end
end

function Object.init() end
function Object.isa(self, k)
  local m = getmetatable(self)
  if rawget(self, "className") and getmetatable(m) then m = self end
  while m do
    if m == k then return true end
    m = rawget(m, "super")
  end
  return false
end
function Object.__tostring(self) return (rawget(self, "className") or getmetatable(self).className) .. "()" end
setmetatable(Object, { __call = instantiate })

local function class(name, properties, namespace)
  local c = { className = name }
  c.__index = c
  inherit(c, Object)
  if properties then for k, v in pairs(properties) do c[k] = v end end
  c.extends = function(a, b)       -- Both call forms work: class("A").extends(B) and class("A"):extends(B).
    local p = (a == c) and b or a
    if p then inherit(c, p) end
    return c
  end
  ;(namespace or _G)[name] = c
  return c
end

_G.class, _G.Object = class, Object
return Object
