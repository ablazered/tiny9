-- name: API Tour
-- id: api-tour
-- how: ◄ ► change the page
--   Ⓐ Ⓑ Ⓧ Ⓨ try the page
--   SELECT: list of pages
--   Code shown is code running
-- controls: left/right=page A/B/X/Y=try select=list
-- hints: yes
-- shelf: Examples
--
-- TOUR: a guided walk through the engine. Each page (pages/p_*.lua) is a module with a draw(x, y, w, h, t) function; the lines
-- between "-- >>" and "-- <<" in the module are printed under the demo, read from the same part the tour runs
-- (data("p_text.lua") is the text of the part that require("p_text") ran: one source). The cost in the top right is stat(1),
-- the share of a frame the chip needs, so every page is also a quick check of the engine on the device.
-- Needs a screen of 240 x 168 or more; the pages are laid out for 400 x 240 and 384 x 168.
local NAMES = {"p_text", "p_shapes", "p_sprites", "p_sheets", "p_rspr", "p_modes", "p_fx", "p_music", "p_sfx", "p_saves",
               "p_timers", "p_algo", "p_grid", "p_wolf", "p_terrain", "p_scene", "p_hints"}
local W, H, CH = 400, 240, 10
local pages, code, cur, listing, cost = {}, {}, 1, false, 0

function legend(x, y, ...)                              -- the buttons of a page: "Ⓐ shake", "Ⓑ boom" in a row
  for i, s in ipairs{...} do x = print(s, x, y, 7) + 12 end
end

local function snippet(name)                            -- the marked lines of a part, without their common indent
  local b, lines, on, ind = data(name .. ".lua"), {}, false, 99
  if not b then return lines end
  for l in (b:sub(1, #b) .. "\n"):gmatch("(.-)\n") do
    if l:find("^%s*%-%- >>") then on = true
    elseif l:find("^%s*%-%- <<") then on = false
    elseif on then add(lines, l) end
  end
  for l in all(lines) do if l:find("%S") then ind = min(ind, #l:match("^ *")) end end
  for i, l in ipairs(lines) do
    l = sub(l, ind + 1)
    if text_width(l) > W - 6 then l = l:gsub("%s+%-%- .*$", "") end   -- a comment that does not fit is left out
    lines[i] = l
  end
  return lines
end

local function goto_page(n)
  local old = pages[cur]
  if old.leave then old.leave() end
  cancel_all() fx_clear() music()
  cur = (n - 1) % #pages + 1
  local p = pages[cur]
  p.t, p.hints, p.pin = 0, nil, nil
  if p.enter then p.enter() end
end

function _init()
  W, H = width(), height()
  for i, name in ipairs(NAMES) do
    pages[i] = require(name)
    code[i] = snippet(name)
    pages[i].t = 0
  end
end

function _update()
  cost = cost * 0.9 + stat(1) * 0.1
  local p = pages[cur]
  p.t = p.t + 1
  if btnp(BTN_SELECT) then listing = not listing end
  if listing then
    if btnp(BTN_DOWN) then cur = cur % #pages + 1 end
    if btnp(BTN_UP) then cur = (cur - 2) % #pages + 1 end
    if btnp(BTN_A) then listing = false goto_page(cur) end
    hints{ud = "choose", A = "open", select = "close"}
    return
  end
  if btnp(BTN_RIGHT) then goto_page(cur + 1) elseif btnp(BTN_LEFT) then goto_page(cur - 1) end
  local h = {lr = "page", select = "list"}
  for k, v in pairs(pages[cur].hints or {}) do h[k] = v end
  hints(h, pages[cur].pin and "pin" or nil)
end

local function draw_list()
  print("pages", 2, 1, 7)
  line(0, CH, W - 1, CH, 7)
  for i, p in ipairs(pages) do
    local col, row = (i - 1) // 9, (i - 1) % 9
    print((i == cur and "► " or "  ") .. i .. " " .. p.title, 4 + col * (W // 2), CH + 6 + row * 12, 7)
  end
  print("▲▼ choose, Ⓐ open", 4, H - CH - 2, 7)
end

function _draw()
  cls(0)
  if W < 240 or H < 120 then print("the tour needs a bigger screen", 2, 2, 7) return end
  if listing then draw_list() return end
  local p, lines = pages[cur], code[cur]
  print(cur .. "/" .. #pages .. " " .. p.title, 2, 1, 7)
  local c = flr(cost * 100 + 0.5) .. "%"
  print(c, W - text_width(c) - 2, 1, 7)                  -- frame cost on the chip
  line(0, CH, W - 1, CH, 7)
  local nl = min(#lines, max(4, (H - 70) // CH))         -- code lines that fit under the demo
  local cy = H - nl * CH - 2
  line(0, cy - 3, W - 1, cy - 3, 7)
  for i = 1, nl do print(lines[i], 2, cy + (i - 1) * CH, 7) end
  p.draw(2, CH + 4, W - 4, cy - CH - 9, p.t)
  clip() camera() fillp() drawmode() dither() font(0) sprite_outline(false)   -- a page may leave drawing state behind
end
