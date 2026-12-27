-- The save keeps a 16-bit FNV-1a hash of key and cart CRC-32 per seen game, so a new version of a game counts as added.
local function seen_hash(e)
  local h = 0x811C9DC5
  for i = 1, #e.key do h = ((h ~ e.key:byte(i)) * 0x01000193) & 0xFFFFFFFF end
  for i = 0, 3 do h = ((h ~ ((e.crc >> (8 * i)) & 255)) * 0x01000193) & 0xFFFFFFFF end
  return h & 0xFFFF
end

function note_seen()
  local own = shelf_by_key("own")
  local now, fresh, changed = {}, {}, S.seen == nil
  for _, e in ipairs(own and own.items or {}) do
    local h = seen_hash(e)
    now[h] = true
    if S.seen and not S.seen[h] then fresh[#fresh + 1] = e; changed = true end
  end
  for h in pairs(S.seen or {}) do if not now[h] then changed = true end end
  table.sort(fresh, function(a, b) return a.idx < b.idx end)
  S.seen, S.fresh = now, fresh
  if changed then save_state() end
end

local function entry_of_id(id)
  for _, e in pairs(S.by_key) do
    if (e.type ~= 3 and e.id == id) or (e.type == 3 and e.target .. "/" .. e.name == id) then return e end
  end
end

function note_played()
  local last = sys_last()
  local played = last and last ~= "launcher" and entry_of_id(last) or nil
  if played and (not S.hist[1] or S.hist[1].key ~= played.key) then
    table.insert(S.hist, 1, { key = played.key, t = clock() })
    while #S.hist > MAX_HISTORY do table.remove(S.hist) end
    save_state()
  end
  return played
end

-- The page starts a game right after installation, so no question is needed when `played` is the only new game.
function take_arrivals(played)
  local own, f, last = shelf_by_key("own"), S.focus, nil
  local becoming = f and focus_game(own, f)
  S.arrived = {}
  for _, e in ipairs(S.fresh) do
    if e == played then last = e
    elseif e ~= becoming and not e.fit then S.arrived[#S.arrived + 1] = e end
  end
  if last and #S.arrived > 0 then S.arrived[#S.arrived + 1] = last end
end

local function select_own(e)
  S.arrived = {}
  go("shelf")
  local s, si = shelf_by_key("own")
  if not s then return end
  S.si, S.level = si, 1
  S.col[s.key] = item_index(s, e.key)
  return s
end

function show_arrivals()
  if #S.arrived == 1 then go("arrived") else select_own(S.arrived[#S.arrived]) end
end

screens.arrived = {
  update = function()
    local e = S.arrived[1]
    if confirm() then
      local s = select_own(e)
      if s then start_launch(e, s) end
    elseif btnp(BTN_B, -1) then select_own(e) end
    keys({ a = tr("запустить"), b = tr("на полку") })
  end,
  draw = function()
    local e = S.arrived[1]
    ask_screen(e.name, item_icon(e), { tr("Игра установлена."), "", tr("Запустить сейчас?") })
  end,
}
