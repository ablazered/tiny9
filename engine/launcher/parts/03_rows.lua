local function rule(x, y, w)
  for i = 0, w - 1, 2 do pset(x + i, y) end
end

-- Shortens a group name to two or more whole words if possible, because the first word alone can name something else.
local function short_name(name, maxw)
  if text_width(name) <= maxw then return name end
  local words = {}
  for w in name:gmatch("%S+") do words[#words + 1] = w end
  for n = #words - 1, 2, -1 do
    local s = table.concat(words, " ", 1, n)
    if text_width(s) <= maxw and cell_count(words[n]) > 2 then return s end
  end
  return text_fit(name, maxw)
end

local function row(x, y, w, label, icon, sel, active, right)
  local inv = sel and active
  if inv then rectfill_wh(x, y, w, L.lrh) color(0) elseif sel then rect_wh(x, y, w, L.lrh) end
  local tx = x + 3
  if icon then
    if inv then drawmode("xor") end
    spr(icon, tx + (16 - icon.w) // 2, y + (L.lrh - icon.h) // 2)
    drawmode("ink")
    tx = tx + 20
  end
  local ty = y + (L.lrh - FH) // 2
  local room = x + w - 3 - tx
  if right then
    local rw = text_width(right)
    print(right, x + w - 3 - rw, ty)
    room = room - rw - L.fw
  end
  print(ellipsize(label, math.max(room, L.fw)), tx, ty)
  color(7)
end

local function column(x, w, n, sel, draw_row, y0, h)
  y0, h = y0 or 0, h or L.h
  local vis = math.max(h // L.lrh, 1)
  local first = sel and clamp(sel - 2, 1, math.max(n - vis + 1, 1)) or 1
  local ww = n > vis and w - 3 or w
  for i = first, math.min(n, first + vis - 1) do draw_row(i, x, y0 + (i - first) * L.lrh, ww) end
  if n > vis then
    local bh = vis * L.lrh
    dither(0.4); rectfill_wh(x + w - 2, y0, 2, bh); dither(1)
    local th = math.max(6, bh * vis // n)
    rectfill_wh(x + w - 2, y0 + (bh - th) * (first - 1) // math.max(n - vis, 1), 2, th)
  end
end

local function fit_words(s, maxw)
  local t = text_fit(s, maxw)
  if t == s then return s end
  local head = t:sub(1, -4)
  if s:sub(#head + 1, #head + 1) ~= " " then head = head:match("^(.*%S)%s+%S*$") or head end
  return head .. "…"
end

local function para(lines, x, y, maxl, cols)
  for i = 1, math.min(#lines, maxl) do
    local s = lines[i]
    if i == maxl and #lines > maxl then s = fit_words(s .. "…", cols * L.fw) end
    print(s, x, y)
    y = y + L.fh + 1
  end
  return y
end

local function name_lines(name, cols, maxl)
  local lines = name:find(" ") and wrap_text(name, cols) or { name }
  if #lines == 1 and cell_count(name) > cols then
    local head, rest = cut_cells(name, cols)
    local p = head:match(".*()[_%-%.]")
    if p and p > 1 then head, rest = name:sub(1, p), name:sub(p + 1) end
    lines = { head, rest }
  end
  if #lines > maxl then
    lines[maxl] = lines[maxl] .. "…"
    for i = #lines, maxl + 1, -1 do lines[i] = nil end
  end
  for i, s in ipairs(lines) do if cell_count(s) > cols then lines[i] = text_fit(s, cols * text_width("0")) end end
  return lines
end
