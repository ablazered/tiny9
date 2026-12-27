
BLDL, BLDH, BLDQ = {}, {}, {}
add(LOADQ, function()
  for key, lv in pairs(BLD_ROWS) do
    BLDL[key] = {sprite(lv[1]), sprite(lv[2]), sprite(lv[3])}
    local hl = BLD_HALF[key]
    BLDH[key] = {sprite(hl[1]), sprite(hl[2]), sprite(hl[3])}
    local ql = BLD_QUARTER[key]
    BLDQ[key] = {sprite(ql[1]), sprite(ql[2]), sprite(ql[3])}
  end
end)
BLD_LV = {sph = "vab", rwy = "pad"}
function bld_img(key) return BLDL[key][mid(1, fac_lvl(BLD_LV[key] or key), 3)] end
function bld_draw(key, x, y, sc)
  local img = bld_img(key)
  if sc < 0.95 then
    local lv = mid(1, fac_lvl(BLD_LV[key] or key), 3)
    for _, set in ipairs(BLD_SMALL) do
      local h = set[key][lv]
      local s2 = sc * img.w / h.w
      if s2 >= 1 then
        if not pspr(h, x, y, s2, false) then dspr(h, x, y, 0, s2) end
        return
      end
    end
  end
  bspr(img, x, y, sc)
end
BLD_SMALL = {BLDH, BLDQ}
KSCB = {
  {n = "Spaceplane Hangar", s = "sph", x = 70, y = 186, e = -560, z = 220, scenery = true},
  {n = "Vehicle Assembly Building", s = "vab", x = 162, y = 186, e = -160, z = 260, go = function() vab_open("vab") end},
  {n = "Runway", s = "rwy", x = 72, y = 220, scenery = true},
  {n = "Launch Pad", s = "pad", x = 238, y = 220, sc = 0.75, go = function() pad_menu_open() end},
  {n = "Astronaut Complex", s = "ac", x = 112, y = 142, e = -330, z = 560, go = function() screen_open("ac") end},
  {n = "Mission Control", s = "mc", x = 206, y = 142, e = -60, z = 600, go = function() screen_open("mc") end},
  {n = "Administration", s = "adm", x = 268, y = 142, e = 70, z = 650, go = function() screen_open("adm") end},
  {n = "Research and Development", s = "rnd", x = 306, y = 186, e = 150, z = 330, go = function() screen_open("rnd") end},
  {n = "Tracking Station", s = "trk", x = 356, y = 142, e = 280, z = 700, go = function() screen_open("trk") end},
}
ksc_sel = 2
walkers = {}
for i = 1, 5 do add(walkers, {x = rnd(400), y = i % 2 == 0 and 146 or 193, d = rnd(1) < 0.5 and -1 or 1}) end
function ksc_lamp(x, y) line(x, y, x, y - 9, 7) line(x, y - 9, x + 3, y - 9, 7) pset(x + 3, y - 8, 7) end
function ksc_truck(x, y)
  rectfill(x, y - 6, x + 10, y - 2, 0) rect(x, y - 6, x + 10, y - 2, 7) line(x + 2, y - 6, x + 2, y - 2, 7)
  rectfill(x + 11, y - 5, x + 15, y - 2, 7) pset(x + 13, y - 4, 0)
  rectfill(x + 2, y - 1, x + 4, y, 7) rectfill(x + 11, y - 1, x + 13, y, 7)
end
function goto_ksc()
  state = "ksc"
  save_game()
  play_music(nil)
  controls{["left/right"] = "pick building", A = "enter", B = "main menu", Y = "tracking"}
end
function ksc_birds()
  if flight_t % 97 == 0 and rnd(1) < 0.55 then
    local f = 2600 + rnd(900)
    for k = 0, flr(rnd(3)) do sfx{wave = "sq25", freq = f + k * 120, slide = f + 700, ms = 50 + k * 15, vol = 0.12} end
  end
end
function ksc_input()
  ksc_birds()
  if pad_menu then vab_menu_input_generic(pad_menu) return end
  if btnp(BTN_LEFT) then repeat ksc_sel = (ksc_sel - 2) % #KSCB + 1 until not KSCB[ksc_sel].scenery sfx("blip") end
  if btnp(BTN_RIGHT) then repeat ksc_sel = ksc_sel % #KSCB + 1 until not KSCB[ksc_sel].scenery sfx("blip") end
  if btnp(BTN_UP) or btnp(BTN_DOWN) then
    local c = KSCB[ksc_sel]
    local best, bd = nil, 1e9
    for i, b in ipairs(KSCB) do
      local dy = b.y - c.y
      if not b.scenery and ((btnp(BTN_UP) and dy < -10) or (btnp(BTN_DOWN) and dy > 10)) then
        local d = mabs(dy) + mabs(b.x - c.x) * 0.7
        if d < bd then bd, best = d, i end
      end
    end
    if best then ksc_sel = best sfx("blip") end
  end
  if btnp(BTN_A) and not transitioning() then
    local b = KSCB[ksc_sel]
    sfx("select")
    transition("fade", 16, function() b.go() end)
  end
  if btnp(BTN_Y) then transition("fade", 16, function() screen_open("trk") end) end
  if btnp(BTN_B) then transition("fade", 16, function() title_open() end) end
end
function vab_menu_input_generic(m)
  if btnp(BTN_UP) then m.sel = (m.sel - 2) % #m.items + 1 sfx("blip") end
  if btnp(BTN_DOWN) then m.sel = m.sel % #m.items + 1 sfx("blip") end
  if btnp(BTN_A) then local f = m.items[m.sel].f pad_menu = nil f() sfx("select")
  elseif btnp(BTN_B) then pad_menu = nil end
end
function pad_menu_open()
  state = "ksc"
  local it = {}
  if #craft.stack > 0 then add(it, {l = "Launch: " .. craft.name, f = function() vab_launch() end}) end
  for i = 1, 4 do local sc = saved_craft[i] if sc then add(it, {l = sc.name, f = function() craft = craft_copy(sc) auto_stage(craft) vab_launch() end}) end end
  for n in all(STOCK) do add(it, {l = n, f = function() craft = stock_craft(n) vab_launch() end}) end
  pad_menu = {items = it, sel = 1}
end
function draw_ksc()
  cls(0)
  local L, R = -DX // 2, PLAN_W - 1 + DX // 2
  move_to(DX // 2, max(0, DY / 3))
  circ(338, 34, 13, 7) circfill(334, 31, 3, 7) circfill(343, 39, 2, 7) pset(340, 28, 7)
  sprite_outline(true) for i = 0, 2 do spr(CLOUD, (i * 150 + flr(t() * 4)) % (GW + MID_Y) - 80 - DX // 2, 18 + i * 14) end sprite_outline(false)
  move_to(DX // 2, DY)
  local hills = {0, 102, 40, 84, 80, 96, 130, 76, 175, 98, 230, 88, 280, 100, 330, 82, 400, 100}
  local near = {0, 106, 60, 96, 120, 104, 200, 92, 260, 105, 320, 95, 400, 106}
  for _, hs in ipairs({hills, near}) do
    for i = 1, #hs - 3, 2 do
      local x0, y0, x1, y1 = L + hs[i] * GW // PLAN_W, hs[i + 1], L + hs[i + 2] * GW // PLAN_W, hs[i + 3]
      if hs == near then polyfill({x0, y0, x1, y1, x1, 108, x0, 108}, 0) end
      if y1 > y0 then fillp(0x5A5A) polyfill({x0, y0, x1, y1, x1, 108, x0, 108}, 7) fillp() end
      line(x0, y0, x1, y1, 7)
    end
  end
  line(L, 108, R, 108, 7)
  for x = L, R, 16 do line(x + (flr(t() * 6) % 16), 112, x + 6 + (flr(t() * 6) % 16), 112, 7) end
  line(L, 118, R, 118, 7)
  for k = 0, 60 * GW // PLAN_W do local x, y = L + (k * 137) % GW, 122 + (k * 53) % 116 pset(x, y, 7) pset(x + 2, y - 1, 7) pset(x + 4, y, 7) end
  local function road(x0, y0, x1, y1) rectfill(x0, y0, x1, y1, 0) line(x0, y0, x1, y0, 7) line(x0, y1, x1, y1, 7) end
  road(L, 147, R, 152) road(L, 194, R, 201)
  for k = 0, 1 do line(170 + k * 8, 187, 222 + k * 10, 214, 7) end
  for x = L, R, 20 do line(x + 4, 197, x + 9, 197, 7) end
  if not KSC_ORDER then
    KSC_ORDER = {}
    for i = 1, #KSCB do KSC_ORDER[i] = i end
    table.sort(KSC_ORDER, function(a, b) return KSCB[a].y < KSCB[b].y end)
  end
  for _, i in ipairs(KSC_ORDER) do
    local b = KSCB[i]
    local sc = b.sc or 1
    local img = bld_img(b.s)
    local bob = (i == ksc_sel) and -2 + flr(sin(t() * 0.8) * 1.5) or 0
    local hw = img.w * sc / 2
    fillp(0x5A5A) rectfill(b.x + hw - 2, b.y - 3, b.x + hw + 5, b.y, 7) fillp()
    bld_draw(b.s, b.x, b.y - img.h * sc / 2 + bob, sc)
    if b.s == "pad" and craft and #craft.stack > 0 then craft_draw(craft, b.x - 6, b.y - 8 - 60, 60 / 175 * 0.9) end
    if i == ksc_sel then
      local y = b.y - img.h * sc - 12 + flr(sin(t() * 1.2) * 2)
      ringed_draw(trifill, b.x - 4, y, b.x + 4, y, b.x, y + 6, 7)
    end
  end
  for x = 30 - 90 * ((DX // 2 + 89) // 90), R, 90 do ringed_draw(ksc_lamp, x, 193) end
  local tx = (t() * 18) % (GW + 80) - 40 - DX // 2
  ringed_draw(ksc_truck, tx, 200)
  for w in all(walkers) do
    w.x += w.d * 0.3
    if w.x < L - 10 or w.x > R + 11 then w.d = -w.d end
    hspr(flr(t() * 4) % 2 == 0 and EVA or EVA2, w.x, w.y, 0, {w.d * 0.55, 0.55})
  end
  move_to(0, 0)
  local b = KSCB[ksc_sel]
  local w = text_width(b.n) + 10
  local hy = 15
  if not COMPACT then box2(GW // 2 - w / 2, hy, GW // 2 + w / 2, hy + 16) print(b.n, GW // 2 + 5 - w / 2, hy + 4, 7) end
  rectfill(0, 0, GW - 1, 12, 7)
  if COMPACT then
    if gmode == 1 then icon(ICON_F, 4, 3) print(fmoney(funds), 14, 2, 0) end
    if gmode ~= 3 then icon(ICON_S, 70, 3) print(fmt1(sci), 80, 2, 0) end
    print(b.n, GW - 4, 2, 0, "right")
    if pad_menu then draw_menu(pad_menu, 120, 20, 170) end
    return
  end
  if gmode == 1 then icon(ICON_F, 4, 3) print(fmoney(funds), 14, 2, 0) icon(ICON_R, 100, 3) print(flr(rep), 110, 2, 0) end
  if gmode ~= 3 then icon(ICON_S, 160, 3) print(fmt1(sci), 170, 2, 0) end
  print(({"Career", "Science", "Sandbox"})[gmode], GW - 4, 2, 0, "right")
  print("Y" .. flr(ut / 9201600) + 1 .. ", D" .. flr(ut % 9201600 / 21600) + 1, 236 + 4 + DX, 2, 0)
  if pad_menu then draw_menu(pad_menu, MID_Y + DX // 2, 40, 170) end
end
