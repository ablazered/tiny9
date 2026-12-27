-- The picture must match the output of tests/gray_prog.c because run.sh compares both.
local W, H = 128, 64
local PIX, PAL = array(512, "u8"), array(256, "i32") for i = 0, 511 do PIX[i] = i * 5 & 255 end for i = 0, 255 do PAL[i] = i * 65793 end
local G, T, L = array(W * H, "u8"), array(W * H, "u8"), 0
function _init() screen(W, H) end
function _draw()
  local t = frame()
  gray(G, (t >> 1) % 5, 20, 230)
  cls(1) camera(t, 0)
  for i = 0, 7 do rectfill(i * 20, 4, i * 20 + 13, 30, shade(i * 36)) end
  mark(true) rectfill(0, 32, 200, 63, 5) mark(false)
  dither(0.5) circfill(60, 20, 15, 7) dither()
  line(4, 2, 120, 30, 7) print("GRAY", 40, 34, 0)
  glow(90, 24, 20, 14, 160) glow(20, 40, 12, 12, -90)
  reflect(32, 2, t)
  if t & 1 == 1 then light(90, 70, 30, 40, 220) end
  if t & 4 == 4 then smear(T, 64 + t, 30, 0.5) end
  camera() pset(3, 3, 7)
  for i = 0, 9 do G[50 * W + 60 + i] = 128 + 12 * i end
  glow(64, 50, 9, 5, 60)
  L = pget(20, 40) + pget(3, 3)
  for i = 0, 127 do L += G[34 * W + i] end
  gray() if t & 1 == 0 then print(tostr(L), 90, 54, 7) end
  if t & 2 == 2 then blit_pal(PIX, 32, 16, 32, 4, 40, PAL, BLIT_OPAQUE | PAL_PREFER_BAYER) end
end
