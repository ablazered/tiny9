local FH = 10
local L = {}

local function clamp(v, lo, hi) return v < lo and lo or v > hi and hi or v end

local function geom()
  local w, h = width(), height()
  local fw = text_width("0")
  local compact = h < 110
  local g = { w = w, h = h, fw = fw, fh = FH, compact = compact }
  g.pad = compact and 2 or clamp(w // 40, 4, 12)
  g.cols = (w - 2 * g.pad) // fw
  g.rh = compact and FH or FH + 2
  g.title_h = compact and FH + 1 or 22
  g.body_y = g.title_h + (compact and 1 or 4)
  g.bar_h = FH + (compact and 2 or 6)
  g.one = w < 200
  g.lrh = g.one and FH + (compact and 0 or 2) or 18          -- 18 = 16 px icon and a pixel above and below
  g.rw = w * 36 // 100
  g.left = w - g.rw - 1
  g.nw = clamp(g.left * 38 // 100, 9 * fw + 12, 14 * fw + 12)
  g.gw = g.one and w or g.left * 58 // 100
  L = g
end

local function ellipsize(s, maxw, sc)
  return text_fit(s, maxw // (sc or 1))
end

-- a Chinese or Japanese character counts as two cells
local function cell_count(s) return text_width(s) // text_width("0") end

local function cut_cells(word, cols)
  local used = 0
  for p, c in utf8.codes(word) do
    local w = cell_count(utf8.char(c))
    if used + w > cols and p > 1 then return word:sub(1, p - 1), word:sub(p) end
    used = used + w
  end
  return word, ""
end

local function wrap_text(s, cols)
  local out = {}
  cols = math.max(cols, 1)
  for para in (s .. "\n"):gmatch("(.-)\n") do
    local line, n = "", 0
    for word in para:gmatch("%S+") do
      local wn = cell_count(word)
      while wn > cols do
        if n > 0 then out[#out + 1] = line; line, n = "", 0 end
        local head, rest = cut_cells(word, cols)
        out[#out + 1] = head
        word, wn = rest, cell_count(rest)
      end
      if n == 0 then line, n = word, wn
      elseif n + 1 + wn > cols then out[#out + 1] = line; line, n = word, wn
      else line, n = line .. " " .. word, n + 1 + wn end
    end
    out[#out + 1] = line
  end
  return out
end
