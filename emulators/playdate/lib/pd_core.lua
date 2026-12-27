local E = require("pd_engine")
local playdate = {}
_G.playdate = playdate
playdate.graphics, playdate.display, playdate.geometry = {}, {}, {}
playdate.metadata = require("pd_assets").info
playdate.kButtonLeft, playdate.kButtonRight, playdate.kButtonUp, playdate.kButtonDown = 1, 2, 4, 8
playdate.kButtonB, playdate.kButtonA = 32, 16
playdate.frame, playdate.frameMs = 0, 1000 / 30

local parts = {}
function _G.import(name)
  if string.lower(string.sub(name, 1, 9)) == "corelibs/" then return end
  name = string.gsub(string.gsub(string.lower(name), "%.lua$", ""), "/", ".")
  name = string.gsub(name, "[^%w_.%-]", "_")
  if parts[name] == nil then parts[name] = require("g." .. name) end
  return parts[name]
end

require("pd_object")

function _G.print(...)
  local n, t = select("#", ...), {}
  for i = 1, n do t[i] = tostring((select(i, ...))) end
  E.printh(table.concat(t, "\t"))
end
function playdate.getCurrentTimeMilliseconds() return playdate.frame * playdate.frameMs // 1 end
function playdate.getElapsedTime() return playdate.frame * playdate.frameMs / 1000 end
function playdate.resetElapsedTime() end
function playdate.getSecondsSinceEpoch() return 1.7e9 + playdate.frame // 30, 0 end
function playdate.getTime()
  local s = 1.7e9 + playdate.frame // 30
  return { year = 2026, month = 1, day = 1, weekday = 1, hour = s // 3600 % 24 // 1, minute = s // 60 % 60 // 1, second = s % 60 // 1, millisecond = 0 }
end
function playdate.getGMTTime() return playdate.getTime() end
function playdate.isSimulator() return false end
function playdate.getFlipped() return false end
function playdate.getReduceFlashing() return true end
function playdate.getPowerStatus() return { charging = false, USB = false, screws = false } end
function playdate.getBatteryPercentage() return 100 end
function playdate.getBatteryVoltage() return 4.2 end
function playdate.drawFPS() end
function playdate.setAutoLockDisabled() end
function playdate.wait() end
function playdate.start() end
function playdate.stop() end
function playdate.readAccelerometer() return 0, 0, 1 end
function playdate.startAccelerometer() end
function playdate.stopAccelerometer() end
function playdate.accelerometerIsRunning() return false end
function playdate.setMenuImage() end
function playdate.getSystemLanguage() return "en" end
function playdate.setCollectsGarbage() end
function playdate.apiVersion() return 20000, 20000 end
-- The engine runs at 30 frames per second. The Playdate maximum is 50.
local D = playdate.display
local refresh, inverted = 30, false
function D.getWidth() return 400 end
function D.getHeight() return 240 end
function D.getSize() return 400, 240 end
function D.getRect() return playdate.geometry.rect.new(0, 0, 400, 240) end
function D.setRefreshRate(r) refresh = r end
function D.getRefreshRate() return refresh end
function D.setScale() end
function D.getScale() return 1 end
function D.setInverted(on) inverted = on and true or false; E.sheet(0); E.printh("") end
function D.getInverted() return inverted end
function D.setMosaic() end
function D.setFlipped() end
function D.setOffset(x, y) playdate.graphics.setDrawOffset(x, y) end
function D.flush() end
E.set_fps(30)

local menu_n, menu_items = 0, {}
local Menu = {}
Menu.__index = Menu
local function add_item(m, kind, title, cb, value, options)
  local it = { kind = kind, title = title, cb = cb, value = value, options = options }
  menu_items[#menu_items + 1] = it
  if #menu_items <= 4 then
    local slot = #menu_items
    local function label()
      if kind == "check" then return title .. (it.value and ": on" or ": off") end
      if kind == "options" then return title .. ": " .. tostring(it.value) end
      return title
    end
    E.menuitem(slot, string.sub(label(), 1, 16), function(b)
      if kind == "check" then it.value = not it.value
      elseif kind == "options" then
        local idx = 1
        for i, o in ipairs(it.options) do if o == it.value then idx = i end end
        idx = (idx - 1 + (b == 1 and -1 or 1)) % #it.options + 1
        it.value = it.options[idx]
      end
      if cb then if kind == "action" then cb() else cb(it.value) end end
      E.menuitem(slot, string.sub(label(), 1, 16))
      return kind ~= "action"
    end)
  end
  return it
end
function Menu:addMenuItem(title, cb) return add_item(self, "action", title, cb) end
function Menu:addCheckmarkMenuItem(title, value, cb) return add_item(self, "check", title, cb, value and true or false) end
function Menu:addOptionsMenuItem(title, options, value, cb) return add_item(self, "options", title, cb, value or options[1], options) end
function Menu:removeAllMenuItems() menu_items = {}; for i = 1, 5 do E.menuitem(i, nil) end end
function Menu:removeMenuItem() end
function Menu:getMenuItems() return menu_items end
local menu = setmetatable({}, Menu)
function playdate.getSystemMenu() return menu end
return playdate
