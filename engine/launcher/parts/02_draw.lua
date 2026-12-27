local function centered(s, y)
  s = ellipsize(s, L.w - 2)
  print(s, (L.w - text_width(s)) // 2, y)
end

local function confirm() return btnp(BTN_A, -1) or btnp(BTN_START, -1) end

-- A new press at either end of the list wraps around. A held button stops at the end.
local function list_step(i, n)
  if btnp(BTN_DOWN, 12, 4) then return i < n and i + 1 or btnp(BTN_DOWN, -1) and 1 or i end
  if btnp(BTN_UP, 12, 4) then return i > 1 and i - 1 or btnp(BTN_UP, -1) and n or i end
  return i
end

local function keys(t) hints(t, "pin") end

local function bar(y, h) rectfill_wh(L.pad // 2, y, L.w - L.pad // 2 * 2, h) end

local function title_bar(s, right)
  local rw = right and text_width(right) + L.fw or 0
  if L.compact then
    rectfill_wh(0, 0, L.w, L.fh + 1); color(0)
    if right then print(right, L.w - text_width(right) - 1, 1) end
    print(ellipsize(s, L.w - 2 - rw), 1, 1)
    color(7)
  else
    if right then print(right, L.w - L.pad - text_width(right), 6) end
    font(2)
    print(ellipsize(s, L.w - 2 * L.pad - rw), L.pad, 2)
    font(0)
    hline(0, L.w - 1, L.title_h - 2)
  end
end

local function body(lines, st, y0, bottom)
  local per = math.max((bottom - y0) // L.rh, 1)
  local n = math.max(1, (#lines + per - 1) // per)
  st.pg = math.min(math.max(st.pg or 0, 0), n - 1)
  st.n = n
  for i = 1, per do
    local s = lines[st.pg * per + i]
    if not s then break end
    print(s, L.pad, y0 + (i - 1) * L.rh)
  end
end

local function page_keys(st)
  local n = st.n or 1
  if btnp(BTN_DOWN, 12, 3) then st.pg = math.min((st.pg or 0) + 1, n - 1) end
  if btnp(BTN_UP, 12, 3) then st.pg = math.max((st.pg or 0) - 1, 0) end
end

local function page_mark(st)
  return (st.n or 1) > 1 and ((st.pg or 0) + 1) .. "/" .. st.n or nil
end

local function lines_of(texts)
  local out = {}
  for _, t in ipairs(texts) do for _, ln in ipairs(wrap_text(t, L.cols)) do out[#out + 1] = ln end end
  return out
end

-- Returns the first row of the message. The screen body ends above that row.
local function question(msg, ask)
  local lines = lines_of({ msg })
  local by = L.h - (ask and L.bar_h or 0)
  if ask then
    bar(by, L.bar_h); color(0)
    centered(ask, by + (L.bar_h - L.fh) // 2)
    color(7)
  end
  local top = by - #lines * L.fh - 1
  for i, ln in ipairs(lines) do centered(ln, top + (i - 1) * L.fh) end
  return top
end
