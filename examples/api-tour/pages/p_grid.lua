-- Page: gridview, rooms on a grid seen through portals. One room, one pair of portals (the north wall at x = 2, the east wall at z = 3), and two crates of faces: one stands behind the step.
local P = {title = "gridview: a room with a portal"}
local crate = require("crate")(0.5)
local N = 6
local cells, mats, pats, portals, cam = array(N * N * 2, "f32"), array(N * N * 6, "u8"), array(12, "u16"), array(18, "f32"), array(CAM_FIELDS, "f32")
for z = 0, N - 1 do for x = 0, N - 1 do
  local inside = x >= 1 and x <= 4 and z >= 1 and z <= 4
  cells[(z * N + x) * 2] = (inside and x == 2 and z == 2) and 0.5 or 0      -- floor height, m (a step in the middle)
  cells[(z * N + x) * 2 + 1] = inside and 3 or 0                            -- ceiling height; ceiling <= floor: solid
end end
for i = 0, N * N * 6 - 1 do mats[i] = 1 + i % 3 end                          -- a material for each face
for i, v in ipairs{0xFFFF, 0xFAFA, 0xAFAF, 0xA5A5, 0xFFFF, 0xF5F5, 0xAAAA, 0x5A5A, 0xFFFF, 0xEEEE, 0xBBBB, 0x9999} do pats[i - 1] = v end
for i, v in ipairs{2, 0, 1, 5, 3, 2, 0, 18} do portals[i - 1] = v end        -- wall (2,0) north face <-> wall (5,3) west face
cam[CAM_EX], cam[CAM_EZ], cam[CAM_CELL], cam[CAM_H] = 2.5, 3, 1, 1.1        -- cell x, z, meters per cell, eye height
cam[CAM_TILT_S], cam[CAM_TILT_C], cam[CAM_FOCAL], cam[CAM_RECURSE] = 0, 1, 200, 2   -- no tilt, focal length, portals deep
cam[CAM_SUN_E], cam[CAM_SUN_N], cam[CAM_SUN_U] = 0.3, 0.4, 0.85              -- the sun
function P.draw(x, y, w, h, t)
-- >>
  local a = t / 90                       -- the camera turns on the spot
  cam[CAM_YAW_S], cam[CAM_YAW_C] = math.sin(a), math.cos(a)
  cam[CAM_CX], cam[CAM_CY], cam[CAM_CW] = x + w / 2, y + h / 2, 3
  clip(x, y, w, h)
  gridview(cells, mats, N, pats, portals, cam)
  cam3(cam)                              -- the same view: the walls hide the crates
  crate(2.4, 0, 1.5, t / 300) crate(4.3, 0, 4.2, 0.1)
  draw3()
-- <<
  clip()
end
return P
