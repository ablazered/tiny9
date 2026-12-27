local WSPR = { [0] = SP.wheel0, SP.wheel1, SP.wheel2, SP.wheel3 }
local ICON_SP = {}
for i = 1, 16 do ICON_SP[i] = SP[ICONS[i]] end
local function draw_wheel(a)
  put(WSPR[(a + 3) & 3], 128, 154)
  for i = 0, 15 do
    local o = WHEEL_OFS[((a + 2 * i) & 31) + 1]
    put(ICON_SP[i + 1], o % 640, o // 640)
  end
  put("arrow", 235, 191)
end
local BRICK_SP = { SP.brick1, SP.brick2, SP.brick3 }
local function draw_board()
  for k = 0, 4 do fill(120, 15 + 20 * k, 400, 1) end
  for m = 0, 25 do fill(120 + 16 * m, 15, 1, 81) end
  local ls = letters_of(STAGE_NAMES[V.stage])
  local x0 = 125 + 12 * 16 - ((#ls >>> 1) << 4)
  for i, ch in ipairs(ls) do txt(ch, X(x0 + 16 * (i - 1)) + 2, Y(78) - 1) end
end
local function color_bg()
  local function band(y, h, c) cfill(0, Y(y), 400, max(1, Y(y + h) - Y(y)), c) end
  cfill(0, 0, 400, Y(0), 3); band(0, 10, 3); band(10, 2, 8); band(12, 96, 1); band(108, 2, 8); band(110, 240, 7); band(331, 1, 8)
  for r = 0, 2 do
    for c = 0, 11 do cblit(BRICK_SP[V.bricks[r * 12 + c]], X(c * 52 + 5), Y(r * 31 + 15)) end
  end
  cblit(SP.lamp, X(69), Y(3)); cblit(SP.lamp, X(559), Y(3))
  cblit(SP.wall_l, 0, Y(25)); cblit(SP.wall_r, X(600), Y(25))
  cfill(X(120), Y(15), 251, Y(96) - Y(15), 7)
  draw_board()
end
local function draw_bg()
  fill(0, 0, 640, 10, 3); fill(0, 10, 640, 98); fill(0, 108, 640, 2); fill(0, 331, 640, 1)
  for r = 0, 2 do
    for c = 0, 11 do put(BRICK_SP[V.bricks[r * 12 + c]], c * 52 + 5, r * 31 + 15) end
  end
  put("lamp", 69, 3); put("lamp", 559, 3)
  fill(0, 111, 640, 238, 8)
  put("wall_l", 0, 25); put("wall_r", 600, 25)
  fill(114, 11, 412, 90, -1); fill(115, 12, 410, 1); fill(115, 98, 410, 1); fill(115, 12, 1, 87); fill(524, 12, 1, 87)
  fill(120, 15, 400, 80, -1)
  draw_board()
  if TT then color_bg() end
end
local function draw_word()
  local w = V.word
  if not w then return end
  local y0 = Y(35) + 1
  local h = Y(55) - y0
  for i, ch in ipairs(w.l) do
    local x = V.wx + 16 * (i - 1)
    local x0 = X(x - 1) + 1
    local cw = X(x + 15) - x0
    local cx = x0 + cw // 2
    if V.typing then pfill(x0, y0, cw, h, -1, 7)
    elseif w.open[i] then pfill(x0, y0, cw, h, -1, 7); txt(ch, cx - 3, y0 + 1)
    else pfill(x0, y0, cw, h, 2, 8) end
  end
end
local function draw_strip()
  local y0 = Y(332)
  pfill(0, y0, 400, 1)
  for i = 0, 32 do pfill(min(399, X(i * 20)), y0, 1, 11) end
  for i = 0, 31 do
    local v, x = V.strip[i] or 0, i * 20
    local x0 = X(x) + 1
    local w, h = X(x + 20) - x0, 10
    local cx = X(x) + 3
    if v == 0 then
      pfill(x0, y0 + 1, w, h, -1)
      if TT then cblit(SP.lb0, x0 - 1, y0) end
      txt(ALPHABET[i], cx, y0 + 1)
    elseif v == 1 then pfill(x0, y0 + 1, w, h); txt(ALPHABET[i], cx, y0 + 1, 0)
    elseif v < 4 then pfill(x0, y0 + 1, w, h, 4)
    else pfill(x0, y0 + 1, w, h, 8) end
    if v > 3 then cfill(x0 - 1, y0, w + 1, 11, 7) elseif v > 0 and TT then cblit(SP["lb" .. v], x0 - 1, y0) end
  end
end
local function draw_yak()
  put("yak_base", 480, 172)
  put(V.yb == "pas" and "yak_pas" or "yak_act", 511, 173)
  if V.ye then put(V.ye == "open" and "eyes_open" or "eyes_close", 532, V.ey) end
end
local function draw_bubble()
  local b, s = V.bub, SP.bubble
  if not b then return end
  local bx, by = (VIEW.vs and 384 or 400) - s.w, Y(142)
  blitO(s, bx, by)
  ctxt(b[1], bx + s.w // 2, by); ctxt(b[2], bx + s.w // 2, by + 9)
end
local function draw_seat(k)
  local p, S = PL[k], SEAT[k + 1]
  if V.anim and V.anim.k == k then put(V.anim.spr, S.sx, S.sy)
  elseif p.spr and p.vis and k > 0 then put(p.spr, S.sx, S.sy) end
  if p.lbl then
    local x0, y0 = X(S.lx), Y(S.ly) - (k > 0 and 5 or 0)     -- The two lower plates are drawn 5 rows higher to leave two rows of paper between each plate and the letter strip.
    rectfill(x0 - 1, y0 - 1, (x0 - 1) + 69, (y0 - 1) + 22); color(0); rectfill(x0, y0, x0 + 67, y0 + 20); color(7)
    cfill(x0, y0, 68, 21, 7)
    local cx = x0 + 34
    if p.capvis ~= false then ctxt(S.cap, cx, y0 + 1) end
    if p.nshow then ctxt(p.name, cx, y0 + 11) end
  end
  local m = p.money                                        -- money is nil (not drawn yet), "candy", "pile" or a table of coins during the count.
  if V.dec and V.dk == k then m = nil end
  if m == "candy" then put("snik", S.mx, S.my)
  elseif m then
    if type(m) == "table" then for _, c in ipairs(m) do put("money", S.mx + c[1], S.my + c[2]) end
    else
      put("money", S.mx, S.my)
      local s = tostring(p.score)
      local tx, ty = X(S.mx) + SP.money.w // 2 - text_width(s) // 2, Y(S.my + 4)
      if TT then
        for d = 0, 8 do txt(s, tx + d % 3 - 1, ty + d // 3 - 1) end
        txt(s, tx, ty, 0)
      else
        color(0); rectfill_wh(tx - 1, ty, text_width(s) + 2, 9); color(7)
        print(s, tx, ty)
      end
    end
  end
end
local function draw_boxes()
  local bx = V.bx
  if not bx then return end
  if bx.clip then vclip(X(bx.clip[1]), Y(bx.clip[2]), X(bx.clip[1] + bx.clip[3]) - X(bx.clip[1]), Y(bx.clip[2] + bx.clip[4]) - Y(bx.clip[2])) end
  for _, it in ipairs(bx.items) do put(it[1], it[2], it[3]) end
  clip()
end
local function draw_decision()
  local d = V.dec
  if not d then return end
  local k = V.dk
  local S = SEAT[k + 1]
  local gx, by = k == 2 and 198 or X(S.mx - 24), Y(S.my) + 2
  local pw, py = 89, by - 25
  color(7); rectfill_wh(gx, py, pw, 24); color(0); rectfill_wh(gx + 1, py + 1, pw - 2, 22); color(7)
  cfill(gx + 1, py + 1, pw - 2, 22, 7)
  pfill(gx, by, 87, SP.snik.h, -1, 7); blitS(SP.snik, gx, by); blitS(SP.snik, gx + 45, by)
  for r = 1, 2 do
    local l, rt = d[r]:match("^(%S+)%s+(%S+)$")
    local lw, rw = text_width(l), text_width(rt)
    txt(l, gx + 23 - lw // 2, py + 2 + (r - 1) * 10)
    txt(rt, min(gx + 66 - rw // 2, gx + pw - 1 - rw), py + 2 + (r - 1) * 10)
  end
end
local function draw_stage_view()
  if V.scr == "stage" then
    draw_bg(); draw_word(); draw_yak(); draw_strip()
    if V.anim and V.anim.k == 0 then put(V.anim.spr, SEAT[1].sx, SEAT[1].sy)
    elseif PL[0].spr and PL[0].vis then put(PL[0].spr, SEAT[1].sx, SEAT[1].sy) end
    draw_wheel(V.wheel)
    draw_seat(0); draw_seat(1); draw_seat(2)
  else
    cfill(0, 0, 400, 228, 7)
    put("logo_pole", 10, 10); put("logo_chudes", 200, 10); draw_yak()
    local p = PL[V.pk]
    if V.scr == "prize" and p and p.spr then
      if V.etext then dither(0.5) end
      put(V.anim and V.anim.spr or p.spr, SEAT[V.pk + 1].sx, SEAT[V.pk + 1].sy)
      dither()
    end
  end
  draw_boxes()
  if V.etext then
    for _, l in ipairs(V.etext) do
      local beside = V.slide and l[3] < 210
      local room = beside and scene_w() - 120 or scene_w()
      local cx = (beside and l[2] + text_width(l[1]) // 2 > room) and room // 2 or l[2]
      if text_width(l[1]) > room then textstep(text_width(l[1]) * 5 // 6 <= room and 5 or 4) end
      otxt(l[1], cx - text_width(l[1]) // 2, l[3])
      textstep()
    end
  end
  if V.slide then
    vclip(0, 0, 400, Y(V.slide.clip))
    V.slide.fn(V.slide.y)
    clip()
  end
  if V.as then put(V.as[1], V.as[2], 25) end
  if V.pb then
    local S = SEAT[V.pb[1] + 1]
    blitO(SP.bubble2, X(S.bx), Y(S.by))
    ctxt(V.pb[2], X(S.bx) + SP.bubble2.w // 2, Y(S.by) + (SP.bubble2.h - 10) // 2)
  end
  draw_bubble()
  draw_decision()
  if V.hand then local hx, hy = hand_xy(); put("hand", hx, hy) end
end
