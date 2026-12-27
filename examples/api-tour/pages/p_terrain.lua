-- Page: terrain (ground seen from a low flight) and planet (the same kind of body from far). A toggles.
local P = {title = "terrain and planet"}
local crate = require("crate")(12)
local n = 32
local hh, mm, pats, cam = array(n * n, "f32"), array(n * n, "u8"), array(8, "u16"), array(CAM_FIELDS, "f32")
for z = 0, n - 1 do for x = 0, n - 1 do
  hh[z * n + x] = noise(x * 0.12, z * 0.12) * 90
  mm[z * n + x] = hh[z * n + x] > 45 and 2 or 1
end end
for i, v in ipairs{0x0000, 0xA0A0, 0xA5A5, 0xFAFA, 0x2222, 0xA5A5, 0xFAFA, 0xFFFF} do pats[i - 1] = v end
local gh, gs = array(64 * 32, "u8"), array(64 * 32, "u8")
for r = 0, 31 do for c = 0, 63 do gh[r * 64 + c] = noise(c * 0.2, r * 0.2) * 255 gs[r * 64 + c] = 1 + (gh[r * 64 + c] > 128 and 1 or 0) end end
local pc = array(CAM_FIELDS, "f32")
local view = 1
function P.enter() view = 1 end
function P.draw(x, y, w, h, t)
-- >>
  if btnp(BTN_A) then view = 3 - view end
  clip(x, y, w, h)
  if view == 1 then                                  -- cam: array(CAM_FIELDS, "f32")
    cam[CAM_EX], cam[CAM_EZ] = 16, 1 + t / 20 % 20     -- the flight
    cam[CAM_CX], cam[CAM_CY] = x + w / 2, y + h * 0.3
    cam[CAM_CW] = 4                                  -- 4 px columns
    terrain(hh, mm, n, pats, cam)
    cam3(cam)                                      -- models on the ground, behind its hills
    for i = 0, 7 do local x, z = 13 + i * 5 % 7, 5 + i * 3 crate(x * 20, hh[z * n + x], z * 20, i / 8) end
    draw3()
  else
    pc[CAM_CX], pc[CAM_CY], pc[CAM_LON] = x+w/2, y+h/2, t/100
    planet(gh, gs, pats, pc)               -- the globe turns
  end
-- <<
  clip()
end
cam[CAM_CELL], cam[CAM_H], cam[CAM_FOCAL] = 20, 150, 160
cam[CAM_TILT_S], cam[CAM_TILT_C] = 0.3, 0.95
cam[CAM_YAW_C], cam[CAM_T0], cam[CAM_STEP], cam[CAM_REL], cam[CAM_YSTEP], cam[CAM_FLAGS] = 1, 20, 8, 0.02, 1, COL_SOLID
cam[CAM_SUN_E], cam[CAM_SUN_N], cam[CAM_SUN_U] = 0.5, 0.3, 0.8
pc[CAM_CELL], pc[CAM_H], pc[CAM_YAW_C], pc[CAM_TILT_S] = 1000, 90000, 1, 1
pc[CAM_FOCAL], pc[CAM_R] = 110, 60000
pc[CAM_SUN_E], pc[CAM_SUN_N], pc[CAM_SUN_U] = 0.5, 0.3, 0.8
pc[CAM_LAT], pc[CAM_BLOCK], pc[CAM_HSCALE], pc[CAM_GW], pc[CAM_GH] = 0.3, 2, 30, 64, 32
return P
