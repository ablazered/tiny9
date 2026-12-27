-- The old catalog is released and collected before the new one is read. The smallest launcher heap on a board cannot hold both.
function rescan()
  S.shelves, S.by_key, own_icon = {}, {}, {}
  collectgarbage()
  scan()
  note_seen()
end

local function activate(e, s)
  if e.special then
    if e.special == "rx" then open_rx() end
    sys_add(e.way)
  elseif not e.fit then start_launch(e, s) end
end

local function level_keys(s)
  local n, c = #S.shelves, cur_col()
  if S.level == 0 then
    S.si = list_step(S.si, n)
    if (confirm() or btnp(BTN_RIGHT, -1)) and #cur_shelf().items > 0 then S.level = 1 end
    keys({ a = #cur_shelf().items > 0 and tr("открыть") or nil })
    return
  end
  S.col[s.key] = list_step(c, #s.items)
  if btnp(BTN_LEFT, -1) or btnp(BTN_B, -1) then S.level = 0; return end
  local e = cur_item()
  if confirm() then activate(e, s) elseif btnp(BTN_X, -1) and not e.special then open_help(e) end
  keys({ a = (e.special and tr("открыть")) or (not e.fit and tr("играть")) or nil, b = tr("назад"), x = not e.special and tr("подробно") or nil })
end

local function draw_two(s, c)
  local gw = S.level == 0 and L.gw or L.nw
  local mw = L.left - gw
  column(0, gw - 1, #S.shelves, S.si, function(i, x, y, w)
    local sh = S.shelves[i]
    if S.level == 0 then row(x, y, w, sh.name, group_icon(sh), i == S.si, true, sh.key ~= "add" and tostring(#sh.items) or nil)
    else row(x, y, w, short_name(sh.name, w - 6), nil, i == S.si, false) end
  end)
  rectfill_wh(gw - 1, 0, 1, L.h)
  column(gw, mw, #s.items, S.level == 1 and c or nil, function(i, x, y, w)
    local e = s.items[i]
    row(x, y, w, e.name, item_icon(e), i == c and S.level == 1, S.level == 1)
  end)
  rectfill_wh(L.left, 0, 1, L.h)
  if S.level == 0 then pane_group(s, L.left + 6, L.rw - 8)
  else pane_game(s.items[c], c, #s.items, L.left + 6, L.rw - 8) end
end

local function draw_one(s, c)
  local foot = L.h - FH - 1
  rule(0, foot - 1, L.w)
  if S.level == 0 then
    column(0, L.w, #S.shelves, S.si, function(i, x, y, w) row(x, y, w, S.shelves[i].name, nil, i == S.si, true, S.shelves[i].key ~= "add" and tostring(#S.shelves[i].items) or nil) end, 0, foot - 1)
    print(fit_words(group_desc(s):match("^(.-%.)%s") or group_desc(s), L.w - 2), 1, foot + 1)
    return
  end
  rectfill_wh(0, 0, L.w, FH); color(0)
  local pos = c .. "/" .. #s.items
  print(pos, L.w - text_width(pos) - 1, 0)
  print("< " .. short_name(s.name, L.w - text_width(pos) - text_width("< ") - L.fw - 2), 1, 0)
  color(7)
  column(0, L.w, #s.items, c, function(i, x, y, w) row(x, y, w, s.items[i].name, nil, i == c, true) end, FH, foot - 1 - FH)
  print(fit_words(card_line(s.items[c]), L.w - 2), 1, foot + 1)
end

screens.shelf = {
  update = function() level_keys(cur_shelf()) end,
  draw = function()
    cls(0); color(7)
    local s, c = cur_shelf(), cur_col()
    if L.one then draw_one(s, c) else draw_two(s, c) end
  end,
}
