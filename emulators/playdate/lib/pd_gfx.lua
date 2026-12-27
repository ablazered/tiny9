local E = require("pd_engine")
local playdate = require("pd_core")
local gfx = playdate.graphics
local floor = E.floor
gfx.kColorBlack, gfx.kColorWhite, gfx.kColorClear, gfx.kColorXOR = 0, 1, 2, 3
gfx.kDrawModeCopy, gfx.kDrawModeWhiteTransparent, gfx.kDrawModeBlackTransparent = "copy", "whiteTransparent", "blackTransparent"
gfx.kDrawModeFillWhite, gfx.kDrawModeFillBlack, gfx.kDrawModeXOR, gfx.kDrawModeNXOR, gfx.kDrawModeInverted = "fillWhite", "fillBlack", "XOR", "NXOR", "inverted"
gfx.kImageUnflipped, gfx.kImageFlippedX, gfx.kImageFlippedY, gfx.kImageFlippedXY = "unflipped", "flipX", "flipY", "flipXY"
gfx.kLineCapStyleButt, gfx.kLineCapStyleRound, gfx.kLineCapStyleSquare = 0, 1, 2
gfx.kStrokeCentered, gfx.kStrokeOutside, gfx.kStrokeInside = 0, 1, 2
gfx.kPolygonFillNonZero, gfx.kPolygonFillEvenOdd = 0, 1

-- fx, fy, fw, fh: the sheet region that is drawn into while an image is locked. They are unset for the screen.
local S = { color = 0, bg = 1, lw = 1, mode = "copy", ox = 0, oy = 0, alpha = nil, stroke = 0, font = nil, clip = nil }
gfx.state = S
local stack, focus = {}, nil
local function apply_view()
  local fx, fy = focus and focus.x or 0, focus and focus.y or 0
  E.camera(-(S.ox + fx), -(S.oy + fy))
  local c = S.clip
  if c then
    local x, y = c[1] + S.ox + fx, c[2] + S.oy + fy
    if c.abs then x, y = c[1] + fx, c[2] + fy end
    E.clip(x, y, c[3], c[4])
  elseif focus then E.clip(focus.x, focus.y, focus.w, focus.h)
  else E.clip() end
end
gfx.apply_view = apply_view
function gfx.focus_sh() return focus and focus.sh end

function gfx.setColor(c) S.color = c end
function gfx.getColor() return S.color end
function gfx.setBackgroundColor(c) S.bg = c end
function gfx.getBackgroundColor() return S.bg end
function gfx.setLineWidth(w) S.lw = w end
function gfx.getLineWidth() return S.lw end
function gfx.setStrokeLocation(l) S.stroke = l end
function gfx.getStrokeLocation() return S.stroke end
function gfx.setLineCapStyle() end
function gfx.setImageDrawMode(m) S.mode = m or "copy" end
function gfx.getImageDrawMode() return S.mode end
function gfx.setDrawOffset(x, y) S.ox, S.oy = floor(x), floor(y); apply_view() end
function gfx.getDrawOffset() return S.ox, S.oy end
function gfx.setClipRect(x, y, w, h)
  if type(x) == "table" then x, y, w, h = x.x, x.y, x.width or x.w, x.height or x.h end
  S.clip = { x, y, w, h }; apply_view()
end
function gfx.setScreenClipRect(x, y, w, h)
  if type(x) == "table" then x, y, w, h = x.x, x.y, x.width or x.w, x.height or x.h end
  S.clip = { x, y, w, h, abs = true }; apply_view()
end
function gfx.clearClipRect() S.clip = nil; apply_view() end
gfx.clearScreenClipRect = gfx.clearClipRect
function gfx.getClipRect() local c = S.clip; if c then return c[1], c[2], c[3], c[4] end return 0, 0, 400, 240 end
gfx.getScreenClipRect = gfx.getClipRect
-- setPattern and setDitherPattern are approximated: the engine's 4x4 dither sets only a share of the pixels.
function gfx.setDitherPattern(alpha) S.alpha = alpha < 1 and (S.color == 1 and 1 - alpha or alpha) or nil end
function gfx.setPattern(p)
  if type(p) == "table" and p[1] then
    local n = 0
    for r = 1, 8 do local b = p[r] or 0; for c = 0, 7 do if (b >> (7 - c)) & 1 == 1 then n = n + 1 end end end
    S.alpha = n / 64
  else S.alpha = nil end
end

function gfx.pushContext(image)
  stack[#stack + 1] = { S.color, S.bg, S.lw, S.mode, S.ox, S.oy, S.alpha, S.font, S.clip, focus, S.stroke }
  S.ox, S.oy, S.clip, S.alpha = 0, 0, nil, nil
  if image then gfx.lockFocus(image) end
  apply_view()
end
function gfx.popContext()
  local t = table.remove(stack)
  if not t then return end
  S.color, S.bg, S.lw, S.mode, S.ox, S.oy, S.alpha, S.font, S.clip, S.stroke = t[1], t[2], t[3], t[4], t[5], t[6], t[7], t[8], t[9], t[11]
  if t[10] ~= focus then
    focus = t[10]
    if focus then E.sheet(focus.sh); E.target(focus.sh) else E.target() end
  end
  apply_view()
end
function gfx.lockFocus(image)
  focus = { sh = image.sh, x = image.x, y = image.y, w = image.w, h = image.h }
  E.target(image.sh); S.ox, S.oy, S.clip = 0, 0, nil; apply_view()
end
function gfx.unlockFocus() focus = nil; E.target(); S.ox, S.oy, S.clip = 0, 0, nil; apply_view() end
function gfx.setStencilImage() end
function gfx.setStencilPattern() end
function gfx.clearStencil() end
function gfx.getDisplayImage() return nil end
function gfx.getWorkingImage() return nil end

-- Engine pen color: 7 is black, 0 is white. The clear and XOR colors draw nothing.
local function pen() local c = S.color; if c == 0 then return 7 elseif c == 1 then return 0 end end
local function with_alpha(f, ...)
  if S.alpha then E.dither(S.alpha) end
  f(...)
  if S.alpha then E.dither() end
end
function gfx.clear(c)
  c = c or S.bg
  if focus then E.rectfill(0, 0, focus.w - 1, focus.h - 1, c == 0 and 7 or 0) else E.cls(c == 0 and 7 or 0) end
end
local function rectargs(x, y, w, h)
  if type(x) == "table" then return x.x, x.y, x.width or x.w, x.height or x.h end
  return x, y, w, h
end
function gfx.fillRect(x, y, w, h)
  local p = pen(); if not p then return end
  x, y, w, h = rectargs(x, y, w, h)
  with_alpha(E.rectfill, x, y, x + w - 1, y + h - 1, p)
end
function gfx.drawRect(x, y, w, h)
  local p = pen(); if not p then return end
  x, y, w, h = rectargs(x, y, w, h)
  local lw = S.lw
  local off = S.stroke == 0 and lw // 2 or S.stroke == 1 and lw - 1 or 0
  for i = 0, lw - 1 do
    local d = i - off
    E.rect(x + d, y + d, x + w - 1 - d, y + h - 1 - d, p)
  end
end
function gfx.fillRoundRect(x, y, w, h, r)
  local p = pen(); if not p then return end
  x, y, w, h, r = (type(x) == "table") and x.x or x, (type(x) == "table") and x.y or y, (type(x) == "table") and (x.width or x.w) or w, (type(x) == "table") and (x.height or x.h) or h, (type(x) == "table") and y or r
  with_alpha(E.rrectfill, x, y, w, h, r, p)
end
function gfx.drawRoundRect(x, y, w, h, r)
  local p = pen(); if not p then return end
  x, y, w, h, r = (type(x) == "table") and x.x or x, (type(x) == "table") and x.y or y, (type(x) == "table") and (x.width or x.w) or w, (type(x) == "table") and (x.height or x.h) or h, (type(x) == "table") and y or r
  for i = 0, S.lw - 1 do E.rrect(x + i, y + i, w - 2 * i, h - 2 * i, math.max(0, r - i), p) end
end
function gfx.drawPixel(x, y) local p = pen(); if p then E.pset(x, y, p) end end
function gfx.fillCircleAtPoint(x, y, r)
  if type(x) == "table" then x, y, r = x.x, x.y, y end
  local p = pen(); if p then with_alpha(E.circfill, x, y, r, p) end
end
function gfx.drawCircleAtPoint(x, y, r)
  if type(x) == "table" then x, y, r = x.x, x.y, y end
  local p = pen(); if not p then return end
  for i = 0, S.lw - 1 do E.circ(x, y, r - S.lw // 2 + i, p) end
end
function gfx.fillCircleInRect(x, y, w, h)
  x, y, w, h = rectargs(x, y, w, h)
  local p = pen(); if p then with_alpha(E.ovalfill, x, y, x + w - 1, y + h - 1, p) end
end
function gfx.drawCircleInRect(x, y, w, h)
  x, y, w, h = rectargs(x, y, w, h)
  local p = pen(); if p then E.oval(x, y, x + w - 1, y + h - 1, p) end
end
gfx.drawEllipseInRect, gfx.fillEllipseInRect = gfx.drawCircleInRect, gfx.fillCircleInRect
function gfx.drawLine(x1, y1, x2, y2)
  if type(x1) == "table" then local s = x1; x1, y1, x2, y2 = s.x1 or s.start and s.start.x, s.y1, s.x2, s.y2 end
  local p = pen(); if not p then return end
  local lw = S.lw
  if lw <= 1 then E.line(x1, y1, x2, y2, p); return end
  local dx, dy = x2 - x1, y2 - y1
  local len = E.sqrt(dx * dx + dy * dy)
  if len == 0 then E.circfill(x1, y1, lw // 2, p); return end
  local nx, ny = -dy / len * lw / 2, dx / len * lw / 2
  E.polyfill({ x1 + nx, y1 + ny, x2 + nx, y2 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny }, p)
end
local function polyargs(...)
  local a = ...
  if type(a) == "table" then
    local pts = {}
    if a.getPointAt then for i = 1, a:count() do local pt = a:getPointAt(i); pts[#pts + 1] = pt.x; pts[#pts + 1] = pt.y end
    else for i, v in ipairs(a) do pts[i] = type(v) == "table" and v.x or v end end
    return pts
  end
  return { ... }
end
function gfx.drawPolygon(...) local p = pen(); if p then E.poly(polyargs(...), p) end end
function gfx.fillPolygon(...) local p = pen(); if p then with_alpha(E.polyfill, polyargs(...), p) end end
function gfx.drawTriangle(...) local p = pen(); if p then E.tri(...) end end
function gfx.fillTriangle(...) local p = pen(); if p then with_alpha(E.trifill, ...) end end
function gfx.drawArc(x, y, r, a0, a1)
  local p = pen(); if not p then return end
  local n = math.max(4, floor((a1 - a0) / 8))
  local px, py
  for i = 0, n do
    local a = math.rad(a0 + (a1 - a0) * i / n)
    local cx, cy = x + r * math.sin(a), y - r * math.cos(a)
    if px then E.line(px, py, cx, cy, p) end
    px, py = cx, cy
  end
end
gfx.drawSineWave = function() end
return gfx
