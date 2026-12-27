local V, F = array(21, "f32"), array(32, "i16")
for i, v in ipairs {-3,2,6, 3,2,6, 3,-1,6, -3,-1,6, -1,1,3, 1,1,4, 0,-1,3} do V[i - 1] = v end
for i, v in ipairs {0,1,2,3, 0,0,0,0, 0,0,128,0,128,64,0,64, 4,5,6,-1, -1,FACE_BOTH,180,0, 0,0,0,0,0,0,0,0} do F[i - 1] = v end
function _init() local p = array(64 * 32, "u8") for i = 0, 64 * 32 - 1 do p[i] = i * 7 ~ i >> 6 end tex3(0, 64, 32, p) end
function _draw() cls(0) cam3(0.25, 0.5, 0, frame() / 256, 0.02, 200) mesh3(V, F, 0, 2, 0.5, 0, 0, 0.0625) draw3(-1, 1 + (frame() >> 2 & 1)) end
