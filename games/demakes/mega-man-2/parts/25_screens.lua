-- Screens between stages. Wider screens extend the edges, 168-row screens pack the parts.
local S = {}
E.scr = S
local W, H
local FONT
local pic_name, pic

local function load(name)
  if pic_name ~= name then pic_name, pic = name, data("scr_" .. name .. ".pic"):sub(1, 7680) end
  W, H = width(), height()
end
local function part(sx, sy, w, h, x, y)
  color(7)                                            -- blit draws in the current color, and rectfill changes that color.
  clip(x, y, w, h)
  blit(pic, 256, 240, x - sx, y - sy, BLIT_OPAQUE)
  clip()
end

-- All four sheets hold backgrounds, tiles and sprites, so this loop draws the text without font_sheet.
function S.text(s, x, y, ink)
  FONT = FONT or data("nes.font"):sub(1, 768)
  local m = drawmode(ink and "ink" or "paper")
  color(7)
  for i = 1, #s do
    local c = (s:byte(i) - 32) * 8
    if c > 0 then blit(FONT:sub(c + 1, c + 8), 8, 8, x + i * 8 - 8, y, 0) end
  end
  drawmode(m)
end
local text = S.text

local function cursor(x, y, t) if t & 8 ~= 0 then text(">", x, y) end end

local GLYPH = {
  M = {"1100011", "1110111", "1111111", "1101011", "1100011", "1100011", "1100011"},
  E = {"111111", "110000", "110000", "111110", "110000", "110000", "111111"},
  G = {"011110", "110000", "110000", "110111", "110011", "110011", "011110"},
  A = {"011110", "110011", "110011", "111111", "110011", "110011", "110011"},
  N = {"110011", "111011", "111111", "111111", "110111", "110011", "110011"},
  ["2"] = {"011110", "110011", "000011", "000110", "001100", "011000", "111111"},
}
local function big(s, cx, y, k)
  local w = -k
  for ch in s:gmatch(".") do w = w + (GLYPH[ch] and #GLYPH[ch][1] + 1 or 3) * k end
  local x = cx - w // 2
  for ch in s:gmatch(".") do
    local g = GLYPH[ch]
    for j, bits in ipairs(g or {}) do
      for a, b in bits:gmatch("()1+()") do rectfill(x + (a - 1) * k, y + (j - 1) * k, x + (b - 1) * k - 1, y + j * k - 1, 0) end
    end
    x = x + (g and #g[1] + 1 or 3) * k
  end
end
function S.title(level, t)
  load("title")
  cls(7)
  local ox, oy = (W - 256) // 2, max(0, (H - 240) // 2)
  local short = H < 200
  big("MEGA MAN", ox + 128, short and 8 or oy + 44, 4)
  big("2", ox + 128, short and 48 or oy + 88, 6)
  local ty = short and 108 or oy + 152
  part(40, 152, 100, 52, ox + 40, ty)
  part(152, 108, 104, 132, W - 104, H - 132)
  cursor(ox + 48, ty + (level == 0 and 0 or 16), t)
end

local function wall(ox, oy)
  for y = oy % 16 - 16, H, 16 do
    for x = ox % 16 - 16, W, 256 do part(0, 0, 256, 16, x, y) end
  end
end

function S.menu(row, t)
  load("menu")
  local ox, oy = (W - 256) // 2, (H - 240) // 2
  wall(ox, oy)
  part(80, 80, 112, 64, ox + 80, oy + 80)
  cursor(ox + 88, oy + 96 + row * 16, t)
end

S.GRID = {{2, 1, 3}, {6, -1, 7}, {0, 5, 4}}           -- Stage number by row and column. -1 is Dr. Wily.
local stripes
function S.select(col, row, beaten, t, note)
  load("select")
  if not stripes then
    stripes = {}
    for y = 0, 239 do
      if pic:byte(y * 32 + 1) & 128 == 0 then
        local r = stripes[#stripes]
        if r and r[2] == y - 1 then r[2] = y else stripes[#stripes + 1] = {y, y} end
      end
    end
  end
  cls(7)
  local short = H < 200
  local ox, oy = (W - 256) // 2, (H - 240) // 2
  if not short then
    for _, r in ipairs(stripes) do rectfill(0, oy + r[1], W - 1, oy + r[2], 0) end
    part(0, 0, 256, 240, ox, oy)
  else
    part(72, 16, 112, 9, (W - 112) // 2, 1)
  end
  for r = 0, 2 do
    for c = 0, 2 do
      local x, y = ox + 48 + c * 64, oy + 32 + r * 64
      if short then
        x, y = (W - 384) // 2 + 18 + c * 128, 20 + r * 52
        part(38 + c * 64, 26 + r * 64, 52, 46, x - 10, y - 6)
        part(38 + c * 64, 72 + r * 64, 58, 18, x + 46, y + 8)
      end
      local s = S.GRID[r + 1][c + 1]
      if s >= 0 and beaten(s) then rectfill(x, y, x + 31, y + 31, 7) end
      if r == row and c == col and t & 8 == 0 then
        for i = 0, 1 do for k = 0, 1 do
          local cx, cy = x - 7 + i * 38, y - 7 + k * 38
          rectfill(cx, cy, cx + 7, cy + 7, 7)
          text("*", cx, cy)
        end end
      end
    end
  end
  if note then
    local y = short and 1 or oy + 16
    rectfill(W // 2 - 60, y - 1, W // 2 + 59, y + 8, 7)
    text(note, (W - #note * 8) // 2, y)
  end
end

local BI = {[0] = "metal", "air", "bubble", "quick", "crash", "flash", "heat", "wood"}
local BNAME = {[0] = "METALMAN", "AIRMAN", "BUBBLEMAN", "QUICKMAN", "CRASHMAN", "FLASHMAN", "HEATMAN", "WOODMAN"}
S.INTRO_FLASH, S.INTRO_NAME, S.INTRO_END = 48, 227, 454
local STARS = "\x10\x18\x10\x80\x10\xD0\x14\x40\x18\x90\x28\x78\x30\x20\x30\xF8\x38\xB0\x40\xE8\x98\x90\xA0\x40\xA0\xE8\xB0\x90\xB8\x68\xC0\x18\xC8\x70\xC8\xC0\xD0\xD8\xD8\x60\xD8\xC8"
  .. "\x18\x50\x08\x50\x18\xF8\x20\x08\x20\xA8\x30\x40\x38\xD0\x48\x50\x98\xB8\xA8\x78\xB0\x00\xB8\x28\xC0\xC8" .. "\xD0\x20\xE0\x88\x24\xD0\x34\x88\x3C\x30\x9C\x20\xA4\xD0"
local LAYER = {{21, 0x41 / 256, 1}, {13, 1 + 0x47 / 256, 2}, {7, 4, 3}}
local bi_name, bi
local function boss_frame(stage, step, x, y)
  if bi_name ~= stage then
    bi_name = stage
    local d = data("intro_" .. BI[stage] .. ".bi")
    bi = {n = d:byte(1), dur = d:byte(2), steps = d:byte(3), at = {}, cell = {}}
    for i = 1, bi.steps do bi.at[i] = d:byte(3 + i) end
    for c = 0, bi.n - 1 do
      local o, m = 3 + bi.steps + c * 288, 3 + bi.steps + (bi.n + c) * 288
      bi.cell[c] = {d:sub(o + 1, o + 288), d:sub(m + 1, m + 288)}
    end
  end
  local s = step(bi)
  local c = bi.cell[bi.at[min(s, bi.steps - 1) + 1]]
  color(7)
  local m = drawmode("paper")
  blit(c[2], 48, 48, x - 24, y - 40, 0)
  drawmode(m)
  blit(c[1], 48, 48, x - 24, y - 40, 0)
end
function S.intro(stage, t)
  W, H = width(), height()
  cls(7)
  local ox, oy = (W - 256) // 2, (H - 240) // 2
  rectfill(0, oy + 81, W - 1, oy + 142, 0)
  for _, y in ipairs({82, 84, 137, 139, 141}) do line(0, oy + y, W - 1, oy + y, 7) end
  local u = t - 24
  if u < 0 then return end
  local k = 1
  for _, l in ipairs(LAYER) do
    for _ = 1, l[1] do
      local y, x = STARS:byte(k), (STARS:byte(k + 1) + flr(u * l[2])) % 256
      k = k + 2
      for sx = ox % 256 - 256 + x, W, 256 do rectfill(sx, oy + y + 4, sx + l[3] - 1, oy + y + 3 + l[3], 0) end
    end
  end
  boss_frame(stage, function(b) return u < 75 and (u < 11 and 0 or 1) or 1 + (u - 75) // b.dur end, W // 2, oy + min(0x78, 0x28 + u * 8))
  local n = BNAME[stage]
  text(n:sub(1, max(0, (t + S.INTRO_FLASH - S.INTRO_NAME) // 4 + 1)), W // 2 - #n * 4, oy + 128, true)
end

-- A page is {letter, {line, column, row}...}, with the column counted in letters (14 per line). light means that Dr. Light speaks.
local STEP, START = 8, 24
function S.page_end(page) return START + #page * 14 * STEP end
function S.weaponget(page, t, prompt)
  load(page.light and "light" or "weaponget")
  local short = H < 200
  local ox, oy = (W - 256) // 2, (H - 240) // 2
  wall(ox, oy)
  local px, y1, y2 = ox + 24, oy + 24, oy + 152
  if short then
    y1, y2 = 1, 118
    part(24, 24, 200, 100, px, y1) part(24, 124, 200, 20, px, y1 + 96)
    part(24, 152, 200, 24, px, y2) part(24, 200, 200, 26, px, y2 + 24)
  else
    part(24, 24, 200, 120, px, y1)
    part(24, 152, 200, 74, px, y2)
  end
  rectfill(px + 70, y1 + 16, px + 186, y1 + 90, 7)
  if page.letter and t >= 12 then text("-" .. page.letter .. "-", px + 80, y1 + 24) end
  local n = (t - START) // STEP
  for i, l in ipairs(page) do
    if n > 0 then text(l:sub(1, n), px + (page.light and 72 or 80), y1 + (page.light and 16 or 24) + 16 * i) end
    n = n - 14
  end
  local h1, h2 = y2 + (short and 13 or 20), y2 + (short and 24 or 38)
  if page.help and t >= S.page_end(page) then text(page.help, px + 20, h1) end
  if prompt then
    cursor(px + 40, h2, t)
    text("STAGE SELECT", px + 56, h2)
  end
end

local WAY = {{0x00, 0x30}, {0x30, 0x48}, {0x48, 0x5C}, {0x5C, 0x7C}, {0x7C, 0x98}, {0x98, 0xD0}}
local CASTLE = 240
function S.castle_time(stage)                         -- Length of the whole screen in frames, for stages 1 to 6.
  return (stage == 1 and CASTLE or 0) + 118 + WAY[stage][2] - WAY[stage][1] + 125
end
function S.castle_mark(stage, t)                      -- True on a frame that adds a mark (sound $28).
  t = t - (stage == 1 and CASTLE or 0) - 118
  return t > 0 and t <= WAY[stage][2] - WAY[stage][1] and t & 3 == 0
end
local marks
local RINGS = {}
local function ring_of(t, bits)
  if not RINGS[t] then
    local r = {}
    for y = -1, 8 do
      local v = 0
      for k = y - 1, y + 1 do
        local b = (bits:byte(k + 1) or 0) << 7
        if k >= 0 then v = v | b << 1 | b | b >> 1 end
      end
      r[#r + 1] = string.char(v >> 8 & 255, v & 255)
    end
    RINGS[t] = table.concat(r)
  end
  return RINGS[t]
end
local function mark(o, tile)
  local y, t, a, x = marks:byte(o + 1, o + 4)
  t = tile or t
  return t, x, y + 1, (a & 0x40 ~= 0 and BLIT_FLIP_X or 0) | (a & 0x80 ~= 0 and BLIT_FLIP_Y or 0)
end
function S.castle(stage, t)
  local full = stage == 1 and t < CASTLE
  load(full and "castle" or "castlemap")
  marks = marks or data("castle.map"):sub(1, 372)
  if stage == 1 and not full then t = t - CASTLE end
  local ox, oy = (W - 256) // 2, H < 240 and H - 236 or (H - 240) // 2
  cls(0)
  if H > 240 then rectfill(0, oy + 236, W - 1, H - 1, 7) end
  for x = ox - 256, W, 512 do
    for _, r in ipairs({{ox % 8 - 8, ox - 1, 0}, {ox + 256, W, 248}}) do
      for sx = r[1], r[2], 8 do part(r[3], 0, 8, 240, sx, oy) end
    end
  end
  for sy = oy - 16, -15, -16 do
    for sx = ox - 256, W, 256 do part(0, 0, 256, 16, sx, sy) end
  end
  part(0, 0, 256, 240, ox, oy)
  if full then return end
  local w = WAY[stage]
  local n = mid(w[1], w[1] + (t - 118) & ~3, w[2])
  local L = {}
  local blink = t & 8 == 0
  for i = 0, 8 do
    if i ~= stage or stage > 4 or blink then L[#L + 1] = {128 + i * 4, i > 4 and blink and (i < 7 and 0x77 or 0x78) or nil} end
  end
  for o = 0, n - 4, 4 do L[#L + 1] = {164 + o} end
  for pass = 1, 2 do
    local m = drawmode(pass == 1 and "ink" or "paper")
    color(7)
    for _, l in ipairs(L) do
      local t, x, y, fl = mark(l[1], l[2])
      local bits = marks:sub((t - 0x70) * 8 + 1, (t - 0x70) * 8 + 8)
      if pass == 2 then blit(bits, 8, 8, ox + x, oy + y, fl) else blit(ring_of(t, bits), 10, 10, ox + x - 1, oy + y - 1, fl) end
    end
    drawmode(m)
  end
end

function S.lab(x, y, off)
  load("lab")
  color(7)
  blit(pic, 256, 240, x, y, BLIT_OPAQUE)
  if off then blit(data("scr_lab2.pic"):sub(1, 3584), 256, 112, x, y, BLIT_OPAQUE) end
end
