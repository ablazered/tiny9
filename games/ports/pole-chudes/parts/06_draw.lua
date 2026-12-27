-- Drawing helpers. DOS 640x350 positions and sizes are scaled by 5/8 (plus 9 rows) into a 400x228 1-bit scene. Sprites are pre-shrunk.
local OY = 9
VIEW = { sw = width(), sh = height(), dx = 0, dy = 0 }
VIEW.vs = VIEW.sw < 400 or VIEW.sh < 228
if not VIEW.vs then VIEW.dx = (VIEW.sw - 400) // 2; VIEW.dy = (VIEW.sh - 228) // 2 end
local function vclip(x, y, w, h) clip(x + VIEW.dx, y + VIEW.dy, w, h) end   -- clip() takes screen pixels. The camera does not move the clip rectangle.
local V = { scr = "stage", yb = "pas", ye = "open", ey = 209, wheel = 0, strip = {}, bricks = {}, stage = 1 }
-- The prize and end screens span 394 of the 400 columns, so narrow screens use a layout width of 384 to avoid cutting them off.
local function scene_w() return VIEW.vs and (V.scr == "prize" or V.scr == "end") and 384 or 400 end
local function X(x) return (x * scene_w() + 320) // 640 end
local function Y(y) return (y * 5 + 4) // 8 + OY end
local PL = {}                                              -- Seats 0..2. spr is the sprite name, nil when the player is out.
local H = { mode = "dec", ofs = 0, min = 0, max = 0, step = 1 }
-- Real colors mode lays EGA colors over the 1-bit scene. Text drawn later is black or white on the colors.
local TT = false
local EGA = { [0] = 0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa5500, 0xffaaaa, 0xffaa55, 0xaaaaaa, 0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff }
local CPAL, CDATA, CFLAT = {}, {}, nil
local RUN = { [0] = 1, 2, 3, 5, 12 }
local function cpal(t)
  if not CPAL[t] then
    local e = {}
    for i = 0, 255 do e[i + 1] = string.pack("<I4", (EGA[i] or 0) | (i == t and 0x1000000 or 0)) end
    CPAL[t] = table.concat(e)
  end
  return CPAL[t]
end
local PIECE = {}
for v = 0, 79 do PIECE[string.char(v < 57 and 35 + v or 36 + v)] = string.rep(string.char(v // 5), RUN[v % 5]) end
local COL = {}
for n, c in pairs(SC) do COL[SP[n]] = c end
local function cblit(s, sx, sy)
  local c = COL[s]
  if not c then return end
  CDATA[s] = CDATA[s] or c[2]:gsub(".", PIECE)
  blit_pal(CDATA[s], s.w, s.h, s.w, sx, sy, cpal(c[1]), PAL_BPP8 | PAL_COLOR)
end
local function cfill(x0, y0, ww, hh, c)
  if not TT or ww < 1 then return end
  CFLAT = CFLAT or string.rep("\0", 120 * 16)
  local p = string.pack("<I4I4I4I4", EGA[c], 0, 0, 0)
  for k = 0, hh - 1, 16 do blit_pal(CFLAT, min(480, ww), min(16, hh - k), 120, x0, y0 + k, p, PAL_BPP2 | PAL_COLOR) end
end
-- Units are console pixels. c: color in Real colors mode (nil: as drawn). pat: nil is solid ink, -1 paper, 2..8 engine pattern (4 gray, 3 dark gray).
local function pfill(x0, y0, ww, hh, pat, c)
  if pat == -1 then color(0); rectfill_wh(x0, y0, ww, hh); color(7)
  elseif pat then color(7); pattern(pat); fillp_opaque(1); rectfill_wh(x0, y0, ww, hh); pattern(0); fillp_opaque(0)
  else color(7); rectfill_wh(x0, y0, ww, hh) end
  if c then cfill(x0, y0, ww, hh, c) end
end
local function fill(x, y, w, h, pat, c)
  local x0, y0 = X(x), Y(y)
  pfill(x0, y0, max(1, X(x + w) - x0), max(1, Y(y + h) - y0), pat, c)
end
local function outline(s, sx, sy)
  color(7)
  for k = 0, 3 do blit(s.m or s.b, s.w, s.h, sx + (k == 0 and -1 or k == 1 and 1 or 0), sy + (k == 2 and -1 or k == 3 and 1 or 0), 0) end
end
local OUTLINE = {}                                          -- Light figures get an ink outline to stay visible on the paper background.
for _, n in ipairs({ "player", "p_choose_l", "p_left", "p_choose_r", "p_right", "as_stay", "as_m1", "as_m2", "as_m3", "c_ia", "c_carlsen", "c_owl",
  "c_rabbit", "c_pyat", "c_vinny", "c_freken", "c_bagira", "box_closed", "box_open", "box_money" }) do OUTLINE[SP[n]] = true end
local function blitS(s, sx, sy)
  if s.m then
    if OUTLINE[s] then outline(s, sx, sy) end
    color(0); blit(s.m, s.w, s.h, sx, sy, 0); color(7); blit(s.b, s.w, s.h, sx, sy, 0)
  else color(7); blit(s.b, s.w, s.h, sx, sy, BLIT_OPAQUE) end
  if TT then cblit(s, sx, sy) end
end
local function blitO(s, sx, sy)
  outline(s, sx, sy)
  color(0); blit(s.m or s.b, s.w, s.h, sx, sy, 0); color(7)
  if TT then cblit(s, sx, sy) end
end
local function put(name, x, y)
  blitS(type(name) == "table" and name or SP[name], X(x), Y(y))
end
local function txt(s, x, y, c)
  color(7 * (c or 1)); print(s, x, y); color(7)
end
local function ctxt(s, cx, y, c) txt(s, cx - text_width(s) // 2, y, c) end
local function otxt(s, x, y)
  color(7); text_outline(s, x, y)
end
local function hand_xy()
  if H.mode == "strip" then return H.ofs * 20, 314
  elseif H.mode == "word" then return V.wx + H.ofs * 16, 12 end
end
