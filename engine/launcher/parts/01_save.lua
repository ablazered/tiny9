local SAVE_MAGIC = 0x4C45
local SAVE_MAX = 1900               -- bytes. The launcher's save stays below 2048 bytes in the save image.
local MAX_OPENERS = 16
local MAX_SEEN = 256

local function save_state()
  local f = S.focus or { target = "", name = "", launch = false }
  local ext = {}
  for x in pairs(S.opener) do ext[#ext + 1] = x end
  table.sort(ext)
  while #ext > MAX_OPENERS do table.remove(ext) end
  local parts = { string.pack("<I2s1s1B", SAVE_MAGIC, S.last, S.shelf, #ext) }
  for _, x in ipairs(ext) do parts[#parts + 1] = string.pack("<s1s1", x, S.opener[x]) end
  parts[#parts + 1] = string.pack("<s1s1B", f.target, f.name, f.launch and 1 or 0)
  local seen = {}
  for h in pairs(S.seen or {}) do seen[#seen + 1] = h end
  table.sort(seen)
  while #seen > MAX_SEEN do table.remove(seen) end
  parts[#parts + 1] = string.pack("<I2", #seen)
  for _, h in ipairs(seen) do parts[#parts + 1] = string.pack("<I2", h) end
  local head = table.concat(parts)
  local size, n, hist = #head + 1, 0, {}
  for _, h in ipairs(S.hist) do
    local rec = string.pack("<s1I4", h.key, h.t)
    if size + #rec > SAVE_MAX then break end
    hist[#hist + 1] = rec; size = size + #rec; n = n + 1
  end
  save_put(0, head .. string.char(n) .. table.concat(hist))
end

local function read_state(raw)
  local magic, last, shelf, nx, pos = string.unpack("<I2s1s1B", raw)
  if magic ~= SAVE_MAGIC then return end
  local opener = {}
  for _ = 1, nx do
    local x, id
    x, id, pos = string.unpack("<s1s1", raw, pos)
    opener[x] = id
  end
  local target, name, launch, ns, n
  target, name, launch, ns, pos = string.unpack("<s1s1BI2", raw, pos)
  local seen = {}
  for _ = 1, ns do
    local h
    h, pos = string.unpack("<I2", raw, pos)
    seen[h] = true
  end
  n, pos = string.unpack("B", raw, pos)
  local hist = {}
  for i = 1, math.min(n, MAX_HISTORY) do
    local key, t
    key, t, pos = string.unpack("<s1I4", raw, pos)
    hist[i] = { key = key, t = t }
  end
  S.last, S.shelf, S.hist, S.opener, S.seen = last, shelf, hist, opener, seen
  S.focus = target ~= "" and { target = target, name = name, launch = launch == 1 } or nil
end

local function load_state()
  local raw = save_get(0, SAVE_MAX + 100)
  if raw then pcall(read_state, raw) end
end

local function played_at(key)
  for _, h in ipairs(S.hist) do if h.key == key then return h.t ~= 0 and h.t or nil end end
end

local function remember(cart, shelf)
  S.last, S.shelf = cart.key, shelf.key
  for i = #S.hist, 1, -1 do
    if S.hist[i].key == cart.key then table.remove(S.hist, i) end
  end
  table.insert(S.hist, 1, { key = cart.key, t = clock() })
  while #S.hist > MAX_HISTORY do table.remove(S.hist) end
  save_state()
end

local function restore()
  S.mode, S.si, S.col, S.level = "shelf", 1, {}, 0
  local s, i = shelf_by_key(S.shelf)
  if not s then return end
  S.si, S.level = i, 1
  S.col[s.key] = item_index(s, S.last) or 1
end
