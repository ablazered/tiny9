LINES = 24
COLS = 80
CW, CH = 5, 10
OX, OY = 0, 0

function newwin(h, w, y, x)
  local win = { h = h, w = w, by = y, bx = x, cy = 0, cx = 0, so = false, ch = {}, at = {}, df = {}, dirty = {} }
  for i = 0, h * w - 1 do win.ch[i] = 32; win.at[i] = false end
  return win
end
function delwin(win) end
stdscr = newwin(LINES, COLS, 0, 0)
curscr = newwin(LINES, COLS, 0, 0)
curscr.chg = {}; curscr.chf = {}
hw = nil
ovl = { ch = {}, at = {}, on = false }

local function touch(win, i) if not win.df[i] then win.df[i] = true; win.dirty[#win.dirty + 1] = i end end
function touchwin(win) win.dirty = {}; win.df = {}; for i = 0, win.h * win.w - 1 do touch(win, i) end end
local function mark(i) if not curscr.chf[i] then curscr.chf[i] = true; curscr.chg[#curscr.chg + 1] = i end end

function wmove(win, y, x) win.cy = y; win.cx = x end
function move(y, x) wmove(stdscr, y, x) end
function getyx(win) return win.cy, win.cx end
function wclrtoeol(win)
  local y = win.cy
  for x = win.cx, win.w - 1 do
    local i = y * win.w + x
    if win.ch[i] ~= 32 or win.at[i] then win.ch[i] = 32; win.at[i] = false; touch(win, i) end
  end
end
function clrtoeol() wclrtoeol(stdscr) end
function waddch(win, c)
  if c == 8 then if win.cx > 0 then win.cx = win.cx - 1 end return end
  if c == 10 then wclrtoeol(win); win.cy = win.cy + 1; win.cx = 0; return end
  if c == 13 then win.cx = 0; return end
  if win.cy >= win.h or win.cy < 0 or win.cx >= win.w then return end
  local i = win.cy * win.w + win.cx
  if win.ch[i] ~= c or win.at[i] ~= win.so then win.ch[i] = c; win.at[i] = win.so; touch(win, i) end
  win.cx = win.cx + 1
  if win.cx >= win.w then win.cx = 0; win.cy = win.cy + 1 end
end
function addch(c) waddch(stdscr, c) end
function mvaddch(y, x, c) wmove(stdscr, y, x); waddch(stdscr, c) end
function mvwaddch(win, y, x, c) wmove(win, y, x); waddch(win, c) end
function waddstr(win, s) for k = 1, #s do waddch(win, s:byte(k)) end end
function addstr(s) waddstr(stdscr, s) end
function mvaddstr(y, x, s) wmove(stdscr, y, x); waddstr(stdscr, s) end
function mvwaddstr(win, y, x, s) wmove(win, y, x); waddstr(win, s) end
function printw(f, ...) waddstr(stdscr, sprintf(f, ...)) end
function wprintw(win, f, ...) waddstr(win, sprintf(f, ...)) end
function mvprintw(y, x, f, ...) wmove(stdscr, y, x); waddstr(stdscr, sprintf(f, ...)) end
function mvwprintw(win, y, x, f, ...) wmove(win, y, x); waddstr(win, sprintf(f, ...)) end
function winch(win) return win.ch[win.cy * win.w + win.cx] end
function inch() return winch(stdscr) end
function mvinch(y, x) wmove(stdscr, y, x); return winch(stdscr) end
function mvwinch(win, y, x) wmove(win, y, x); return winch(win) end
function wstandout(win) win.so = true end
function wstandend(win) win.so = false end
function standout() stdscr.so = true end
function standend() stdscr.so = false end
function werase(win) for i = 0, win.h * win.w - 1 do if win.ch[i] ~= 32 or win.at[i] then win.ch[i] = 32; win.at[i] = false; touch(win, i) end end; win.cy = 0; win.cx = 0 end
function erase() werase(stdscr) end
function wclear(win) werase(win); touchwin(win) end
function clear() wclear(stdscr) end
function clearok(win, f) if win == curscr and f then curscr.redraw = true elseif f then touchwin(win) end end
function leaveok(win, f) end
function idlok(win, f) end
function overwrite(src, dst)
  for i = 0, src.h * src.w - 1 do
    if dst.ch[i] ~= src.ch[i] or dst.at[i] ~= src.at[i] then dst.ch[i] = src.ch[i]; dst.at[i] = src.at[i]; touch(dst, i) end
  end
end

function wrefresh(win)
  if win == curscr then curscr.redraw = false; for i = 0, LINES * COLS - 1 do mark(i) end; return end
  local d = win.dirty
  win.dirty = {}; win.df = {}
  local cc, ca = curscr.ch, curscr.at
  for k = 1, #d do
    local i = d[k]
    local y, x = i // win.w + win.by, i % win.w + win.bx
    if y < LINES and x < COLS then
      local j = y * COLS + x
      if cc[j] ~= win.ch[i] or ca[j] ~= win.at[i] then cc[j] = win.ch[i]; ca[j] = win.at[i]; mark(j) end
    end
  end
end
function refresh() wrefresh(stdscr) end

local FONT3 = {0,8338,45,24445,15838,21157,27306,18,17556,5265,2728,1488,40960,448,8192,4772,11114,29850,29347,14499,18925,14543,31694,9383,31727,14831,
  1040,5136,17492,3640,5393,8355,25455,23530,15083,25166,15211,29391,4815,27470,23533,29847,11044,23277,29257,23549,24573,31599,4843,28522,23275,14478,
  9367,31597,9581,24557,23213,9389,29351,12875,18569,26918,42,229376,17,31640,15049,25200,27556,25552,9684,118128,23241,9346,88324,22249,29843,23544,
  23384,11088,47960,158576,4720,14576,25786,27496,12136,32616,21672,118120,30648,25814,74898,13715,408}   -- Codes 32..126. Bit r * 3 + k is row r, column k.
function term_layout()
  local sw, sh = width(), height()
  local big = sw >= COLS * 5 and sh >= LINES * 10
  CW, CH = big and 5 or 4, big and (sh >= LINES * 12 and 12 or 10) or 7
  OX, OY = (sw - COLS * CW) // 2, (sh - LINES * CH) // 2
  sheet(1, 16 * CW, 6 * CH, CW, CH)
  target(1); cls(0)
  for i = 0, 94 do
    local tx, ty = (i % 16) * CW, (i // 16) * CH
    if big then
      font(0); print(string.char(32 + i), tx, ty + (CH - 10) // 2, 7)
    else
      for b = 0, 17 do if FONT3[i + 1] >> b & 1 == 1 then pset(tx + b % 3, ty + b // 3, 7) end end
    end
  end
  if big then                                        -- The font(0) glyphs for '.' and ':' are small crosses that look too much like the door '+'.
    for _, c in ipairs({ 46, 58 }) do
      local tx, ty = ((c - 32) % 16) * CW, ((c - 32) // 16) * CH
      rectfill(tx, ty, tx + CW - 1, ty + CH - 1, 0)
      local d = (CH - 10) // 2
      rectfill(tx + 2, ty + 7 + d, tx + 3, ty + 8 + d, 7)
      if c == 58 then rectfill(tx + 2, ty + 3 + d, tx + 3, ty + 4 + d, 7) end
    end
  end
  target()
  font_sheet(1, 32)
end
function term_surround()
  local sw, sh, gw, gh = width(), height(), COLS * CW, LINES * CH
  if CW < 5 or (OX == 0 and OY == 0) then return end
  color(7); pattern(2); fillp_opaque(1)
  rectfill_wh(0, 0, sw, OY); rectfill_wh(0, OY + gh, sw, sh - OY - gh)
  rectfill_wh(0, OY, OX, gh); rectfill_wh(OX + gw, OY, sw - OX - gw, gh)
  pattern(0); fillp_opaque(0)
end
local shown = {}
local ASCII = {}
for c = 0, 255 do ASCII[c] = string.char(c >= 32 and c < 127 and c or 63) end
function ovl_set(i, c, a) ovl.ch[i] = c; ovl.at[i] = a; mark(i) end
function ovl_clear() for i in pairs(ovl.ch) do ovl.ch[i] = nil; ovl.at[i] = nil; mark(i) end end
function term_draw()
  local chg = curscr.chg
  if #chg == 0 then return end
  curscr.chg = {}; curscr.chf = {}
  local rows = {}
  for k = 1, #chg do rows[chg[k] // COLS] = true end
  for y = 0, LINES - 1 do
    if rows[y] then
      local ink, inv, key, any = {}, {}, {}, false
      for x = 0, COLS - 1 do
        local i = y * COLS + x
        local c, a = ovl.ch[i], ovl.at[i]
        if c == nil then c = curscr.ch[i]; a = curscr.at[i] end
        local g = ASCII[c]
        if a then ink[x + 1], inv[x + 1], any = " ", g, true else ink[x + 1], inv[x + 1] = g, " " end
        key[x + 1] = a and "\1" or " "
      end
      local t, m = table.concat(ink), table.concat(key)
      local s = t .. m .. (any and table.concat(inv) or "")
      if shown[y] ~= s then
        shown[y] = s
        local py = OY + y * CH
        color(0); rectfill_wh(OX, py, COLS * CW, CH)
        if any then
          local x = m:find("\1", 1, true)
          while x do
            local e = m:find(" ", x, true) or COLS + 1
            color(7); rectfill_wh(OX + (x - 1) * CW, py, (e - x) * CW, CH)
            x = m:find("\1", e, true)
          end
          color(0); print(table.concat(inv), OX, py)
        end
        color(7); print(t, OX, py)
      end
    end
  end
end
function term_text()
  local rows = {}
  for y = 0, LINES - 1 do
    local r = {}
    for x = 0, COLS - 1 do local c = ovl.ch[y * COLS + x] or curscr.ch[y * COLS + x]; r[#r + 1] = string.char(c >= 32 and c < 127 and c or 63) end
    rows[#rows + 1] = table.concat(r)
  end
  return table.concat(rows, "\n")
end
