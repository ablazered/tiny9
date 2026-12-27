-- System menu entry "About": the author, license and license text of the game. Up/down changes the page. B closes.
local E = require("pd_engine")
local playdate = require("pd_core")
local assets = require("pd_assets")
local about = assets.about
local active, top, lines = false, 0, nil
local COLS, ROWS = 49, 13
local function wrap(text)
  local out = {}
  for para in string.gmatch(text .. "\n", "(.-)\n") do
    local cur = ""
    for word in string.gmatch(para, "%S+") do
      if #cur + #word + 1 > COLS and cur ~= "" then out[#out + 1] = cur; cur = word else cur = cur == "" and word or cur .. " " .. word end
    end
    out[#out + 1] = cur
  end
  return out
end
local function open()
  if not lines then
    local text = E.data("pd_license")
    lines = wrap(string.format("%s\nby %s\nLicense: %s\nSource: %s\n\n%s", about.name, about.author, about.license, about.source, text and tostring(text:sub(1, -1)) or ""))
  end
  active, top = true, 0
end
E.menuitem(5, "About", function() open() end)
function playdate.about_active() return active end
function playdate.about_update()
  if playdate.buttonJustPressed("down") then top = math.min(math.max(0, #lines - ROWS), top + ROWS - 1) end
  if playdate.buttonJustPressed("up") then top = math.max(0, top - ROWS + 1) end
  if playdate.buttonJustPressed("b") then active = false; playdate.graphics.clear(); return end
  E.cls(0)
  for i = 1, ROWS do
    local l = lines[top + i]
    if l then E.print(l, 4, 4 + (i - 1) * 17, 7) end
  end
  E.print(string.format("up/down: page %d/%d   B: back", top // (ROWS - 1) + 1, math.max(1, (#lines + ROWS - 2) // (ROWS - 1))), 4, 228, 7)
end
