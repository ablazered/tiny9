-- playdate.graphics.sprite. sprite.update() redraws the whole screen.
local E = require("pd_engine")
local playdate = require("pd_core")
local gfx = require("pd_gfx")
require("pd_image")
local S = gfx.state
local floor = E.floor
local sprite = class("sprite", nil, gfx)
sprite.kCollisionTypeSlide, sprite.kCollisionTypeFreeze, sprite.kCollisionTypeOverlap, sprite.kCollisionTypeBounce = 0, 1, 2, 3
local list, order, bgcb, unsorted = {}, 0, nil, true

function sprite.new(image) local s = sprite(); if image then s:setImage(image) end return s end
function sprite:init()
  self.x, self.y, self._w, self._h, self._z, self._cx, self._cy = 0, 0, 0, 0, 0, 0.5, 0.5
  self._visible, self._updates, self._collisions, self._groups, self._mask, self._flip, self._mode = true, true, true, 0, 0xFFFFFFFF, nil, nil
end
function sprite.addSprite(s) s:add() end
function sprite:add() if not self._added then unsorted = true; self._added = true; order = order + 1; self._order = order; list[#list + 1] = self end end
function sprite:remove()
  if self._added then
    self._added = false
    for i, s in ipairs(list) do if s == self then table.remove(list, i) break end end
  end
end
function sprite.removeSprite(s) s:remove() end
function sprite.removeAll() for _, s in ipairs(list) do s._added = false end; list = {}; unsorted = true end
function sprite.getAllSprites() local r = {}; for i, s in ipairs(list) do r[i] = s end return r end
function sprite.spriteCount() return #list end
function sprite.performOnAllSprites(f) for _, s in ipairs(sprite.getAllSprites()) do f(s) end end
function sprite:isAdded() return self._added == true end
function sprite:setImage(img, flip, scale)
  self._image, self._flip = img, flip
  if img then
    if scale and scale ~= 1 then img = img:scaledImage(scale); self._image = img end
    local w, h = img:getSize()
    if self._w == 0 or not self._sizeSet then self._w, self._h, self.width, self.height = w, h, w, h end
  end
end
function sprite:getImage() return self._image end
function sprite:setImageFlip(f) self._flip = f end
function sprite:getImageFlip() return self._flip or "unflipped" end
function sprite:setImageDrawMode(m) self._mode = m end
function sprite:setScale() end
function sprite:moveTo(x, y) if type(x) == "table" then x, y = x.x, x.y end self.x, self.y = x, y end
function sprite:moveBy(dx, dy) self.x, self.y = self.x + dx, self.y + dy end
function sprite:getPosition() return self.x, self.y end
function sprite:getPositionAsPoint() return playdate.geometry.point.new(self.x, self.y) end
function sprite:setCenter(x, y) self._cx, self._cy = x, y end
function sprite:getCenter() return self._cx, self._cy end
function sprite:setCenterPoint(p) self._cx, self._cy = p.x, p.y end
function sprite:setSize(w, h) self._w, self._h, self._sizeSet, self.width, self.height = w, h, true, w, h end
function sprite:getSize() return self._w, self._h end
function sprite:getBounds() return self.x - self._cx * self._w, self.y - self._cy * self._h, self._w, self._h end
function sprite:getBoundsRect() return playdate.geometry.rect.new(self:getBounds()) end
function sprite:setBounds(x, y, w, h)
  if type(x) == "table" then x, y, w, h = x.x, x.y, x.width, x.height end
  self._w, self._h, self._sizeSet, self.width, self.height = w, h, true, w, h; self.x, self.y = x + self._cx * w, y + self._cy * h
end
function sprite:setZIndex(z) if z ~= self._z then unsorted = true end self._z = z end
function sprite:getZIndex() return self._z end
function sprite:setVisible(v) self._visible = v end
function sprite:isVisible() return self._visible end
function sprite:setOpaque() end
function sprite:setUpdatesEnabled(v) self._updates = v end
function sprite:updatesEnabled() return self._updates end
function sprite:setIgnoresDrawOffset(v) self._ignoreOffset = v end
function sprite:setClipRect(x, y, w, h) if type(x) == "table" then x, y, w, h = x.x, x.y, x.width, x.height end self._clip = { x, y, w, h } end
function sprite:clearClipRect() self._clip = nil end
function sprite:setClipRectsInRange() end
function sprite:setAlwaysRedraw() end
function sprite.setAlwaysRedraw() end
function sprite.getAlwaysRedraw() return true end
function sprite:markDirty() end
function sprite.addDirtyRect() end
function sprite:setTag(t) self._tag = t end
function sprite:getTag() return self._tag end
function sprite:copy() local c = sprite(); for k, v in pairs(self) do c[k] = v end; c._added = false; return c end
function sprite:setAnimator(a) self._animator = a end
function sprite:removeAnimator() self._animator = nil end
function sprite:setStencilImage() end
function sprite:setStencilPattern() end
function sprite:setUpdateCallback() end

function sprite:setCollideRect(x, y, w, h)
  if type(x) == "table" then x, y, w, h = x.x, x.y, x.width, x.height end
  self._cr = { x, y, w, h }
end
function sprite:getCollideRect() local c = self._cr; if c then return playdate.geometry.rect.new(c[1], c[2], c[3], c[4]) end end
function sprite:clearCollideRect() self._cr = nil end
function sprite:getCollideBounds()
  local c = self._cr
  if not c then return nil end
  local bx, by = self:getBounds()
  return playdate.geometry.rect.new(bx + c[1], by + c[2], c[3], c[4])
end
function sprite:setGroups(g) self._groups = 0; for _, n in ipairs(g) do self._groups = self._groups | (1 << (n - 1)) end end
function sprite:setCollidesWithGroups(g) self._mask = 0; for _, n in ipairs(g) do self._mask = self._mask | (1 << (n - 1)) end end
function sprite:setGroupMask(m) self._groups = m end
function sprite:getGroupMask() return self._groups end
function sprite:setCollidesWithGroupsMask(m) self._mask = m end
function sprite:getCollidesWithGroupsMask() return self._mask end
function sprite:setCollisionsEnabled(v) self._collisions = v end
function sprite:collisionsEnabled() return self._collisions end
local RESPONSE = { slide = 0, freeze = 1, overlap = 2, bounce = 3 }
function sprite:collisionResponse() return sprite.kCollisionTypeFreeze end
local function response(a, b) local r = a:collisionResponse(b); if r == nil then return sprite.kCollisionTypeFreeze end return RESPONSE[r] or r end
function sprite:alphaCollision() return false end
local function rects_overlap(a, b) return a.x < b.x + b.width and b.x < a.x + a.width and a.y < b.y + b.height and b.y < a.y + a.height end
local function can_hit(a, b) return b ~= a and b._added and b._cr and b._collisions and (a._mask & b._groups) ~= 0 end
function sprite:overlappingSprites()
  local r, mine = {}, self:getCollideBounds()
  if not mine then return r end
  for _, o in ipairs(list) do if o ~= self and o._cr and rects_overlap(mine, o:getCollideBounds()) then r[#r + 1] = o end end
  return r
end
function sprite.allOverlappingSprites()
  local r = {}
  for i = 1, #list do for j = i + 1, #list do
    local a, b = list[i], list[j]
    if a._cr and b._cr and rects_overlap(a:getCollideBounds(), b:getCollideBounds()) then r[#r + 1] = { a, b } end
  end end
  return r
end
function sprite.querySpritesInRect(x, y, w, h)
  local r, q = {}, playdate.geometry.rect.new(x, y, w, h)
  for _, s in ipairs(list) do local bx, by, bw, bh = s:getBounds(); if rects_overlap(q, { x = bx, y = by, width = bw, height = bh }) then r[#r + 1] = s end end
  return r
end
function sprite.querySpritesAtPoint(x, y) return sprite.querySpritesInRect(x, y, 1, 1) end
function sprite:checkCollisions(x, y)
  local ox, oy = self.x, self.y
  self.x, self.y = x, y
  local cols, mine = {}, self:getCollideBounds()
  if mine then
    for _, o in ipairs(list) do
      if can_hit(self, o) and rects_overlap(mine, o:getCollideBounds()) then
        cols[#cols + 1] = { sprite = self, other = o, type = response(self, o), overlaps = true, normal = playdate.geometry.vector2D.new(0, 0), touch = playdate.geometry.point.new(x, y) }
      end
    end
  end
  self.x, self.y = ox, oy
  return cols, #cols
end
function sprite:moveWithCollisions(gx, gy)
  local cols, ox, oy = {}, self.x, self.y
  local function try(nx, ny, axis)
    local hits = self:checkCollisions(nx, ny)
    local solid = false
    for _, c in ipairs(hits) do
      cols[#cols + 1] = c
      if c.type ~= sprite.kCollisionTypeOverlap then
        solid = true
        c.normal = playdate.geometry.vector2D.new(axis == "x" and ((nx > self.x) and -1 or 1) or 0, axis == "y" and ((ny > self.y) and -1 or 1) or 0)
      end
    end
    if not solid then self.x, self.y = nx, ny end
  end
  if gx ~= ox then try(gx, self.y, "x") end
  if gy ~= oy then try(self.x, gy, "y") end
  return self.x, self.y, cols, #cols
end

function sprite.setBackgroundDrawingCallback(cb) bgcb = cb end
function sprite.redrawBackground() end
local function draw_sprite(s)
  if not s._visible then return end
  if s._ignoreOffset then E.camera() else gfx.apply_view() end
  local bx, by = s:getBounds()
  bx, by = floor(bx + 0.5), floor(by + 0.5)
  if s._clip then E.clip(s._clip[1], s._clip[2], s._clip[3], s._clip[4]) end
  local prev = S.mode
  if s._mode then S.mode = s._mode end
  if s._image then s._image:draw(bx, by, s._flip) end
  S.mode = prev
  if s.draw then s:draw(bx, by, s._w, s._h) end
  if s._clip then gfx.apply_view() end
end
local function by_z(a, b) if a._z ~= b._z then return a._z < b._z end return a._order < b._order end
function sprite.update(self)       -- sprite.update() updates all sprites. s:update() on an instance is the empty default.
  if self ~= nil and self ~= sprite then return end
  local snap = {}
  for i, s in ipairs(list) do snap[i] = s end
  for _, s in ipairs(snap) do
    local a = s._animator
    if a then
      local v = a:currentValue()
      if type(v) == "table" then s:moveTo(v.x, v.y) else s:moveTo(v, s.y) end
      if a:ended() then s._animator = nil end
    end
    if s._added and s._updates then s:update() end
  end
  sprite.drawAll()
end
function sprite.drawAll()
  gfx.apply_view()
  E.cls(S.bg == 0 and 7 or 0)
  if bgcb then bgcb(0, 0, 400, 240) end
  if unsorted then table.sort(list, by_z); unsorted = false end
  for _, s in ipairs(list) do draw_sprite(s) end
  gfx.apply_view()
end
return sprite
