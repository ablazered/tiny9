local E = require("pd_engine")
local playdate = require("pd_core")
require("pd_geom")
require("pd_input")
require("pd_gfx")
require("pd_image")
require("pd_imgtable")
require("pd_text")
require("pd_timer")
require("pd_sprite")
require("pd_data")
require("pd_sound")
require("pd_ui")
require("pd_about")
playdate.graphics.apply_view()
require("g.main")

function _update()
  playdate.frame = playdate.frame + 1
  playdate.input_update()
  if playdate.about_active() then return playdate.about_update() end
  if playdate.update then
    local ok, err = xpcall(playdate.update, function(e) return tostring(e) .. "\n" .. (debug and debug.traceback and debug.traceback() or "") end)
    if not ok then E.printh(err); error(err, 0) end
  end
end
function _draw() end
