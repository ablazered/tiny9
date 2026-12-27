local CO, ENTROPY, played, KEYT = nil, 0, false, 0
local function game()
  splash(played)
  played = true
  V.slide, V.etext, V.bub, V.pb, V.bx, V.keep = nil, nil, nil, nil, nil, false
  srand((NOW // 1 + ENTROPY) / 4096)
  for i = 0, 35 do V.bricks[i] = rand(3) + 1 end
  new_chars()
  S.charid, S.sector, S.winner, S.stage = 0, 0, 3, 0
  for k = 0, 2 do PL[k] = { spr = nil, name = "", score = 0, human = false } end
  repeat
    stage_setup(); presentation(); select_word()
    if play_stage() then end
    adware()
    S.stage = S.stage + 1
  until S.stage > 7
  endgame()
end
function _init()
  for k = 0, 2 do PL[k] = { spr = nil, name = "", score = 0, human = false } end
  top_load()
  CO = cocreate(function() while true do game() end end)
end
local function poll()
  for _, b in ipairs({ A, B, START, LEFT, RIGHT, UP, DOWN }) do
    if btnp(b, -1) then ENTROPY = (ENTROPY * 31 + frame() + 17) % 1000003 end
  end
  if btnp(A, 30, 8) then KEY, KEYT = true, NOW end
  if KEY and not btn(A) and NOW - KEYT >= 120 then KEY = false end
  if btnp(START, -1) then ENT = true end
  if btnr(START) then ENT = false end
  if H.on then
    if btnp(LEFT, 12, 4) then H.ofs = max(H.min, H.ofs - H.step) end
    if btnp(RIGHT, 12, 4) then H.ofs = min(H.max, H.ofs + H.step) end
  end
end
local HINTS = {
  ["splash-help"] = { LR = "игроки", A = "начать" },
  decide = { LR = "выбор", A = "выбрать" }, ["box-pick"] = { LR = "выбор", A = "выбрать" }, ["prize-ask"] = { LR = "выбор", A = "выбрать" },
  pick = { LR = "буква", A = "назвать" }, plus = { LR = "буква", A = "открыть" },
}
local HINT_DEFAULT = { A = "дальше" }
local function show_hints() hints(HINTS[V.phase] or HINT_DEFAULT) end
function _update60()
  NOW = NOW + FMS
  poll()
  show_hints()
  if CO then
    local ok, err = coresume(CO)
    if not ok then CO = nil; error(err, 0) end
  end
  aud_pump()
end
-- An unchanged scene is not repainted, so the signature must cover everything that draw_stage_view reads.
local SIG, last_sig = {}, nil
local function scene_sig()
  local n = 0
  local function add(x)
    n = n + 1
    local t = type(x)
    SIG[n] = (t == "string" or t == "number") and x or tostring(x)
  end
  add(V.scr); add(V.stage); add(V.wheel); add(V.yb); add(V.ye); add(V.ey); add(V.pk); add(V.dk); add(H.ofs); add(H.mode)
  add(V.hand); add(V.wx); add(TT)
  if V.bub then add(V.bub[1]); add(V.bub[2]) end
  if V.pb then add(V.pb[1]); add(V.pb[2]) end
  if V.anim then add(V.anim.k); add(V.anim.spr) end
  if V.dec then add(V.dec[1]); add(V.dec[2]) end
  if V.as then add(V.as[1]); add(V.as[2]) end
  if V.slide then add(V.slide.y); add(V.slide.clip) end
  if V.etext then add(#V.etext); add(V.etext[1][1]) end
  if V.bx then
    for _, it in ipairs(V.bx.items) do add(it[1]); add(it[2]); add(it[3]) end
    add(V.bx.clip and V.bx.clip[2])
  end
  for i = 0, 31 do add(V.strip[i]) end
  if V.word then
    for i, ch in ipairs(V.word.l) do add(V.word.open[i] and 1 or 0) end
  end
  add(V.typing)
  for k = 0, 2 do
    local p = PL[k]
    add(p.spr); add(p.vis); add(p.lbl); add(p.capvis); add(p.name); add(p.nshow); add(p.score)
    local m = p.money
    add(type(m) == "table" and #m or m)
  end
  return table.concat(SIG, "|", 1, n)
end
local function surround()                                   -- The caller sets the camera, so this function draws in scene coordinates.
  local dx, dy = VIEW.dx, VIEW.dy
  if dx == 0 and dy == 0 then return end
  local w, h = VIEW.sw, VIEW.sh
  pfill(-dx, -dy, w, dy, 2, 0); pfill(-dx, 228, w, h - 228 - dy, 2, 0)
  pfill(-dx, 0, dx, 228, 2, 0); pfill(400, 0, w - 400 - dx, 228, 2, 0)
end
local function paint()
  if V.keep then
    last_sig = nil
    if V.once then cls(0); surround(); if V.scr ~= "splash" then draw_stage_view() end; V.once = false end
    local q = V.q
    V.q = {}
    color(7)
    for _, f in ipairs(q) do f() end
    return
  end
  local s
  if not NO_SKIP then
    s = scene_sig()
    if s == last_sig then return end
    last_sig = nil
  end
  cls(0); color(7); surround()
  draw_stage_view()
  last_sig = s
end
-- On a screen lower than the scene (384x156), the window shows bands of rows from the 400x228 scene, stacked from the top.
local LOW = { spin = true, sector = true, turn = true, ["box-rise"] = true, ["box-closed"] = true, ["box-pick"] = true, ["box-result"] = true,
  decide = true, ["prize-ask"] = true, rain = true, adware = true, ["after-ad"] = true, ["prize-text"] = true, ["end"] = true, top8 = true }
local STRIP = { pick = true, plus = true }
local SPLASH_Y = { ["splash-grid"] = 22, ["splash-logo"] = 22, ["splash-title"] = 22 }
local WX = { decide = 0, ["prize-ask"] = 0, ["box-pick"] = 0, ["box-closed"] = 0, adware = 16, ["after-ad"] = 16 }
local WIN = { y = 0, x = 8, shown = nil, t = 0 }
local function present(painted)
  local sw, sh = VIEW.sw, VIEW.sh
  local room, bands, want = 228 - sh, nil, 0
  if STRIP[V.phase] and H.mode ~= "word" then bands = { 0, sh - 14, 214, 14 }
  elseif V.phase == "splash-help" then bands = { 0, 22, 50, sh - 54, 196, 32 }
  elseif LOW[V.phase] then want = room
  elseif SPLASH_Y[V.phase] then WIN.y = SPLASH_Y[V.phase]; want = WIN.y
  elseif V.scr ~= "stage" or (V.phase or ""):sub(1, 6) == "splash" then
    WIN.t = WIN.t + 1
    local t = WIN.t % (240 + 8 * room)
    want = t < 120 and 0 or t < 120 + 4 * room and (t - 120) // 4 or t < 240 + 4 * room and room or room - (t - 240 - 4 * room) // 4
    WIN.y = want
  end
  WIN.y = V.scr ~= "stage" and want or WIN.y + max(-12, min(12, want - WIN.y))
  local wx = (H.on and H.mode == "strip") and (H.ofs < 16 and 0 or 16) or scene_w() < 400 and 0 or WX[V.phase] or 8
  WIN.x = WIN.x + max(-2, min(2, wx - WIN.x))
  bands = bands or { WIN.y, sh }
  local key = table.concat(bands, ",") .. "/" .. WIN.x
  if not painted and key == WIN.shown then return end
  WIN.shown = key
  local x0 = (sw - 384) // 2
  color(0); rectfill_wh(0, 0, sw, sh); color(7)
  sheet(1)
  local y = 0
  for i = 1, #bands, 2 do
    if bands[i] == 214 then sspr(0, 214, 400, 14, x0, y, 384, 14)   -- The letter strip is scaled from 400 to 384 columns to keep all 32 letters and the hand in view.
    else sspr(WIN.x, bands[i], 384, bands[i + 1], x0, y) end
    y = y + bands[i + 1]
  end
  sheet(0)
end
if VIEW.vs then sheet(1, 400, 228) end
function _draw()
  local t = realcolors()
  if t ~= TT then
    TT = t
    if V.keep and V.scr == "splash" and V.all then V.once = true; V.q = table.pack(table.unpack(V.all)) end
  end
  if VIEW.vs then
    target(1)
    local before = last_sig
    local was_keep = V.keep
    paint()
    target()
    present(was_keep or last_sig ~= before or last_sig == nil)
  else
    camera(-VIEW.dx, -VIEW.dy)
    paint()
    camera()
  end
end
