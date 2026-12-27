local TT = {}
local COVER = sprite(COVER_ROWS)
function title_scene()
  ride_reset(SEED, LIDS[1])
  TT.cx = TX[3]
  TT.cached = false
  music()
end

function title_dirty() TT.cached = false end

function title_draw()
  if TT.cached then
    sheet(1) sspr(0, 0, SCREEN_W, SCREEN_H, 0, 0) sheet(0)
    title_text()
    return
  end
  local ax, ay = COVER_AT[1], COVER_AT[2]
  local fx = ax + COVER_FEET[1]
  local sy = ay + COVER_FEET[2]
  s = 0.45
  camx = TT.cx - (fx - 150) / s
  camy = ground(TT.cx) - (sy + 10 - 120) / s
  draw_world(75 * 60, 120 * 60, 300, true)
  title_lid(fx, sy)
  sprite_outline(true) spr(COVER, ax, ay) sprite_outline(false)
  font(2)
  local t = GAME_NAME:upper()
  local w = text_width(t) * 3
  rectfill(SCREEN_W - w - 32, 8, SCREEN_W - 14, 80, 0)
  text_outline(t, SCREEN_W - w - 24, 14, 7, 3, 3)
  font(0)
  sheet(1, SCREEN_W, SCREEN_H) grab(1, 0, 0, 0, 0, SCREEN_W, SCREEN_H) sheet(0)
  TT.cached = true
  title_text()
end

function title_text()
  local n, nw = lids_open(), wears_open()
  local x0 = SCREEN_W - 22 - math.max(text_width("◄ Cookie tin lid ►"), text_width("Nest level 10: 0/3 goals"))
  local rows = 2 + (n > 1 and 1 or 0) + (nw > 0 and 1 or 0)
  rectfill(x0, 78, SCREEN_W - 14, 78 + rows * 18, 0)
  local function right(t, y) print(t, SCREEN_W - 19 - text_width(t), y, 7) end
  local y = 82
  right("Nest level " .. SAVE.level .. ": " .. goals_done() .. "/" .. (valve_open() and 2 or 3) .. " goals", y)
  y += 18
  if n > 1 then
    right("◄ " .. LIDS[math.min(ST.lid_pick, n)].name .. " ►", y)
    y += 18
  end
  if nw > 0 then
    local w = math.min(SAVE.wear, nw)
    right("▲ " .. (w > 0 and WEARS[w] or "Nothing to wear") .. " ▼", y)
    y += 18
  end
  if T % 45 < 30 then right("Press Ⓐ", y) end
  if ST.reset_ask then
    local w = text_width("Erase all progress?") + 16
    local x = (SCREEN_W - w) // 2
    rectfill(x, 96, x + w, 132, 0) rect(x, 96, x + w, 132, 7)
    print("Erase all progress?", x + 8, 102, 7)
    print("Ⓐ yes   Ⓑ no", x + 8, 118, 7)
  end
end


function title_lid(cx, y)
  local rx, ry, rim = 40, 6, 3
  ovalfill(cx - rx + 10, y - ry + rim + 3, cx + rx + 14, y + ry + rim + 5, 7)
  ovalfill(cx - rx - 2, y - ry - 2, cx + rx + 2, y + ry + rim + 1, 0)
  oval(cx - rx - 3, y - ry - 3, cx + rx + 3, y + ry + rim + 2, 7)
  ovalfill(cx - rx, y - ry + rim, cx + rx, y + ry + rim, 7)
  rectfill(cx - rx, y, cx + rx, y + rim, 7)
  ovalfill(cx - rx, y - ry, cx + rx, y + ry, 0) oval(cx - rx, y - ry, cx + rx, y + ry, 7)
  line(cx - rx * 0.62, y + ry + 1, cx - rx * 0.2, y + ry + 2, 0)
end


