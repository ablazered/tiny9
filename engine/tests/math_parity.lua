-- Lua side of the math parity test. The cases must match the C side in tests/test_math.c and tests/math_prog.c.
local R = {}
local function mix(h, v) return (h * 31 + string.unpack("<I4", string.pack("<f", v))) & 0xffffffff end
local function hash(a, n) local h = 0 for i = 0, n - 1 do h = mix(h, a[i]) end return h end

function _init()
  local G, H16, F, SG = array(30, "u8"), array(30, "i16"), array(30, "f32"), array(12, "f32")
  for i = 0, 29 do G[i] = (i * 7 + 3) % 4 H16[i] = (i * 5 % 3) - 1 F[i] = (i * 13 % 7) * 0.5 end
  for i = 0, 11 do SG[i] = ((i * 5) % 11) * 1.5 end
  local D8, D16, DF = array(30, "u8"), array(30, "i16"), array(30, "f32")
  D8:neighbors(G, 6, 1) R[1] = hash(D8, 30)
  D16:neighbors(G, 6, 2, 2, false) R[2] = hash(D16, 30)
  D8:neighbors(F, 6, 1, 0.5, true) R[3] = hash(D8, 30)
  DF:neighbors(H16, 6, 1, nil, false) R[4] = hash(DF, 30)
  local XV, YV = {-1.5, 0, 0.25, 0.5, 2, 9, -4, 100, 0.125, 7}, {2, -1, 0.5, 0.5, -3, 3, 4, 0.25, 1, -7}
  local names = {"sqrt", "abs", "floor", "sin", "cos", "div", "min", "max", "atan2"}
  local function ops() local a, y = array(10, "f32"), array(10, "f32") for i = 1, 10 do a[i - 1] = XV[i] y[i - 1] = YV[i] end return a, y end
  for op = 0, 8 do local a, y = ops() a:op(names[op + 1], y) R[5 + op] = hash(a, 10) end
  for op = 5, 8 do local a = ops() a:op(names[op + 1], 2.5) R[14 + op - 5] = hash(a, 10) end
  local v = array(8, "i16") for i = 0, 7 do v[i] = (i + 1) * 10 end v:op("div", 3, 1, 3, 2) R[18] = hash(v, 8)
  local xs, ys, out = array(8, "f32"), array(8, "f32"), array(8, "f32")
  local xv, yv = {0.5, 1, 1.5, 2.75, -3, 9.2, 0.1, 3.9}, {0.5, 1, 0.5, 1.25, -1, 3.7, 2.9, 2.5}
  for i = 1, 8 do xs[i - 1] = xv[i] ys[i - 1] = yv[i] end
  local SU, SI = array(6, "u8"), array(6, "i16")
  local su, si = {0, 255, 40, 90, 7, 200}, {-100, 100, 300, -7, 0, 50}
  for i = 1, 6 do SU[i - 1] = su[i] SI[i - 1] = si[i] end
  local mode, wrap = {0, 1, 0, 1, 0, 1}, {0, 0, 3, 1, 0, 2}
  for c = 1, 6 do
    out:fill(0)
    local grid, w = SG, 4
    if c == 5 then grid, w = SU, 3 elseif c == 6 then grid, w = SI, 3 end
    sample(grid, w, xs, ys, out, mode[c], wrap[c])
    R[18 + c] = (hash(out, 8) * 31 + 8) & 0xffffffff
  end
  local t = {}
  for i = 1, 24 do t[i] = R[i] or 0 end
  save_put(0, string.pack("<" .. string.rep("I4", 24), table.unpack(t)))
end
function _update() end function _draw() end
