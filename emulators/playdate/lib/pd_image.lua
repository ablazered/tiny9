local E = require("pd_engine")
local playdate = require("pd_core")
local assets = require("pd_assets")
local gfx = require("pd_gfx")
local S = gfx.state
local floor = E.floor
local DYN, SCRATCH, DYN_W, DYN_H = 2, 3, 1024, 512

for i, sh in ipairs(assets.sheets) do E.sheet(i - 1, E.data(sh.blob), sh.w, sh.h) end
E.sheet(DYN, DYN_W, DYN_H)

local Image = {}
Image.__index = Image
local image = {}
gfx.image = image
image.kDitherTypeNone, image.kDitherTypeDiagonalLine, image.kDitherTypeVerticalLine = "none", "diagonalLine", "verticalLine"
image.kDitherTypeHorizontalLine, image.kDitherTypeScreen, image.kDitherTypeBayer2x2 = "horizontalLine", "screen", "bayer2x2"
image.kDitherTypeBayer4x4, image.kDitherTypeBayer8x8 = "bayer4x4", "bayer8x8"
image.kDitherTypeFloydSteinberg, image.kDitherTypeBurkes, image.kDitherTypeAtkinson = "floydSteinberg", "burkes", "atkinson"

local shelves, shelf_y, free = {}, 0, {}
local function alloc(w, h)
  local list = free[w * 4096 + h]
  if list and #list > 0 then return table.remove(list) end
  for _, sf in ipairs(shelves) do
    if sf.h >= h and sf.h <= h + h // 2 + 2 and sf.x + w <= DYN_W then
      local r = { sf.x, sf.y }
      sf.x = sf.x + w
      return r
    end
  end
  if shelf_y + h > DYN_H then error("out of image memory (" .. w .. "x" .. h .. ")") end
  local sf = { x = w, y = shelf_y, h = h }
  shelves[#shelves + 1] = sf
  shelf_y = shelf_y + h
  return { 0, sf.y }
end
Image.__gc = function(self)
  if self.owned then
    local k = self.w * 4096 + self.h
    free[k] = free[k] or {}
    table.insert(free[k], { self.x, self.y })
  end
end
local function make(sh, x, y, w, h, owned)
  return setmetatable({ sh = sh, x = x, y = y, w = w, h = h, owned = owned }, Image)
end
gfx.make_image = make
local function fill_region(img, v)          -- v: 0 clear, 1 paper, else ink
  E.sheet(img.sh); E.sheetop("fill", img.x, img.y, img.w, img.h, v)
end
function image.new(a, b, color)
  if type(a) == "number" then
    local r = alloc(a, b)
    local img = make(DYN, r[1], r[2], a, b, true)
    fill_region(img, (color == 0) and 7 or (color == 1) and 1 or 0)
    return img
  end
  local e = assets.images[a] or assets.images[string.gsub(a, "%.png$", "")]
  if not e then return nil, "cannot find image " .. tostring(a) end
  return make(e[1], e[2], e[3], e[4], e[5], false)
end
function image.getImage() end
function Image:getSize() return self.w, self.h end
function Image:copy()
  local c = image.new(self.w, self.h)
  E.sheet(DYN); E.sheetop("copy", self.x, self.y, self.w, self.h, c.x, c.y, self.sh)
  return c
end
function Image:clear(color) fill_region(self, color == 0 and 7 or color == 1 and 1 or 0) end
function Image:sample(x, y)
  E.sheet(self.sh)
  local v = E.sget(self.x + x, self.y + y)
  return v == 7 and 0 or v == 1 and 1 or 2
end
function Image:load(path) local i = image.new(path); if i then self.sh, self.x, self.y, self.w, self.h = i.sh, i.x, i.y, i.w, i.h end return i and true, nil end
function Image:addMask() end
function Image:removeMask() end
function Image:clearMask() end
function Image:setMaskImage() end
function Image:getMaskImage() return nil end
function Image:setInverted() end
function Image:blendWithImage() end
Image.__tostring = function(s) return "image(" .. s.w .. "x" .. s.h .. ")" end

local derived = setmetatable({}, { __mode = "k" })
local band, bnot = function(a, b) return a & b end, function(a) return ~a & 255 end
local OPS = {
  inverted = function(ink, mask) return bnot(ink) & mask, mask end,
  fillBlack = function(ink, mask) return mask, mask end,
  fillWhite = function(ink, mask) return 0, mask end,
}
local function derive(img, op)
  local d = derived[img]
  if not d then d = {}; derived[img] = d end
  if d[op] then return d[op] end
  E.sheet(img.sh)
  local pack = E.sheetpack(img.x, img.y, img.w, img.h)
  local n = #pack // 2
  local out = {}
  for i = 1, n do
    local ink, mask = string.byte(pack, i), string.byte(pack, n + i)
    local a, b = OPS[op](ink, mask)
    out[i], out[n + i] = string.char(a), string.char(b)
  end
  E.sheet(SCRATCH, table.concat(out), img.w, img.h)
  local c = image.new(img.w, img.h)
  E.sheet(DYN); E.sheetop("copy", 0, 0, img.w, img.h, c.x, c.y, SCRATCH)
  d[op] = c
  return c
end
function Image:invertedImage() return derive(self, "inverted") end

local function put(img, x, y, fx, fy, dw, dh)
  local mode = S.mode
  if mode == "copy" then
  elseif mode == "whiteTransparent" then E.palt(1, true)
  elseif mode == "blackTransparent" then E.palt(7, true)
  elseif mode == "fillWhite" then E.drawmode("paper")
  elseif mode == "fillBlack" then img = derive(img, "fillBlack")
  elseif mode == "inverted" then img = derive(img, "inverted")
  elseif mode == "XOR" then img = derive(img, "inverted"); E.drawmode("xor")
  elseif mode == "NXOR" then E.drawmode("xor") end
  if gfx.focus_sh() == img.sh then       -- A sheet cannot be drawn into itself, so the image is first copied to the scratch sheet.
    E.sheet(img.sh)
    E.sheet(SCRATCH, E.sheetpack(img.x, img.y, img.w, img.h), img.w, img.h)
    img = make(SCRATCH, 0, 0, img.w, img.h, false)
  end
  E.sheet(img.sh)
  E.sspr(img.x, img.y, img.w, img.h, x, y, dw or img.w, dh or img.h, fx, fy)
  if mode ~= "copy" then E.palt(); E.drawmode() end
end
local function flips(f)
  if f == nil or f == "unflipped" or f == 0 then return false, false end
  return f == "flipX" or f == "flipXY" or f == 1 or f == 3, f == "flipY" or f == "flipXY" or f == 2 or f == 3
end
function Image:draw(x, y, flip)
  if type(x) == "table" then x, y, flip = x.x, x.y, y end
  local fx, fy = flips(flip)
  put(self, x, y, fx, fy)
end
function Image:drawAnchored(x, y, ax, ay, flip)
  local fx, fy = flips(flip)
  put(self, floor(x - ax * self.w), floor(y - ay * self.h), fx, fy)
end
function Image:drawCentered(x, y, flip) self:drawAnchored(x, y, 0.5, 0.5, flip) end
function Image:drawIgnoringOffset(x, y, flip)
  E.camera(); self:draw(x, y, flip); gfx.apply_view()
end
function Image:drawScaled(x, y, scale, yscale)
  yscale = yscale or scale
  put(self, x, y, scale < 0, yscale < 0, floor(self.w * math.abs(scale) + 0.5), floor(self.h * math.abs(yscale) + 0.5))
end
function Image:drawFaded(x, y, alpha, ditherType)
  if alpha >= 1 then return self:draw(x, y) end
  E.dither(alpha); self:draw(x, y); E.dither()
end
function Image:drawRotated(x, y, angle, scale, yscale)
  scale = scale or 1
  self:drawScaled(x - self.w * scale / 2, y - self.h * (yscale or scale) / 2, scale, yscale)
end
function Image:drawInRect(x, y, w, h, flip)
  if type(x) == "table" then x, y, w, h, flip = x.x, x.y, x.width or x.w, x.height or x.h, y end
  local fx, fy = flips(flip)
  put(self, x, y, fx, fy, w, h)
end
function Image:drawTiled(x, y, w, h)
  for yy = y, y + h - 1, self.h do for xx = x, x + w - 1, self.w do self:draw(xx, yy) end end
end
function Image:scaledImage(scale, yscale)
  yscale = yscale or scale
  local c = image.new(floor(self.w * scale + 0.5), floor(self.h * yscale + 0.5))
  gfx.pushContext(c); self:drawScaled(0, 0, scale, yscale); gfx.popContext()
  return c
end
function Image:fadedImage(alpha)
  local c = image.new(self.w, self.h)
  gfx.pushContext(c); self:drawFaded(0, 0, alpha); gfx.popContext()
  return c
end
function Image:blurredImage() return self:copy() end
function Image:drawBlurred(x, y) self:draw(x, y) end
function Image:rotatedImage(angle, scale) return self:scaledImage(scale or 1) end
function gfx.drawImage() end
return image
