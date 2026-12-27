-- A textured crate for the 3D pages: crate(x, y, z, turn) adds it to the scene that cam3 has started.
local V, F = array(24, "f32"), array(6 * 16, "i16")
local wood, made = array(32 * 32, "u8"), false
for j = 0, 31 do for i = 0, 31 do
  local rim = i < 4 or j < 4 or i > 27 or j > 27
  wood[j * 32 + i] = (i == 4 or j == 4 or i == 27 or j == 27) and 20 or rim and 210 or abs(i - j) < 3 and 200 or i % 6 == 0 and 60 or 130
end end
for i = 0, 7 do V[i * 3], V[i * 3 + 1], V[i * 3 + 2] = (i & 1) * 2 - 1, i >> 1 & 1, (i >> 2) * 2 - 1 end          -- corners: x -1 or 1, y 0 or 1, z -1 or 1
local sides = {{2,3,1,0, 0}, {3,7,5,1, -40}, {7,6,4,5, 0}, {6,2,0,4, -40}, {6,7,3,2, 40}, {0,1,5,4, -90}}         -- the corners of a side, clockwise from outside, and its light
for k, s in ipairs(sides) do
  local rec = {s[1], s[2], s[3], s[4], 0, 0, s[5], 0, 0, 0, 32, 0, 32, 32, 0, 32}
  for i = 1, 16 do F[(k - 1) * 16 + i - 1] = rec[i] end
end
return function(size)                                                       -- the crate of that half width, in meters
  local v = array(24, "f32")
  for i = 0, 23 do v[i] = V[i] * (i % 3 == 1 and 2 or 1) * size end
  return function(x, y, z, turn)
    if not made then tex3(0, 32, 32, wood) made = true end
    return mesh3(v, F, 0, 6, x, y, z, turn)
  end
end
