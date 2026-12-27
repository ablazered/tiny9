-- launcher: the shell cart (id "launcher"), built into the page. Only this program has the sys_* functions (tools/api.def, group sys). Parts are joined in file order by build.sh and test.sh. Later parts use the locals of earlier ones. hints: yes controls: dpad=choose A=play B=back X=details
-- hints: yes
-- controls: dpad=choose A=play B=back X=details
local MAX_RECENT, MAX_HISTORY = 8, 24
-- Texts in tr() are Russian keys. Translations to other languages are in core/lang_shell*.inc.
local tr = sys_tr
local function kind(t) return t == 1 and "C" or t == 2 and "Lua" or tr("данные") end
local screens = {}
local S = {
  shelves = {},                     -- Group: { key, name, items, opens }. Item: catalog entry or launcher row { special = "file" | "wifi" | "rx", way = ADD_* }.
  by_key = {},
  mode = "shelf", si = 1,
  level = 0,
  col = {},
  last = "", shelf = "",
  hist = {},                        -- Last launches { key, t }, newest first. t is clock() at launch, or 0 on the console, which has no clock.
  opener = {},
  focus = nil,
  seen = nil,                       -- hash of a game -> true: the player's own games already seen. nil: none recorded yet (all games in the catalog count as seen).
  fresh = {},
  arrived = {},
  saves = nil,
}

local NAME_LATIN = { ["pole-chudes"] = "Wheel of Fortune (RU)" }

local function sys_list()
  local out = {}
  local cyrillic = sys_lang() == "ru" or sys_lang() == "uk"
  for i = 0, sys_count() - 1 do
    out[#out + 1] = {
      key = sys_text(i, SYS_KEY), id = sys_text(i, SYS_ID), name = sys_text(i, SYS_NAME), target = sys_text(i, SYS_TARGET), shelf = sys_text(i, SYS_SHELF):match("^%s*(.-)%s*$"), opens = sys_text(i, SYS_OPENS),
      type = sys_num(i, SYS_TYPE), version = sys_num(i, SYS_VERSION), size = sys_num(i, SYS_SIZE),
      layer = sys_num(i, SYS_BUILTIN), dependents = sys_num(i, SYS_DEPENDENTS), crc = sys_num(i, SYS_CRC),
      fit = sys_fit(i),             -- Why the board profile cannot run the cart, or nil.
      idx = i,
    }
    local e = out[#out]             -- layer: 0 the user's own, 1 system (read-only), 2 from the device image (deletable, not in My games)
    e.builtin, e.mine = e.layer == 1, e.layer == 0
    if not (e.mine or cyrillic) then e.name = NAME_LATIN[e.id] or e.name end
  end
  return out
end

local function by_name(a, b)
  local x, y = string.lower(a.name), string.lower(b.name)
  if x ~= y then return x < y end
  return a.key < b.key
end

local function kb(n)
  local mark, b, k, m = tr(","), tr("Б"), tr("КБ"), tr("МБ")
  if n < 1024 then return n .. " " .. b end
  if n < 1048576 then return string.format("%d%s%d %s", n // 1024, mark, n % 1024 * 10 // 1024, k) end
  return string.format("%d%s%d %s", n // 1048576, mark, n % 1048576 * 10 // 1048576, m)
end

local SHELF_NAME = {}
local function shelf_names() SHELF_NAME = { Classics = tr("Классика"), Examples = tr("Примеры"), Music = tr("Музыка") } end

-- of the global table FEATURED in that order, then by name the carts of the shelves named in FEATURED_SHELVES, which are no groups of their own: the build of
-- The build appends the FEATURED, FEATURED_SHELVES and SHELF_ORDER tables to the launcher source.
local function scan()
  shelf_names()
  local rows, progs, kids, by_key, own, opens = {}, {}, {}, {}, {}, {}
  for _, e in ipairs(sys_list()) do
    if string.sub(e.key, 1, 2) == "h/" then
      rows[e.id] = rows[e.id] or {}
      table.insert(rows[e.id], e)
    else
      by_key[e.key] = e
      if e.type == 3 then
        kids[e.target] = kids[e.target] or {}
        table.insert(kids[e.target], e)
      else
        progs[#progs + 1] = e
      end
    end
  end
  local named, shelves, plats, merged, into = {}, {}, {}, {}, {}
  for _, n in ipairs(FEATURED_SHELVES or {}) do into[n] = true end
  -- Only a WASM program can be an emulator platform. Data carts of a Lua program are blob packs, not games.
  local function platform(e) return e.type == 1 and (kids[e.id] ~= nil or e.opens ~= "") end
  local games_tag = {}
  for _, e in ipairs(progs) do if not platform(e) and e.shelf ~= "" then games_tag[e.shelf] = true end end
  local function on_shelf(e, tag)
    tag = tag or e.shelf
    if into[tag] then merged[#merged + 1] = e
    elseif tag ~= "" or not e.mine then
      if not named[tag] then named[tag] = { tag = tag, key = "s/" .. tag, name = tag ~= "" and (SHELF_NAME[tag] or tag) or tr("Другие"), items = {} }; shelves[#shelves + 1] = named[tag] end
      table.insert(named[tag].items, e)
    end
  end
  for _, e in ipairs(progs) do
    if e.id == "music" and not e.mine then e.name = SHELF_NAME.Music end
    if rows[e.id] and not e.builtin then
      e.versions = rows[e.id]
      table.sort(e.versions, function(a, b) return a.version > b.version end)
    end
    if e.opens ~= "" then opens[#opens + 1] = e.opens end
    local games = e.type == 1 and kids[e.id] or nil
    if games then
      e.kids = games
      table.sort(games, by_name)
      for _, k in ipairs(games) do k.platform = e; k.fit = k.fit or e.fit; if k.mine then own[#own + 1] = k end end
    end
    e.opener = platform(e) and e.opens ~= "" and not (e.shelf ~= "" and games_tag[e.shelf])
    if not platform(e) or (e.shelf ~= "" and games_tag[e.shelf]) then
      if e.mine then own[#own + 1] = e end
      on_shelf(e)
      for _, k in ipairs(games or {}) do                -- A built-in data cart of a program that opens no files is the program's own data (e.g. Doom's WAD), not a game.
        if k.mine or e.opens ~= "" then on_shelf(k, e.shelf) end
      end
    elseif games then
      plats[#plats + 1] = { tag = e.shelf ~= "" and e.shelf or e.name, key = "p/" .. e.id, name = e.name, items = games, opens = e.opens }
    end
  end
  for _, s in pairs(named) do table.sort(s.items, by_name) end
  local rank, at = {}, 0
  for _, n in ipairs(SHELF_ORDER or {}) do
    if n == "*" then at = 101 else at = at + 1; rank[n] = at end
  end
  rank[""] = 101
  for _, g in ipairs(plats) do shelves[#shelves + 1] = g end
  table.sort(shelves, function(a, b)
    local x, y = rank[a.tag] or 100, rank[b.tag] or 100
    if x ~= y then return x < y end
    return by_name(a, b)
  end)
  local top = {}
  local recent = { key = "recent", name = tr("Недавние"), items = {} }
  for _, h in ipairs(S.hist) do
    local e = by_key[h.key]
    if e and (e.type ~= 3 or e.platform) and #recent.items < MAX_RECENT then recent.items[#recent.items + 1] = e end
  end
  if #recent.items > 0 then top[1] = recent end
  table.sort(own, by_name)
  if #own > 0 then top[#top + 1] = { key = "own", name = tr("Мои игры"), items = own } end
  local pick, seen = { key = "featured", name = tr("Лучшее"), items = {} }, {}
  for _, e in ipairs(progs) do seen[e.id] = e end
  local taken = {}
  for _, id in ipairs(FEATURED or {}) do local e = seen[id]; if e and e.opens == "" and not taken[e] then pick.items[#pick.items + 1] = e; taken[e] = true end end
  table.sort(merged, by_name)
  for _, e in ipairs(merged) do if not taken[e] then pick.items[#pick.items + 1] = e end end
  if #pick.items > 0 then top[#top + 1] = pick end
  local add = { key = "add", name = tr("Добавить игру"), items = {}, opens = table.concat(opens, " ") }
  for _, w in ipairs({ { "file", ADD_FILE, tr("Выбрать файл") }, { "wifi", ADD_WIFI, tr("Принять по Wi-Fi") }, { "rx", ADD_SOUND, tr("Принять звуком") } }) do
    if sys_add_can(w[2]) == 1 then add.items[#add.items + 1] = { special = w[1], way = w[2], key = "+" .. w[1], name = w[3], opens = add.opens } end
  end
  for _, s in ipairs(shelves) do top[#top + 1] = s end
  if #add.items > 0 or #top == 0 then top[#top + 1] = add end
  S.shelves, S.by_key, S.saves = top, by_key, nil
end

local function shelf_by_key(key)
  for i, s in ipairs(S.shelves) do if s.key == key then return s, i end end
end
local function item_index(s, key)
  for i, e in ipairs(s.items) do if e.key == key then return i end end
end
local function cur_shelf() return S.shelves[S.si] end
local function cur_col() local s = cur_shelf(); return math.max(1, math.min(S.col[s.key] or 1, #s.items)) end
local function cur_item() return cur_shelf().items[cur_col()] end

local function go(mode) S.mode = mode end
