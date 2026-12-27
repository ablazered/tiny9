-- Calls every function of tools/api.def, like tests/api_all.c. tests/test_api.c compares the values recorded by the two runtimes.
local R = {}
local function rec(v)
  if v == true then v = 1 elseif v == false then v = 0 end
  R[#R + 1] = v
end
local SPRITE = "\x18\x3c\x7e\xff\xff\x7e\x3c\x18"
local SFX = "\2\200\184\1\0\0\0\10\60\5\20\34"
local LONG = string.rep("x", 300)
local PTS = string.pack("<i4i4i4i4i4i4i4i4i4i4", 340, 175, 360, 170, 370, 195, 350, 185, 335, 200)
local PTS3 = string.pack("<i4i4i4i4i4i4", 20, 160, 70, 160, 45, 190)
local DIAMOND = sprite{"...##...", "..####..", ".######.", "########", "########", ".######.", "..####..", "...##..."}
local DIAMOND_OPAQUE = sprite{"ooo##ooo", "oo####oo", "o######o", "########", "########", "o######o", "oo####oo", "ooo##ooo"}
local TXT, TXT2 = "The quick brown fox jumps over the lazy dog", "Привет, мир! Это текст в рамке."
local tm1, tm2
local TH, TM, TP, TC, GH, GM = array(256, "f32"), array(256, "u8"), array(12, "u16"), array(40, "f32"), array(32, "u8"), array(32, "u8")
for i = 0, 255 do TH[i] = (((i % 16) * 5 + (i // 16) * 3) % 17) * 2; TM[i] = 1 + i % 3 end
for i = 0, 11 do TP[i] = ({0xFFFF, 0xAAAA, 0x5555, 0, 0xFF00, 0xF0F0, 0x0F0F, 0x00FF, 0xA5A5, 0x5A5A, 0xC3C3, 0x3C3C})[i + 1] end
for i = 0, 31 do GH[i] = (i * 7) % 50; GM[i] = 1 + i % 3 end
for i, v in ipairs{8, 2, 20, 60, 0, 1, 0.1, 0.995, 200, 300, 160, 60000, 5, 1, 0.05, 0.2, 0.3, 0.9, 0, 1, 0, 0, -1, 3, 100, 200, 0.3, 0.5, 0, 2, 3, 0, 8, 4, 1} do TC[i - 1] = v end

local GCELL, GMAT, GPORT, GC = array(72, "f32"), array(216, "u8"), array(18, "f32"), array(36, "f32")
for z = 0, 5 do for x = 0, 5 do local inside = x >= 1 and x <= 4 and z >= 1 and z <= 4; GCELL[(z * 6 + x) * 2] = (inside and x == 2 and z == 2) and 0.5 or 0; GCELL[(z * 6 + x) * 2 + 1] = inside and 3 or 0 end end
for i = 0, 215 do GMAT[i] = 1 + i % 3 end
for i, v in ipairs{2, 0, 1, 5, 3, 2, 0, 18} do GPORT[i - 1] = v end
for i, v in ipairs{2.5, 3, 1, 1.5, 0, -1, 0, 1, 200, 320, 185, 0, 0.1, 0, 0, 0, 0, 1, 0, 1, 0.25, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2} do GC[i - 1] = v end
local GTEX, GSEEN, GC2, GPAN = array(16, "u8"), array(36, "u8"), array(40, "f32"), array(8, "f32")
for i = 0, 15 do GTEX[i] = (i * 37 + 11) % 256 end
for i = 0, 35 do GC2[i] = GC[i] end
GC2[23], GC2[36], GC2[37], GC2[38] = 32, 2, 8, 8
for i, v in ipairs{3, 2, 0, 0.5, 0.25, 3, 2, 0} do GPAN[i - 1] = v end
local function q3(x) x = x * 1000; if x < 0 then return -math.floor(-x + 0.5) end return math.floor(x + 0.5) end

local box_h = 3
local function bh(v) box_h = (box_h * 31 + string.unpack("<i4", string.pack("<f", v + 0.0))) & 0x7fffffff end
local function farr(t) local a = array(#t, "f32") for i = 1, #t do a[i - 1] = t[i] end return a end
local BX6 = farr{0, 0, 8, 8, 0, 1,  50, -2, 10, 20, 0, 1,  30, 10, 6, 6, 2, 2}
local BX4 = farr{0, 0, 8, 8,  50, -2, 10, 20,  30, 10, 6, 6}
local BMOVE, BQ = {{100, 30}, {100, 30}, {0, 0}, {100, 30}, {-20, -20}}, {{45, 0, 10, 10}, {30, 10, 3, 3}, {0, 0, 0, 0}, {33, 12, 0, 0}}
local BMASK, BSTR = {-1, 2, -1, -1, -1}, {6, 6, 6, 4, 6}
local BGRID = array(12, "u8") for i, v in ipairs{0, 0, 0, 0, 1, 0, 2, 0, 4, 4, 4, 4} do BGRID[i - 1] = v end
local BG = {{4, 4, 8, 8, 3, 40}, {4, 4, 8, 8, 40, 0}, {12, 14, 8, 8, -30, 5}, {4, 4, 8, 8, 100, 0}, {4.5, 4, 8, 8, -0.4, 0.4}}
local BGM = {{8, nil, 0, false}, {8, 3, 0, false}, {8, 1, 4, false}, {8, 1, 0, true}, {8, -1, 0, false}}
local BP = {{15, 5, 25, 33, 12, 7}, {5, 25, 5, 8, 15, 7}, {5, 4, -3, 4, 9, -2}, {1, -3, 2, 3, -4, 5}}
local function box_hash()
  for k = 1, 5 do
    local o = array(24, "f32")
    local x, y, nh = boxes_move(BSTR[k] == 6 and BX6 or BX4, 3, 0, BMOVE[k][1], BMOVE[k][2], o, BMASK[k], BSTR[k])
    bh(0) bh(x) bh(y) bh(nh)
    for i = 0, 23 do bh(o[i]) end
  end
  local o = array(24, "f32")
  local one = array(8, "f32")
  local x, y, nh = boxes_move(BX6, 3, 0, 100, 30, one, nil, 6) bh(0) bh(nh) bh(one[1])
  x, y, nh = boxes_move(BX6, 3, 0, 100, 30, nil, nil, 6) bh(0) bh(x) bh(nh)
  bh(-1) bh(-1)
  for k = 1, 4 do
    o = array(24, "f32")
    bh(box_query(BX6, 3, BQ[k][1], BQ[k][2], BQ[k][3], BQ[k][4], o, k == 2 and 2 or nil, 6))
    for i = 0, 23 do bh(o[i]) end
  end
  bh(box_query(BX4, 3, 45, 0, 10, 10))
  for k = 1, 5 do
    local g = BG[k]
    local rx, ry, hx, hy = gridmove(BGRID, 4, g[1], g[2], g[3], g[4], g[5], g[6], BGM[k][1], BGM[k][2], BGM[k][3], BGM[k][4])
    bh(0) bh(rx) bh(ry) bh(hx) bh(hy)
    local c, cx, cy = gridbox(BGRID, 4, g[1], g[2], g[3], g[4], 8, nil, k == 4)
    bh(0) bh(c) bh(cx) bh(cy)
  end
  bh(-1)
  local px, py, vx, vy = array(4, "f32"), array(4, "f32"), array(4, "f32"), array(4, "f32")
  for i = 0, 3 do px[i] = BP[1][i + 1] + BP[2][i + 1] py[i] = BP[3][i + 1] vx[i] = BP[4][i + 1] vy[i] = BP[1][i + 2] * 0.25 end
  bh(vec_collide(px, py, vx, vy, 4, BGRID, 4, 4, 0.5, 0.75))
  for i = 0, 3 do bh(px[i]) bh(py[i]) bh(vx[i]) bh(vy[i]) end
  bh(-1)
  return box_h
end

local geom_h = 7
local function gh(v) geom_h = (geom_h * 31 + string.unpack("<i4", string.pack("<f", v + 0.0))) & 0x7fffffff end
local GRECT = {{0, 0, 10, 10, 8, 2, 10, 10}, {0, 0, 10, 10, 20, 0, 5, 5}, {4, 4, 2, 2, 0, 0, 10, 10}, {1.5, 2.25, 3.5, 4, 3, 3, 2.5, 2.5}}
local GCIRC = {{0, 0, 5, 8, 0, 5}, {0, 0, 3, 4, 3, 3}, {3, 3, 2, 3, 3, 4}, {10, 10, 1, 30, 30, 1}}
local GCRECT = {{-3, -4, 6, 0, 0, 10, 10}, {2, 5, 1, 0, 0, 10, 10}, {-5, 5, 5, 0, 0, 10, 10}, {12.5, 1.25, 4, 0, 0, 10, 10}}
local GSEG = {{0, 0, 10, 10, 0, 10, 10, 0}, {0, 0, 10, 0, 0, 5, 10, 5}, {0, 0, 10, 0, 5, 0, 5, 5}, {0, 0, 7, 3, 2, 8, 5, 1.5}}
local GPOLY, GPPT = array(10, "f32"), {{5, 2}, {5, 8}, {20, 5}, {2.5, 9}}
for i, v in ipairs{0, 0, 10, 0, 10, 10, 5, 4, 0, 10} do GPOLY[i - 1] = v end
local function geom_hash()
  for k = 1, 4 do
    local h, px, py = rect_hit(table.unpack(GRECT[k])); gh(h and 1 or 0); gh(px); gh(py)
    h, px, py = circ_hit(table.unpack(GCIRC[k])); gh(h and 1 or 0); gh(px); gh(py)
    h, px, py = circ_rect(table.unpack(GCRECT[k])); gh(h and 1 or 0); gh(px); gh(py)
    local x, y, t
    h, x, y, t = seg_hit(table.unpack(GSEG[k])); gh(h and 1 or 0); gh(x); gh(y); gh(t)
    gh(in_poly(GPOLY, GPPT[k][1], GPPT[k][2]) and 1 or 0); gh(in_poly(GPOLY, GPPT[k][1], GPPT[k][2], 3) and 1 or 0)
  end
  return geom_h
end

local xf_h = 7
local function xf(v) xf_h = (xf_h * 31 + string.unpack("<i4", string.pack("<f", v + 0.0))) & 0x7fffffff end
local function farray(t) local a = array(#t, "f32") for i, v in ipairs(t) do a[i - 1] = v end return a end
local XSRC = {1, 2, 7, -3, 4.5, 8, 0.25, -6, 9, 12.5, 0, 5}
local X3SRC, X3M = {1, 2, 3, -4, 5, 6, 0.5, 0.25, -1, 2, 4, 0.005}, {0.5, 1, 2, -1, 0.25, 3, 2, 0, 1}
local function xform_hash()
  local a, b, o = farray(XSRC), farray(XSRC), array(12, "f32")
  xf(xform(a, 4, 0.1, 1.5, 3, -2, o, 3) == o and 4 or -1)
  xf(xform(b, 4, 0.1, 1.5, 3, -2, nil, 3) == b and 4 or -1)
  for i = 0, 11 do xf(o[i]); xf(b[i]) end
  xf(pcall(xform, a, 4, 0.1, 1.5, 3, -2, o, 1) and 4 or -1)
  xf(xform(a, 100, 0.1, 1.5, 3, -2, array(5, "f32"), 3) and 1 or -1)
  xf(xform3(farray(X3SRC), 4, X3M, 10, 20, 30, o) == o and 4 or -1)
  for i = 0, 11 do xf(o[i]) end
  xf(project(farray(X3SRC), 4, 100, 200, 120, 0.01, o) == o and 4 or -1)
  for i = 0, 11 do xf(o[i]) end
  return xf_h
end
local dl_h = 11
local function dh(v) dl_h = (dl_h * 31 + v) & 0x7fffffff end
local DL = array(32, "f32")
for i, v in ipairs{5.5, 8.25, 60, 12, 100, 50.75, 20.5, 40, 33, 3, 90.9, 20, 7, 55, 115, 5, 12, 12, 70, 30, 18, 50, 98, 14, 44, 44, 80, 8, 25, 25, 110, 55} do DL[i - 1] = v end
local function dlist_hash()
  cls(0); color(7)
  dh(drawlist(DLIST_PSET, DL, 100, 2, nil, nil))
  dh(drawlist(DLIST_LINE, DL, 8, 4, 7, 3 + 2 * 256))
  dh(drawlist(DLIST_RECT, DL, 3, 8, 7, nil))
  dh(drawlist(DLIST_CIRCFILL, DL, 6, 4, 6, nil))
  dh(pcall(drawlist, DLIST_CIRC, DL, 5, 2, 7) and 5 or -1)
  dh(pcall(drawlist, 9, DL, 5, 2, 7) and 5 or -1)
  dh(drawlist(DLIST_PSET, DL, -1, 2, 7))
  camera(-3, 2); clip(10, 10, 80, 40); pattern(3)
  dh(drawlist(DLIST_RECTFILL, DL, 4, 4, 5, nil))
  dh(drawlist(DLIST_LINE, DL, 8, 4, 7, 2 + 3 * 256))
  pattern(0); clip_reset(); camera(0, 0)
  for y = 0, 62, 2 do for x = 0, 118, 2 do dh(pget(x, y)) end end
  return dl_h
end
local pic_h = 13
local function ph(v) pic_h = (pic_h * 31 + v) & 0x7fffffff end
local function pic_hash()
  local p8, p4, p2 = array(12 * 8, "u8"), array(5 * 6, "u8"), array(4 * 5, "u8")
  for i = 0, 12 * 8 - 1 do p8[i] = i * 21 + i // 12 * 37 end
  for i = 0, 5 * 6 - 1 do p4[i] = i * 29 + 7 end
  for i = 0, 4 * 5 - 1 do p2[i] = i * 53 + 3 end
  local pal8, pal4, pal2 = array(256, "i32"), array(16, "i32"), array(4, "i32")
  for i = 0, 255 do pal8[i] = ((i * 5 & 255) << 16) | ((i * 3 & 255) << 8) | (i * 7 & 255) end
  for i = 0, 15 do pal4[i] = ((i * 11 & 255) << 16) | (((255 - i * 9) & 255) << 8) | (i * 17 & 255) end
  for i = 0, 3 do local g = 255 - i * 85 pal2[i] = (g << 16) | (g << 8) | g end
  cls(0); color(7)
  rectfill(0, 0, 60, 40)
  ph(blit_pal(p8, 12, 8, 12, 4, 4, pal8, PAL_BPP8 | BLIT_OPAQUE))
  ph(blit_pal(p4, 10, 6, 5, 20, 4, pal4, PAL_BPP4))
  ph(blit_pal(p2, 16, 5, 4, 34, 4, pal2, PAL_BPP2 | BLIT_OPAQUE | PAL_BACKDROP | PAL_PREFER_BAYER))
  camera(-3, 2); clip(0, 20, 40, 12)
  ph(blit_pal(p8, 12, 8, 12, 4, 20, pal8, PAL_BPP8 | BLIT_OPAQUE))
  clip_reset(); camera(0, 0)
  ph(pcall(blit_pal, string.sub(p8:pack(), 1, 95), 12, 8, 12, 4, 30, pal8, PAL_BPP8) and 0 or -1)
  ph(pcall(blit_pal, p8, 12, 8, 12, 4, 30, string.sub(pal8:pack(), 1, 1020), PAL_BPP8) and 0 or -1)
  ph(pcall(blit_pal, p8, 12, 8, 12, 4, 30, pal8, 3) and 0 or -1)
  ph(pcall(blit_pal, p8, 0, 8, 12, 4, 30, pal8, PAL_BPP8) and 0 or -1)
  for y = 0, 39 do for x = 0, 59 do ph(pget(x, y)) end end
  return pic_h
end
local sd_h, sd_s = 7, 12345
local function sd(v) if v ~= v then v = -77 end sd_h = (sd_h * 31 + string.unpack("<i4", string.pack("<f", v + 0.0))) & 0x7fffffff end
local function sd_next() sd_s = (sd_s * 1103515245 + 12345) & 0x7fffffff return (sd_s >> 8) % 100 end
local function sd_all(a, n) for i = 0, n - 1 do sd(a[i]) end end
local function sd_arr(kind, list) local a = array(#list, kind) for i, v in ipairs(list) do a[i - 1] = v end return a end
local function sd_fill(kind, n, v) local a = array(n, kind) a:fill(v) return a end
local function sort_hash()
  sd_h, sd_s = 7, 12345
  local u, r, w = array(24, "u8"), array(24, "i16"), array(24, "i32")
  for i = 0, 23 do u[i] = sd_next() r[i] = sd_next() - 50 w[i] = sd_next() * 1000 - 40000 end
  u:sort() sd(24) sd_all(u, 24)
  r:sort(1, true, 3) sd(8) sd_all(r, 24)
  w:sort(2, false, 4, 5) sd(5) sd_all(w, 24)
  local nn = array(1, "f32") nn:op("div", 0)
  local f = array(18, "f32")
  for i = 0, 8 do f[2 * i] = sd_next() % 7 - 3 f[2 * i + 1] = i end
  f[4] = nn[0] f[10] = nn[0]
  f:sort(0, true, 2) sd(9) sd_all(f, 18)
  local idx = sd_arr("i32", {3, 0, 23, 24, -1, 7, 7, 2, 100, 9})
  local go, go2, gu = sd_fill("i16", 10, 5), sd_fill("i16", 10, 5), sd_fill("u8", 6, 9)
  go:gather(r, idx) sd(10) sd_all(go, 10)
  go2:gather(r, idx, 2, 15) sd(5) sd_all(go2, 10)
  gu:gather(f, idx) sd(6) sd_all(gu, 6)
  local sc, sc2 = array(12, "i32"), sd_fill("i16", 9, 3)
  sc:scatter(sd_arr("i32", {2, 5, 2, 11, 12, -1, 0}), w) sd(7) sd_all(sc, 12)
  sc2:scatter(sd_arr("i32", {4, 0, 3}), r, 2) sd(3) sd_all(sc2, 9)
  local o24, o10 = sd_fill("i32", 24, -1), sd_fill("i32", 10, -1)
  sd(u:select(o24, 2, 5)) sd_all(o24, 24)
  sd(u:select(o10, 3, 9, 15, 4, 20)) sd_all(o10, 10)
  o24 = sd_fill("i32", 24, -1)
  sd(f:select(o24, -1, 2)) sd_all(o24, 24)
  o24 = sd_fill("i32", 24, -1)
  sd(f:select(o24, -1, 2, 3, 1, 12)) sd_all(o24, 24)
  local pl, pold = array(12, "i16"), sd_fill("i32", 6, -1)
  for i = 0, 11 do pl[i] = sd_next() % 3 end
  sd(cull(pl, 6, 2, 0, pold)) sd_all(pl, 12) sd_all(pold, 6)
  local su = array(9, "u8")
  for i = 0, 8 do su[i] = sd_next() % 6 end
  pold = sd_fill("i32", 6, -1)
  sd(cull(su, nil, 3, 1, pold, 2, 5)) sd_all(su, 9) sd_all(pold, 6)
  sd(cull(su, -1, 3, 1, nil, 2, 5)) sd_all(su, 9)
  sd(cull(f, nil, 2, 1, nil, 2, 5)) sd_all(f, 18)
  return sd_h
end

function _init() end

function _update()
  local f = frame()
  if f == 0 then
    rec(btn(BTN_A)); rec(btnp(BTN_A, -1)); rec(btnr(BTN_A)); rec(btn(BTN_LEFT)); rec(btnp(BTN_RIGHT, -1))
    rec(btnp(BTN_A, 1, 2)); rec(btnp(BTN_LEFT, 1, 2)); rec(btnp(BTN_RIGHT, 1, 2))
    srand(7); rec(rndi(1000)); rec(rndi(1000)); rec(rndi(1)); rec(rndi(0)); do local h = 0 for i, n in ipairs{'sound', 'music', 'save', 'algo', 'mouse'} do if has(n) then h = h + (1 << (i - 1)) end end rec(h) end
    rec(set_fps(61)); rec(set_fps(60)); rec(frame())
    sfx(SFX); tone(440, 100, WAVE_SQ50, 200)
    rec(tone_at(2, 660, 60, WAVE_SQ25, 150)); rec(sfx_at(3, SFX)); rec(tone_at(0, 330, 50, WAVE_TRI, 120))
    local last
    for _ = 1, 40 do last = tone_at(5, 220, 30, WAVE_SAW, 100) end
    rec(last); snd_clear(); rec(tone_at(1, 880, 40, WAVE_SQ12, 160)); rec(sfx_at(2, SFX))
    rec(save_put(100, "hello") and 0 or -1)
    rec(save_get(100, 5) == "hello")
    rec(save_get(5000, 4) == nil and -1 or 0)
    rec(save_put(4094, "abcd") and 0 or -1); rec(save_put(5000, "x") == nil and -1 or 0)
    rec(#lang()); rec(-1)
    rec(PCM_RING); rec(PCM_RATE); rec(pcm_free()); rec(pcm_push(string.pack("<i2i2i2", 1000, -2000, 3000) .. "x")); rec(pcm_free()); rec(pcm_push("")); rec(pcm_square(440, 10)); rec(pcm_free()); rec(pcm_square(0, 5, 64, 50)); rec(pcm_square(1000, 0, 64, 50)); rec(pcm_free())
    rec(set_scale(2)); rec(width()); rec(height())
    rec(set_scale(1)); rec(width()); rec(height())
    rec(set_scale(9))
    rec(invert(0)); rec(invert(5)); rec(invert(1)); rec(invert(1))     -- The last invert call sets 1, the setting of this program, because the screen hash depends on it.
    hints({A = "jump high", q = "x", lr = "move"}, "pin"); rec(0); rec(-1); rec(0)
    clip(0, 0, 1, 1); rec(text_scaled("W", 0, 0, 0)); rec(text_scaled("W", 0, 0, 99)); clip_reset()
    rec(music_begin(120, 0)); rec(music_inst(0, SFX)); rec(music_mml(0, "o4 l8 cde")); rec(music_note(1, 100, 440, 200, 255)); rec(music_go()); rec(music_pause(true) and 1 or 0); rec(music_playing() and 1 or 0); rec(music_pause(false) and 1 or 0)
    rec(music_module("not a module", 0))
    music_reg(1, 50, 330, 200); music_vol(-1, 200); music_mute(1, false); music_mute(1, true); music_tempo(100); rec(music_pos() >= 0 and 1 or 0); rec(music_playing() and 1 or 0)
    voice_stop(7); wave_table(0, "0123456789abcdef"); music_stop(); rec(music_pause(true) and 1 or 0)
    tm1 = timer_start(2, 0); tm2 = timer_start(1, 1); rec(tm1); rec(tm2); rec(timer_start(9, 0) > tm2)
    timer_cancel(timer_start(7, 0)); timer_cancel(tm1 + 1000); rec(timer_next())
  elseif f == 1 then
    rec(timer_next() == tm2); rec(timer_next())
    timer_clear(); rec(timer_next())
    rec(btn(BTN_A)); rec(btnr(BTN_A)); rec(btn(BTN_LEFT)); rec(btnp(BTN_LEFT, -1))
    rec(btnp(BTN_A, 1, 2)); rec(btnp(BTN_LEFT, 1, 2))
    rec(box_hash())
    rec(geom_hash())
    rec(xform_hash())
    rec(sort_hash())
    rec(dlist_hash())
    rec(pic_hash())
  end
end

function _draw()
  cls(0); color(7); pattern(0)
  psetc(5, 5, 7); psetc(6, 5, 7); psetc(6, 5, 0); pset(8, 5, 7)
  line(10, 10, 100, 40); hline(10, 90, 50)
  rect(10, 60, 49, 79); rectfill(60, 60, 99, 79); rect_wh(110, 60, 40, 20); rectfill_wh(160, 60, 40, 20)
  circ(150, 40, 20); circfill(150, 100, 15)
  pattern(2); rectfill(200, 20, 249, 49)
  pattern(7); fillp_opaque(1); rectfill(260, 20, 309, 49); fillp_opaque(0); pattern(0)
  camera(5, 5); rect(0, 150, 29, 179); camera(0, 0)
  clip(300, 100, 40, 40); rectfill(280, 90, 379, 189); clip_reset()
  blit(SPRITE, 8, 8, 20, 100, 0)
  blit(SPRITE, 8, 8, 40, 100, BLIT_FLIP_X | BLIT_FLIP_Y)
  blit(SPRITE, 4, 8, 60, 100, BLIT_ROT_90 | BLIT_OPAQUE)
  local w1 = print("Hello Привет", 10, 200)
  local w2 = text_scaled(LONG, 0, 220, 1)
  local w3 = text_scaled("Hi", 300, 10, 3)
  local w4 = text_scaled("A\nBC", 350, 150, 2)
  local f1 = font(1); local w5 = print("Привет ⒶⒷ", 10, 170); local f2 = font(2); local w6 = print("Привет ⒶⒷ", 150, 170); local f3 = font(9); local w7 = text_width("Hello")
  font(0)
  tri(330, 60, 360, 60, 345, 90); trifill(365, 60, 395, 60, 380, 90); poly(PTS); poly(PTS3, false); polyfill(PTS)
  rspr(DIAMOND, 345, 120, 0.125, {2, 1.5}); rspr(DIAMOND_OPAQUE, 380, 120, -0.0625)
  local dm1 = drawmode(DRAW_XOR); rectfill(340, 100, 390, 115); local dm2 = drawmode(DRAW_PAPER); line(335, 108, 395, 108); local dm3 = drawmode(DRAW_INK); local dm4 = drawmode(9)
  local dz1 = dither(0.5) * 16; rectfill(20, 130, 60, 150); local dz2 = dither() * 16; dither(0.25); blit(SPRITE, 8, 8, 70, 135, 0); circfill(100, 140, 8); dither()
  local tb1 = select(2, textbox(TXT, 5, 25, 140, ALIGN_CENTER)); local tb2 = textbox_size(TXT, 140)
  local tb3 = select(2, textbox(TXT2, 150, 190, 100, ALIGN_RIGHT)); local ts1 = textstep(5); local tw1 = text_width("abc"); print("stepped", 150, 130); local ts2 = textstep(0)
  local to1 = text_outline("Outline", 300, 190); local bi1 = button_icon(BTN_A, 300, 205); local bi2 = button_icon("dpad", bi1 + 2, 205)
  local so1 = sprite_outline(1); blit(SPRITE, 8, 8, 200, 130, 0); local so2 = sprite_outline(0); blit(SPRITE, 8, 8, 220, 130, 0)
  clip(250, 140, 140, 90); local tr1 = terrain(TH, TM, 16, TP, TC); local tr2 = terrain(TH, TM, 16, TP, TC, nil, 0); local pl1 = planet(GH, GM, TP, TC); clip_reset()
  clip(250, 140, 140, 90); local gv1 = gridview(GCELL, GMAT, 6, TP, GPORT, GC); clip_reset()
  clip(120, 160, 110, 70); local gv2 = gridview(GCELL, GMAT, 6, TP, GPORT, GC2, GTEX, GPAN, GSEEN); clip_reset()
  local gk, gn = 0, 0
  for i = 0, 35 do gn = gn + GSEEN[i] * (i + 1) end
  for y = 160, 229, 3 do for x = 120, 229, 3 do gk = (gk * 31 + pget(x, y)) & 0xffffffff end end
  local gr1, gr2, _, _, _, _, _, _, _, _ = grid_ray(GCELL, GMAT, 6, GPORT, 2.5, 3, 1.5, 0, -1, 0, 100)
  local gout = array(16, "f32"); grid_ray(GCELL, GMAT, 6, GPORT, 2.5, 3, 1.5, 0, -1, 0, 100, gout)
  local gq1, gq2, gq3, gq4, _, _, _, _, _, gq5 = grid_ray(GCELL, GMAT, 6, GPORT, 1.5, 2.5, 1.5, 1, 0, 0, 100, nil, GPAN)
  local gt = {portal_transform(GCELL, GMAT, 6, GPORT, 0, false, 0, 2.5, 3, 1.5)}
  local gp = {grid_project(GCELL, GMAT, 6, GPORT, GC, 0, 2.5, 1.5, 1)}
  if frame() == 1 then
    rec(so1); rec(so2); rec(tr1 or 0); rec(tr2 or 0); rec(pl1 or 0); rec(terrain_top(300)); rec(terrain_top(100)); rec(terrain_dist(300)); rec(terrain_dist(100))
    rec(dm1); rec(dm2); rec(dm3); rec(dm4); rec(dz1); rec(dz2); rec(tb1); rec(tb2); rec(tb3); rec(ts1); rec(tw1); rec(ts2); rec(to1); rec(bi1); rec(bi2)
    rec(pget(5, 5)); rec(pget(6, 5)); rec(pget(10, 10)); rec(pget(80, 50)); rec(pget(0, 0))
    rec(pget(150, 20)); rec(pget(150, 100)); rec(pget(310, 110)); rec(pget(290, 110)); rec(pget(23, 100))
    rec(w1); rec(w2); rec(text_width("Hello")); rec(text_width(LONG)); rec(text_width("")); rec(w3); rec(w4)
    rec(f1); rec(w5); rec(f2); rec(w6); rec(f3); rec(w7); rec(font(0)); rec(text_width("Hello"))
    rec(pget(310, 18)); rec(rndi(1000)); rec(rndi(1000))
    rec(gv1 or 0); rec(gv2 or 0); rec(gk & 0x7fffffff); rec(gn); rec(gr1 ~= 0 and 1 or 0); rec(q3(gr2)); rec(q3(gout[10])); rec(q3(gout[11])); rec(gq1 ~= 0 and 1 or 0); rec(gq1); rec(q3(gq2)); rec(gq3); rec(q3(gq5)); rec(0); rec(q3(gt[1])); rec(q3(gt[2])); rec(q3(gt[3])); rec(q3(gt[4])); rec(1); rec(q3(gp[1])); rec(q3(gp[2])); rec(q3(gp[3]))
    for i = 0, 11 do rec(pget(260 + i * 10, 150 + i * 6)) end
  elseif frame() == 2 then
    R[254] = kbd_open("Name?", "ab", 5, KBD_UPPER) and 0 or -1; R[255] = kbd_open("again") and 0 or -1; R[256] = kbd() == nil and -1 or 0
    local t = {}
    for i = 1, 256 do t[i] = R[i] or 0 end
    save_put(0, string.pack("<" .. string.rep("i4", 256), table.unpack(t)))
  end
end
