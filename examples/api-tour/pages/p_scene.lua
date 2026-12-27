-- Page: textured 3D. Faces with gray textures; the engine finds out what hides what.
local P = {title = "tex3 cam3 mesh3 draw3"}
local crate, tiles = require("crate")(0.7), array(64 * 64, "u8")
for i = 0, 4095 do tiles[i] = (i // 2048 + i % 64 // 32) % 2 * 90 + 110 + i * 7 % 23 end
local V, F = array(12, "f32"), array(16, "i16")
for i, v in ipairs{-12,0,12, 12,0,12, 12,0,-12, -12,0,-12} do V[i - 1] = v end          -- the floor: 4 corners in meters
for i, v in ipairs{0,1,2,3, 1,0,0,0, 0,0, 768,0, 768,768, 0,768} do F[i - 1] = v end     -- corners, texture 1, flags, light, 0, texels
function P.enter() tex3(1, 64, 64, tiles) end
function P.draw(x, y, w, h, t)
-- >>
  clip(x, y, w, h)
  local a = t / 600                                     -- the camera walks round the crates
  cam3(sin(a) * 5, 2, -cos(a) * 5, a, -0.05)
  mesh3(V, F)
  crate(0, 0, 0, 0) crate(1.7, 0, 0.4, 0.1) crate(0.6, 1.4, 0.1, -t / 200)
  draw3(255)
-- <<
  clip()
end
return P
