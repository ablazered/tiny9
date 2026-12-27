-- Icons are up to 16x16. A row is 4 hex digits with the leftmost pixel in the highest bit.
local ICON = {}
local function icon(w, hex)
  local rows = {}
  for r in hex:gmatch("%x%x%x%x") do
    local v, s = tonumber(r, 16), {}
    for x = 15, 16 - w, -1 do s[#s + 1] = (v >> x) & 1 == 1 and "#" or "." end
    rows[#rows + 1] = table.concat(s)
  end
  return sprite(rows)
end
ICON.tiny9 = icon(16, "3ffc40029ff990099009900990099ff980019019b825901940023ffc")
ICON.chip8 = icon(16, "1ff8d18b1248d00b13c8d24b13c8d24b13c8d00b1008d00b1ff8")
ICON.zxspectrum = icon(15, "0db60db61b6c1b6c36d836d86db06db0db60db60")
ICON.gameboy = icon(12, "7fe08010bfd0a050a050a050a050bfd0801090d0b8d09610861080b081507fe0")
ICON.arduboy = icon(16, "7ffe800197e9bc2b9425842187ed80017ffe")
ICON.playdate = icon(15, "7fc0802ebfaaa0aaa0aea0a4bfa4802091a0b9a0902080207fc0")
ICON.nes = icon(16, "ffff80019001b8159001800186c18001ffff")
ICON.sega = icon(16, "7ffe80018001800180018c019e6d8c6d8001800180017ffe")
ICON.ngp = icon(16, "7ffe80018ff188118811b8159c1588118ff180017ffe")
ICON.megadrive = icon(16, "3ffc7ffef7fbe3eff7bffffffc3ff81f700e")
ICON.music = icon(15, "0ffe0ffe0c060c060c060c060c060c060c063c3c7c7cfcfcfcf87870")
ICON.dos = icon(16, "ffff8001a0019001880191e1a0018001ffff07e01ff8")
ICON.classics = icon(12, "7fe08010b0d0b0d086108f108610b0d0b0d080107fe0")
ICON.featured = icon(15, "01000380038007c0fffe7ffc3ff81ff01ff03c783838701c600c")
ICON.own = icon(16, "f8008800ffff80018001828187c187c18381810180018001ffff")
ICON.recent = icon(14, "0fc030304208420882048204838480044008400830300fc0")
ICON.add = icon(13, "7ff0800880088208820882089fc8820882088208800880087ff0")
ICON.rx = icon(14, "00c000c000cc18cc18cc1acc1adcdadcdadcdadc")
ICON.wifi = icon(15, "0fe0701c8fe2301807c0082003800380")
ICON.examples = icon(16, "18182004200420044002818140022004200420041818")
ICON.lua = icon(16, "7ffebffdbfcdbc4db83db01db01db83dbc7dbffd80019009b815900980017ffe")
ICON.c = icon(16, "7ffebffdbc3db99db9fdb9fdb9fdb99dbc3dbffd80019009b815900980017ffe")
ICON.file = icon(10, "fe008300828083c08040804080408040804080408040ffc0")

local function group_icon(s)
  local k = s.key
  local id = k:match("^p/(.+)") or (k:match("^s/(.+)") or ""):lower()
  return ICON[k] or ICON[id] or ICON.tiny9
end

-- Reading a cover header is slow, so at most 3 covers load per frame.
local own_icon, loads = {}, 0
local function load_icon(e)
  local w, h = sys_cover(e.idx, 2, 0, 0)
  local icon = false
  if w and w <= 16 and h <= 16 then
    local rows = {}
    for y = 0, h - 1 do
      local r = {}
      for x = 0, w - 1 do r[#r + 1] = sget(x, y) == 7 and "#" or "." end
      rows[#rows + 1] = table.concat(r)
    end
    icon = sprite(rows)
  end
  if w then sheet(2, 8, 8) end
  sheet(0)
  return icon
end

local SHELF_PLATFORM = { Arduboy = "arduboy", Playdate = "playdate" }
local function platform_icon(e)
  return ICON[e.platform and e.platform.id or SHELF_PLATFORM[e.shelf]] or ICON.tiny9
end

local function game_platform(e, maxw)
  if e.platform then return platform_icon(e), e.platform.name end
  if SHELF_PLATFORM[e.shelf] then return platform_icon(e), e.shelf end
  local name = kind(e.type)
  return ICON[name:lower()], text_width("Tiny9 " .. name) <= maxw and "Tiny9 " .. name or name
end

local SPECIAL_ICON = { rx = "rx", wifi = "wifi", file = "file" }
local function item_icon(e)
  if e.special then return ICON[SPECIAL_ICON[e.special]] end
  if e.type == 3 or SHELF_PLATFORM[e.shelf] then return platform_icon(e) end
  local c = own_icon[e.key]
  if c == nil and loads < 3 then loads = loads + 1; c = load_icon(e); own_icon[e.key] = c end
  return c or platform_icon(e)
end
