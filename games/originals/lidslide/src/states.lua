T = 0
ST = {state = "title", day = 0, day_full = 0, msg = nil, msg_t = 0, end_t = 0, leveled = nil, lid_pick = 1}
DAY_START = 120 * 60
local function village_daylight(n) return math.max(10, 30 - 5 * math.max(0, n - 4)) * 60 end
held = false

local function menus(ride)
  if ride then menuitem(2, "End ride", function() ST.end_asked = true end) menuitem(3)
  else menuitem(2, "Reset progress", function() ST.reset_ask = ST.state == "title" end) menuitem(3) end
end
local function reset_progress()
  for i = 0, 13 do dset(i, 0) end
  for k in pairs(GOALS) do if k > LEVELS then GOALS[k] = nil end end   -- Goals after level 10 are based on the records, so a reset removes them.
  save_load()
  ST.lid_pick = 1
  title_dirty()
end

TEACH = {on = false}
local function teach_update(press)
  if not TEACH.on then return end
  if RUN.good >= 3 then
    TEACH.on = false
    ST.goal_card = 200
    return
  end
  local want
  if C.air then want = predict_good() == "bad"
  else want = ground_slope(C.x + C.vx * 6) > 0.02 end
  TEACH.t = (TEACH.t or 0) + 1
  if want ~= TEACH.want and TEACH.t > 20 then TEACH.want, TEACH.t = want, 0 end
  TEACH.ok = press == TEACH.want
end
local function teach_draw()
  if not TEACH.on or ST.state ~= "ride" then return end
  local t = TEACH.want and "hold Ⓐ" or "let go"
  local x, y = to_screen(C.x, C.y)
  local w = text_width(t) + 9
  x = mid(4, x - w // 2, SCREEN_W - w - 4)
  y = max(34, y - 44)
  rectfill(x - 1, y - 1, x + w, y + 14, 0)
  if TEACH.ok then rect(x, y, x + w - 1, y + 13, 7) else rectfill(x, y, x + w - 1, y + 13, 7) end
  print(t, x + 5, y + 3, TEACH.ok and 7 or 0)
end

local function start_ride()
  menus(true)
  local lid = LIDS[math.min(ST.lid_pick, lids_open())]
  WEAR = math.min(SAVE.wear, wears_open())
  ride_reset(SEED + SAVE.rides * 7919, lid)
  camera_update(true)
  ST.state, ST.day, ST.day_full, ST.msg, ST.msg_t, ST.end_t, ST.leveled = "ride", DAY_START, DAY_START, nil, 0, 0, nil
  ST.land, ST.newland, ST.queue, ST.msg_hold = 1, nil, {}, nil
  goals_start(false)
  SAVE.rides += 1 save_write()
  invert(false)
  music(data("ride.xm"), true)
  TEACH.on, TEACH.want, TEACH.t = SAVE.streak < 3 and SAVE.level == 1 and not BOT, true, 0
  ST.goal_card = TEACH.on and 0 or 200
end

function _init()
  set_fps(60)
  menuitem(1, "Goals", function() ST.goals_open, ST.goals_t = true, 0 end)
  firs_init()
  save_load()
  ST.lid_pick = math.min(SAVE.lid, lids_open())
  ride_reset(SEED, LIDS[1])
  title_scene()
  menus(false)
end

local function message(t, frames, ticked, hold)
  ST.msg, ST.msg_t, ST.msg_tick, ST.msg_hold = t, frames or 150, ticked, hold
end
local function say(t, frames, ticked, hold)
  if ST.msg_t > 0 and ST.msg_hold then ST.queue[#ST.queue + 1] = {t, frames, ticked, hold}
  else message(t, frames, ticked, hold) end
end

local function end_ride(early)
  ST.early = early
  ST.state, ST.end_t = "end", 0
  music_stop(1500)
  local d = meters(C.x)
  ST.new_best = d > SAVE.best
  if d > SAVE.best then SAVE.best = d end
  if RUN.best_streak > SAVE.streak then SAVE.streak = RUN.best_streak end
  local l = land_at(C.x)
  if l > SAVE.land then SAVE.land = l end
  ST.leveled = level_up() or ST.leveled
  save_write()
  if BOT then
    LOG = LOG or {}
    LOG[#LOG + 1] = (string.format("played %.0f min ride %d lvl %d min %.1f m %d vill %d land %d good %d bad %d best %d accel %.2f air %.2f v %.1f falls %d wires %d tails %d roofs %d chasms %d jumps %d badsec %s",
      (PLAYED or 0) / 3600, SAVE.rides, SAVE.level, RUN.frames / 3600, meters(C.x), RUN.villages, land_at(C.x), RUN.good, RUN.bad, RUN.best_streak,
      RUN.accel / RUN.frames, RUN.airtime / RUN.frames, RUN.speed_sum / RUN.frames, RUN.falls, RUN.wires, RUN.tails, RUN.roofs,
      RUN.chasms, RUN.jumps, table.concat(RUN.badsec, ",")))
  end
  invert(false)
end

function _update60()
  T += 1
  if ST.end_asked then
    ST.end_asked = false
    if ST.state == "ride" or ST.state == "dusk" then end_ride(true) end
  end
  if ST.goals_open then
    ST.goals_t += 1
    if ST.goals_t > 10 and (btnp(BTN_A) or btnp(BTN_B)) then ST.goals_open = false end
    return
  end
  if ST.state == "title" then
    if ST.reset_ask then
      if btnp(BTN_A) then reset_progress() ST.reset_ask = false sfx("blip")
      elseif btnp(BTN_B) then ST.reset_ask = false end
      return
    end
    local n = lids_open()
    if n > 1 then
      if btnp(BTN_LEFT) then ST.lid_pick = (ST.lid_pick - 2) % n + 1 sfx("blip") title_dirty() end
      if btnp(BTN_RIGHT) then ST.lid_pick = ST.lid_pick % n + 1 sfx("blip") title_dirty() end
      SAVE.lid = ST.lid_pick
    end
    local nw = wears_open()
    if nw > 0 then
      if btnp(BTN_UP) then SAVE.wear = (SAVE.wear + 1) % (nw + 1) sfx("blip") end
      if btnp(BTN_DOWN) then SAVE.wear = (SAVE.wear - 1) % (nw + 1) sfx("blip") end
      SAVE.wear = math.min(SAVE.wear, nw)
    end
    if (btnp(BTN_A) or btnp(BTN_B) or BOT) and T > 20 then save_write() start_ride() end
    return
  end
  if ST.state == "end" then
    ST.end_t += 1
    if ST.end_t > 60 and (btnp(BTN_A) or btnp(BTN_B) or (BOT and ST.end_t > 120)) then
      ST.state, T = "title", 0
      title_scene()
      menus(false)
    end
    return
  end
  for _ = 1, FAST or 1 do if ST.state == "ride" or ST.state == "dusk" then ride_update() end end
end

function ride_update()
  local press
  if BOT == 5 then
    local mins = (PLAYED or 0) / 3600
    press = bot_press(mins < 30 and 4 or mins < 90 and 3 or mins < 150 and 2 or 1)
    PLAYED = (PLAYED or 0) + 1
  elseif BOT then press = bot_press(BOT) else press = btn(BTN_A) or btn(BTN_B) end
  if ST.state == "dusk" then press = false end
  if REC and press ~= REC.last then
    if press then REC.from = frame() + 1 else REC[#REC + 1] = REC.from .. "-" .. frame() .. " a" end
    REC.last = press
  end
  if press and not held and C.air and C.t_air <= PH.COYOTE and C.vy < 0 and not C.over then C.vy = 0 end
  held = press
  ride_step(press)
  teach_update(press)
  terrain_extend(C.x + 9000)
  if not FAST then camera_update(false) end
  if not FAST then pose_update(press) end
  local nv = villages_before(C.x)
  if nv > RUN.villages then
    RUN.villages = nv
    ST.day += village_daylight(nv)
    ST.day_full = math.max(ST.day_full, ST.day)
    say("Village " .. nv)
    jingle("level")
  end
  local l = land_at(C.x)
  if l ~= ST.land then
    ST.land = l RUN.land = l
    if l > SAVE.land then
      SAVE.land, ST.newland = l, l
      save_write()
      say(LANDS[l].name .. ": " .. LANDS[l].hint, 240, false, true)
      jingle("win")
    else
      say(LANDS[l].name)
    end
  end
  local g = goals_check()
  if g then
    say(GOALS[SAVE.level][g][3], 90, true) jingle("pickup")
    if goals_done() == 3 then
      local r = level_open()
      ST.leveled = r
      goals_start(true)
      local t = "Nest level " .. SAVE.level
      if type(r) == "table" then t = t .. ": " .. (r.lid and "new lid " .. r.lid.name or "new " .. WEARS[r.wear]:lower()) end
      ST.queue[#ST.queue + 1] = {t, 240, false, true}
      ST.goal_card = 200
      jingle("level")
    end
  end
  if ST.msg_t > 0 then ST.msg_t -= 1
  elseif #ST.queue > 0 then message(table.unpack(table.remove(ST.queue, 1)))
  elseif ST.goal_card > 0 then ST.goal_card -= 1 end
  if not FAST then invert(land_at(C.x) == 6) end
  if ST.state == "ride" then
    ST.day -= 1
    if ST.day < 20 * 60 and ST.day % 60 == 0 then sfx("blip") end
    if ST.day <= 0 then ST.state, ST.dusk = "dusk", 150 end
  elseif ST.state == "dusk" then
    ST.dusk -= 1
    if ST.dusk <= 0 then end_ride() end
  end
end

-- The "center" option of print is not used: `tiny9 check` measures such text from its x position and reports the text as cut off.
local function centered(t, y, c)
  print(t, (SCREEN_W - text_width(t)) // 2, y, c or 7)
end
local function boxed(t, y)
  local w = text_width(t)
  rectfill((SCREEN_W - w) // 2 - 4, y - 3, (SCREEN_W + w) // 2 + 3, y + 10, 0)
  centered(t, y, 7)
end

local function paper_text(t, x, y) rectfill(x - 2, y - 2, x + text_width(t) + 1, y + 8, 0) print(t, x, y, 7) end
local HUDT = {}
local function hud()
  if T % 10 == 0 or not HUDT.v then
    HUDT.v = "► village " .. meters(village_ahead(C.x) - C.x) .. " m"
    local i = goal_focus()
    if i then
      local g, c = GOALS[SAVE.level][i], goal_counter(i, true)
      HUDT.g = g[3] .. (c and "  " .. c:match("^%S+") or "")
    else HUDT.g = nil end
  end
  local dots = ""
  for i = 1, 3 do dots = dots .. (i <= RUN.streak % 3 and "●" or "○") end
  paper_text(dots, 4, 4)
  if C.tail > 0 then
    local x = 8 + text_width(dots)
    paper_text("wind", x, 4)
    x += text_width("wind") + 4
    rectfill(x - 1, 3, x + 41, 11, 0) rect(x, 4, x + 40, 10, 7)
    rectfill(x + 1, 5, x + 1 + 38 * C.tail / C.tailt, 9, 7)
  end
  local bw, bx = 100, (SCREEN_W - 100) // 2
  local f = math.max(0, ST.day) / math.max(1, ST.day_full)
  rectfill(bx - 2, 2, bx + bw + 2, 12, 0)
  rect(bx, 4, bx + bw, 10, 7)
  if ST.day > 20 * 60 or (T // 15) % 2 == 0 then rectfill(bx + 1, 5, bx + 1 + (bw - 2) * f, 9, 7) end
  circ(bx + 1 + (bw - 2) * f, 7, 3, 7) circfill(bx + 1 + (bw - 2) * f, 7, 2, 0)
  paper_text(HUDT.v, SCREEN_W - 4 - text_width(HUDT.v), 4)
  if HUDT.g and not TEACH.on then paper_text(HUDT.g, SCREEN_W - 4 - text_width(HUDT.g), 16) end
  if ST.msg_t > 0 then
    font(2)
    local t1, t2 = ST.msg, nil
    local tw = ST.msg_tick and 14 or 0
    if text_width(t1) + tw > SCREEN_W - 16 then
      local c = t1:find(": ", 1, true)
      if not c then
        local mid = #t1 // 2
        c = t1:find(" ", mid, true) or t1:find(" ", 1, true)
      end
      if c then t1, t2 = ST.msg:sub(1, c - (ST.msg:sub(c, c) == ":" and 0 or 1)), ST.msg:sub(c + (ST.msg:sub(c, c) == ":" and 2 or 1)) end
      if math.max(text_width(t1), text_width(t2 or "")) + tw > SCREEN_W - 16 then font(0) end
    end
    local lh = font() == 2 and 18 or 12
    local w = math.max(text_width(t1), text_width(t2 or "")) + tw
    local x = (SCREEN_W - w) // 2
    local h = (t2 and 2 or 1) * lh + 2
    rectfill(x - 6, 36, x + w + 5, 38 + h, 0)
    rect(x - 6, 36, x + w + 5, 38 + h, 7)
    if ST.msg_tick then tick(x, 42, 7) x += 14 end
    print(t1, x, 39, 7)
    if t2 then print(t2, x, 39 + lh, 7) end
    font(0)
  elseif ST.goal_card > 0 then
    for i = 1, 3 do
      if not SAVE.done[i] then boxed(GOALS[SAVE.level][i][3], 34 + (i - 1) * 14) end
    end
  end
end

function goals_panel(x, y, w, progress, header)
  local g = GOALS[SAVE.level]
  local top = header and 1 or 0
  rectfill(x, y, x + w - 1, y + 8 + (3 + top) * 13, 0) rect(x, y, x + w - 1, y + 8 + (3 + top) * 13, 7)
  if header then print(goals_title(), x + 6, y + 5, 7) end
  for i = 1, 3 do
    local ly = y + 5 + (i - 1 + top) * 13
    if SAVE.done[i] then tick(x + 6, ly + 1, 7) else rect(x + 7, ly + 1, x + 12, ly + 6, 7) end
    print(g[i][3], x + 18, ly, 7)
    local c = progress and not SAVE.done[i] and goal_counter(i, true)
    if c then print(c:match("^%S+"), x + w - 6, ly, 7, "right") end
  end
end
function goals_title() return "Nest level " .. SAVE.level .. (valve_open() and ": 2 of 3 open the next" or "") end
function goals_width(progress)
  local g, w = GOALS[SAVE.level], text_width(goals_title())
  for i = 1, 3 do w = math.max(w, text_width(g[i][3]) + (progress and 48 or 0)) end
  return w + 24
end

function _draw()
  cls(0)
  if ST.goals_open then
    if ST.state == "title" then title_draw() elseif ST.state == "end" then end_draw() else draw_ride() end
    local w = goals_width(ST.state ~= "end")
    goals_panel((SCREEN_W - w) // 2, 70, w, ST.state ~= "end", true)
    if (T // 30) % 2 == 0 then boxed("Ⓐ back", 145) end
    return
  end
  if ST.state == "title" then title_draw() return end
  if ST.state == "end" then end_draw() return end
  draw_ride()
  hud()
  teach_draw()
end
function draw_ride()
  if land_at(C.x) == 6 then draw_stars() end
  draw_world(ST.state == "dusk" and 0 or ST.day, ST.day_full)
  local x, y = sxy(C.x, C.y)
  local px = s * CROW_LEN
  if not C.air and held and speed() > 9 then spray(x, y, C.pose.ang * 0.3, px / 44) end
  if C.tail > 0 then wind_draw(x, y) end
  draw_crow_pose(x, y, px, C.lid, C.pose)
  fx_draw()
  if ST.state == "dusk" then dither(1 - ST.dusk / 150) rectfill(0, 0, SCREEN_W - 1, SCREEN_H - 1, 7) dither() end
end

function end_draw()
  font(2)
  centered(ST.early and "Ride ended" or "Sunset", 22)
  font(0)
  local d = meters(C.x)
  centered(d .. " m" .. (ST.new_best and "  best!" or "   best " .. SAVE.best .. " m"), 50)
  centered("villages " .. RUN.villages .. "   longest streak " .. RUN.best_streak, 64)
  if ST.newland then centered("New land: " .. LANDS[ST.newland].name, 78) end
  if ST.leveled then
    local L = ST.leveled
    local t = type(L) ~= "table" and ("Nest level " .. SAVE.level) or L.lid and ("New lid: " .. L.lid.name)
              or ("New: " .. WEARS[L.wear]:lower())
    font(2) boxed(t, 92) font(0)
  end
  local w = goals_width(false)
  goals_panel((SCREEN_W - w) // 2, 118, w, false, true)
  if ST.end_t > 60 and (T // 30) % 2 == 0 then centered("Ⓐ", 214) end
end
