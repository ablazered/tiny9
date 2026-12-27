import "CoreLibs/object"
import "CoreLibs/graphics"
import "CoreLibs/sprites"
import "CoreLibs/timer"
local gfx <const> = playdate.graphics
local fails = {}
local function check(cond, what) if not cond then fails[#fails + 1] = what end end

class("Animal").extends()
function Animal:init(n) self.name = n end
function Animal:speak() return "..." end
class("Dog").extends(Animal)
function Dog:init(n) Dog.super.init(self, n); self.legs = 4 end
function Dog:speak() return "woof" end
local d = Dog("rex")
check(d.name == "rex" and d.legs == 4 and d:speak() == "woof", "class init/super")
check(d:isa(Animal) and d:isa(Dog) and not Animal():isa(Dog), "isa")

local img = gfx.image.new(4, 4, gfx.kColorBlack)
local function ink(x, y) gfx.pushContext(); local v = gfx.getDisplayImage(); gfx.popContext(); return pget(x, y) ~= 0 end
gfx.clear(gfx.kColorWhite)
img:draw(0, 0)
check(ink(1, 1), "image copy draws black")
gfx.setImageDrawMode(gfx.kDrawModeFillWhite); img:draw(0, 0); gfx.setImageDrawMode(gfx.kDrawModeCopy)
check(not ink(1, 1), "fillWhite erases")
local inv = img:invertedImage(); inv:draw(10, 0)
check(not ink(11, 1), "inverted black square is white")
local off = gfx.image.new(8, 8, gfx.kColorWhite)
gfx.pushContext(off); gfx.setColor(gfx.kColorBlack); gfx.fillRect(2, 2, 4, 4); gfx.popContext()
off:draw(20, 0)
check(ink(23, 3) and not ink(20, 0), "lockFocus fillRect")

local lc = gfx.image.new(4, 2, gfx.kColorWhite)
gfx.pushContext(lc); gfx.setColor(gfx.kColorBlack); gfx.fillRect(0, 0, 1, 2); gfx.popContext()
local tc = gfx.image.new(2, 4, gfx.kColorWhite)
gfx.pushContext(tc); gfx.setColor(gfx.kColorBlack); gfx.fillRect(0, 0, 2, 1); gfx.popContext()
gfx.clear(gfx.kColorWhite)
lc:draw(0, 40); check(ink(0, 40) and not ink(3, 40), "unflipped image")
lc:draw(10, 40, gfx.kImageFlippedX); check(ink(13, 40) and not ink(10, 40), "flipped in x")
tc:draw(20, 40, gfx.kImageFlippedY); check(ink(20, 43) and not ink(20, 40), "flipped in y")
local white = gfx.image.new(4, 4, gfx.kColorWhite)
gfx.clear(gfx.kColorWhite)
gfx.setImageDrawMode(gfx.kDrawModeFillBlack); white:draw(0, 60); gfx.setImageDrawMode(gfx.kDrawModeCopy)
check(ink(1, 61), "fillBlack paints a white image black")
gfx.setColor(gfx.kColorBlack); gfx.fillRect(10, 60, 4, 4)
gfx.setImageDrawMode(gfx.kDrawModeWhiteTransparent); white:draw(10, 60); gfx.setImageDrawMode(gfx.kDrawModeCopy)
check(ink(11, 61), "whiteTransparent leaves what is under the white pixels")
img:draw(20, 60); white:draw(20, 60)
gfx.setImageDrawMode(gfx.kDrawModeBlackTransparent); img:draw(20, 60); gfx.setImageDrawMode(gfx.kDrawModeCopy)
check(not ink(21, 61), "blackTransparent leaves what is under the black pixels (a white image drawn first)")

local fired, args_ok, timer_arg_ok = 0, false, false
playdate.timer.performAfterDelay(100, function() fired = fired + 1 end)
playdate.timer.performAfterDelay(100, function(tm) timer_arg_ok = type(tm) == "table" and tm.duration == 100 end)
local tt = playdate.timer.new(100, function(a, b) args_ok = (a == "x" and b == 7) end, "x", 7)
tt.discardOnCompletion = true
local t = playdate.timer.new(200, 0, 100)
local a = gfx.animator.new(200, 0, 10)

local s1 = gfx.sprite.new(img); s1:moveTo(50, 50); s1:setCollideRect(0, 0, 4, 4); s1:add()
local s2 = gfx.sprite.new(img); s2:moveTo(52, 50); s2:setCollideRect(0, 0, 4, 4); s2:add()
check(#s1:overlappingSprites() == 1, "overlapping sprites")
check(gfx.sprite.spriteCount() == 2, "sprite count")
s2:setZIndex(5)
local drawn = {}
for _, z in ipairs({ 10, -3, 5, 0 }) do
  local zs = gfx.sprite.new(); zs:setSize(2, 2); zs:setZIndex(z); zs:add()
  function zs:draw() drawn[#drawn + 1] = z end
end
local ca, cb = gfx.sprite.new(), gfx.sprite.new()
for _, c in ipairs({ ca, cb }) do c:setSize(10, 10); c:setCenter(0, 0); c:setCollideRect(0, 0, 10, 10); c:setGroups({ 2 }); c:setCollidesWithGroups({ 2 }); c:add() end
ca:moveTo(20, 150); cb:moveTo(40, 150)
local fx, fy, fcols, fn = ca:moveWithCollisions(40, 150)
check(fx == 20 and fy == 150 and fn == 1 and #fcols == 1 and fcols[1].other == cb, "freeze blocks moveWithCollisions")
function ca:collisionResponse() return "overlap" end
local ox, oy, ocols, on = ca:moveWithCollisions(40, 150)
check(ox == 40 and on == 1 and ocols[1].type == gfx.sprite.kCollisionTypeOverlap, "overlap passes and reports")
local v = json.decode(json.encode({ a = 1, b = { 1, 2, 3 }, c = "x\n" }))
check(v.a == 1 and #v.b == 3 and v.c == "x\n", "json round trip")
playdate.datastore.write({ score = 42 }, "t")
check(playdate.datastore.read("t").score == 42, "datastore")
local r = playdate.geometry.rect.new(0, 0, 10, 10)
check(r:intersects(5, 5, 10, 10) and not r:intersects(10, 0, 5, 5), "rect intersects")
check(math.abs(playdate.geometry.point.new(0, 0):distanceToPoint(playdate.geometry.point.new(3, 4)) - 5) < 1e-4, "distance")

local frames, pressed_at, released_at, held_calls, keyed = 0, {}, {}, 0, false
function playdate.AButtonHeld() held_calls = held_calls + 1 end
function playdate.update()
  frames = frames + 1
  if playdate.buttonIsPressed(playdate.kButtonA) then keyed = true end   -- tiny9 also runs the program once with no keys
  if playdate.buttonJustPressed(playdate.kButtonRight) then pressed_at[#pressed_at + 1] = frames end
  if playdate.buttonJustReleased(playdate.kButtonRight) then released_at[#released_at + 1] = frames end
  gfx.sprite.update()
  playdate.timer.updateTimers()
  if frames == 1 then check(table.concat(drawn, ",") == "-3,0,5,10", "sprite z order: " .. table.concat(drawn, ",")) end
  if frames == 50 then
    -- The test run presses RIGHT in frames 3 and 4 and A from frame 5 on (emulators/playdate/test.sh).
    check(not keyed or (#pressed_at == 1 and #released_at == 1 and released_at[1] == pressed_at[1] + 2), "buttonJustPressed/Released fire once per edge: " .. #pressed_at .. "/" .. #released_at)
    check(not keyed or held_calls == 1, "AButtonHeld is called once, after the button has been held for a second: " .. held_calls)
    check(fired == 1, "performAfterDelay fired once")
    check(args_ok, "timer.new passes its extra arguments to the callback")
    check(timer_arg_ok, "a timer callback without arguments gets the timer")
    check(tt.timeLeft == 0, "timeLeft is 0 after the end")
    check(t.value == 100 or t.value > 90, "timer value")
    check(a:ended() and a:currentValue() == 10, "animator end")
    print(#fails == 0 and "PD-TEST OK" or ("PD-TEST FAIL: " .. table.concat(fails, ", ")))
  end
end
