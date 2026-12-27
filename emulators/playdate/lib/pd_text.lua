local E = require("pd_engine")
local playdate = require("pd_core")
local assets = require("pd_assets")
local gfx = require("pd_gfx")
local S = gfx.state
local make = gfx.make_image
local Font = {}
Font.__index = Font
local font = {}
gfx.font = font
font.kVariantNormal, font.kVariantBold, font.kVariantItalic = "normal", "bold", "italic"
gfx.kTextAlignment = { left = 0, right = 1, center = 2 }
gfx.kAlignLeft, gfx.kAlignRight, gfx.kAlignCenter = 0, 1, 2
playdate.kTextAlignment = gfx.kTextAlignment
_G.kTextAlignment = gfx.kTextAlignment

E.font(2)
local sys = setmetatable({ system = true, height = 16, tracking = 0, leading = 0 }, Font)
local function utf8chars(s)
  local t = {}
  for _, cp in utf8.codes(s, true) do t[#t + 1] = cp end
  return t
end
local function strip_markup(s)
  if not string.find(s, "[%*_]") then return s end
  s = string.gsub(s, "%*%*", "\1")
  s = string.gsub(s, "%*([^%*\1]+)%*", "%1")
  s = string.gsub(s, "__", "\2")
  s = string.gsub(s, "%f[%w_]_([^_\2]+)_%f[^%w_]", "%1")
  return (string.gsub(string.gsub(s, "\1", "*"), "\2", "_"))
end
function font.new(path)
  if path == nil then return nil end
  local d = assets.fonts[path] or assets.fonts[string.gsub(path, "%.fnt$", "")]
  if not d then return nil, "cannot find font " .. tostring(path) end
  return setmetatable({ d = d, height = d.ch, tracking = d.tracking or 0, leading = 0 }, Font)
end
function font.newFamily(t) return t end
function Font:setTracking(t) self.tracking = t end
function Font:getTracking() return self.tracking end
function Font:setLeading(l) self.leading = l end
function Font:getLeading() return self.leading end
function Font:getHeight() return self.height end
function Font:getGlyph() return nil end
function Font:getTextWidth(s, tracking)
  s = strip_markup(tostring(s))
  if self.system then return 8 * (utf8.len(s, 1, -1, true) or #s) end
  local d, w, prev = self.d, 0, nil
  tracking = tracking or self.tracking
  for _, cp in ipairs(utf8chars(s)) do
    local gw = cp == 32 and d.space or d.w[cp] or d.space
    w = w + gw + tracking + (prev and d.kern[prev * 65536 + cp] or 0)
    prev = cp
  end
  return w
end
function Font:getTextSize(s)
  s = tostring(s)
  local w, h, n = 0, self.height, 1
  for line in string.gmatch(s .. "\n", "(.-)\n") do
    w = math.max(w, self:getTextWidth(line)); if n > 1 then h = h + self.height + self.leading end; n = n + 1
  end
  return w, h
end
local function ink_of(mode)
  if mode == "copy" or mode == "whiteTransparent" or mode == "fillBlack" then return 7 end
  if mode == "fillWhite" or mode == "inverted" then return 0 end
  if mode == "XOR" or mode == "NXOR" then return 7 end
end
function Font:drawText(s, x, y)
  s = strip_markup(tostring(s))
  local c = ink_of(S.mode)
  if not c then return end
  x, y = math.floor(x), math.floor(y)
  local xor = S.mode == "XOR" or S.mode == "NXOR"
  if xor then E.drawmode("xor") end
  if self.system then
    if not string.find(s, "\n", 1, true) then E.print(s, x, y, c)
    else
      local ly = 0
      for line in string.gmatch(s .. "\n", "(.-)\n") do
        if line ~= "" then E.print(line, x, y + ly, c) end
        ly = ly + 16 + self.leading
      end
    end
  else
    local d, cx, prev, cy = self.d, x, nil, y
    E.sheet(d.sh)
    local pal = c == 0
    if pal then E.drawmode("paper") end
    for _, cp in ipairs(utf8chars(s)) do
      if cp == 10 then cx, cy, prev = x, cy + self.height + self.leading, nil
      else
        local gw = cp == 32 and d.space or d.w[cp] or d.space
        local cell = d.i[cp]
        if prev then cx = cx + (d.kern[prev * 65536 + cp] or 0) end
        if cell then
          E.sspr(d.x + cell % d.cols * d.cw, d.y + cell // d.cols * d.ch, d.cw, d.ch, cx, cy, d.cw, d.ch)
        end
        cx = cx + gw + self.tracking
        prev = cp
      end
    end
    if pal then E.drawmode() end
  end
  if xor then E.drawmode() end
end
function Font:drawTextAligned(s, x, y, alignment)
  local w = self:getTextWidth(string.match(tostring(s), "^[^\n]*"))
  if alignment == 1 then x = x - w elseif alignment == 2 then x = x - w // 2 end
  self:drawText(s, x, y)
end
function Font:wrap(s, w)
  local lines = {}
  for para in string.gmatch(tostring(s) .. "\n", "(.-)\n") do
    local cur = ""
    for word in string.gmatch(para, "%S+") do
      local try = cur == "" and word or cur .. " " .. word
      if cur ~= "" and self:getTextWidth(try) > w then lines[#lines + 1] = cur; cur = word else cur = try end
    end
    lines[#lines + 1] = cur
  end
  return lines
end
local function cur_font() return S.font or sys end
function gfx.setFont(f) S.font = f end
function gfx.getFont() return cur_font() end
function gfx.getSystemFont() return sys end
function gfx.setFontFamily(f) S.font = f[font.kVariantNormal] end
function gfx.setFontTracking(t) cur_font().tracking = t end
function gfx.getFontTracking() return cur_font().tracking end
function gfx.drawText(s, x, y, f)
  if type(x) == "table" then x, y = x.x, x.y end
  ;(f and f.drawText and f or cur_font()):drawText(s, x, y)
end
function gfx.drawLocalizedText(s, x, y) gfx.drawText(s, x, y) end
function gfx.drawTextAligned(s, x, y, a, f) ;(f or cur_font()):drawTextAligned(s, x, y, a) end
function gfx.getTextSize(s, f) return (f and f.getTextSize and f or cur_font()):getTextSize(s) end
function gfx.getTextSizeForMaxWidth(s, w) local f = cur_font(); local l = f:wrap(s, w); return w, #l * (f.height + f.leading) end
function gfx.drawTextInRect(s, x, y, w, h, lineAdj, trunc, align, f)
  if type(x) == "table" then local r = x; x, y, w, h, lineAdj, trunc, align, f = r.x, r.y, r.width or r.w, r.height or r.h, y, w, h, lineAdj end
  f = f or cur_font()
  local lines = f:wrap(strip_markup(tostring(s)), w)
  local lh = f.height + f.leading + (lineAdj or 0)
  local n = math.max(0, math.min(#lines, h // lh))
  for i = 1, n do
    local line = lines[i]
    if i == n and #lines > n and trunc then
      while #line > 0 and f:getTextWidth(line .. trunc) > w do line = string.sub(line, 1, -2) end
      line = line .. trunc
    end
    local lw = f:getTextWidth(line)
    local lx = align == 1 and x + w - lw or align == 2 and x + (w - lw) // 2 or x
    f:drawText(line, lx, y + (i - 1) * lh)
  end
  return w, n * lh, #lines > n
end
function gfx.imageWithText(s, maxW, maxH)
  local f = cur_font()
  local w, h = f:getTextSize(s)
  local img = gfx.image.new(math.min(w, maxW or w), math.min(h, maxH or h))
  gfx.pushContext(img); f:drawText(s, 0, 0); gfx.popContext()
  return img
end
return font
