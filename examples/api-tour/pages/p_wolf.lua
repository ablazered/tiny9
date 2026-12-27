-- Page: gridview with wall bitmaps, a sliding door (a panel), a flat floor and the cells the rays met (the Wolfenstein-style view).
local P = {title = "gridview: bitmap walls and a door"}
local N, TS = 10, 16                                                          -- map cells a side; texels a side of a wall bitmap
local cells, mats, pats, cam = array(N * N * 2, "f32"), array(N * N * 6, "u8"), array(20, "u16"), array(CAM_FIELDS, "f32")
local tex, panel, seen = array(3 * TS * TS // 8, "u8"), array(8, "f32"), array(N * N, "u8")
for b = 0, 2 do for c = 0, TS - 1 do for r = 0, TS - 1 do                      -- bitmap 0 bricks, 1 stripes, 2 the door's boards
  local ink = (b == 0 and (r % 8 == 0 or (c + (r // 8) * 8) % 16 == 0)) or (b == 1 and (c + r) % 4 == 0) or (b == 2 and c % 4 == 0)
  if ink then local i = b * TS * TS // 8 + c * (TS // 8) + r // 8 tex[i] = tex[i] | (0x80 >> (r % 8)) end
end end end
for z = 0, N - 1 do for x = 0, N - 1 do
  local open = x >= 1 and x <= 8 and z >= 1 and z <= 8 and (x ~= 4 or z == 4)  -- a room cut by a wall at x = 4 with a door cell
  cells[(z * N + x) * 2 + 1] = open and 1 or 0                                 -- floor 0, ceiling 1 m (a Wolf level)
  for f = 0, 3 do mats[(z * N + x) * 6 + f] = (x == 4 or x == 5) and 2 or 1 end -- material = bitmap + 1 (texmat 1)
  mats[(z * N + x) * 6 + 4], mats[(z * N + x) * 6 + 5] = 4, 5                  -- floor and ceiling: patterns
end end
for i = 0, 3 do pats[12 + i], pats[16 + i] = 0xA5A5, 0xFFFF end                -- ids 4 and 5: a checker floor, a white ceiling
cam[CAM_CELL], cam[CAM_H], cam[CAM_TILT_S], cam[CAM_TILT_C], cam[CAM_FOCAL], cam[CAM_RECURSE] = 1, 0.5, 0, 1, 250, 0   -- cell 1 m, eye 0.5 m, no tilt, focal length, no portals
cam[CAM_SUN_E], cam[CAM_SUN_N], cam[CAM_SUN_U], cam[CAM_CW] = 0.3, 0.4, 0.85, 2   -- the sun, one ray per 2 columns
cam[CAM_TEXMAT], cam[CAM_TEXW], cam[CAM_TEXH], cam[CAM_FLAGS] = 1, TS, TS, COL_FLAT   -- bitmaps from id 1, TS x TS texels; flat floor and ceiling
panel[0], panel[1], panel[2], panel[3], panel[5], panel[6] = 4, 4, 0, 0.5, 3, 3   -- the door: cell (4, 4), plane x = 4.5, bitmap 2 (panel[7], the flags, stays 0)
function P.draw(x, y, w, h, t)
-- >>
  local a = t / 80                                                    -- turn on the spot, the door slides
  cam[CAM_EX], cam[CAM_EZ], cam[CAM_YAW_S], cam[CAM_YAW_C] = 2.5, 4.5, sin(a), cos(a)
  panel[4] = 0.5 + 0.5 * sin(t / 50)                                  -- slide 0 closed, 1 gone
  cam[CAM_CX], cam[CAM_CY] = x + w / 2, y + h / 2
  seen:fill(0)
  clip(x, y, w, h)
  gridview(cells, mats, N, pats, nil, cam, tex, panel, seen)
-- <<
  clip()
  print("cells seen " .. seen:sum(), x + 2, y + 2, 7)
end
return P
