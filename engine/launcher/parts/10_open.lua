local OPEN_FEW, OPEN_POLL, OPEN_TRIES = 5, 30, 20     -- A file that is not in the catalog after OPEN_TRIES reads (about 10 s) was not installed (no room or refused), so the wait ends.
local OP = { name = "", ext = "", size = -1, groups = {}, si = 1, level = 0, col = {}, prog = nil }

local function ext_of(name) return (name:match("%.([%w]+)$") or ""):lower() end
local function base_of(name) return (name:gsub("%.[%w]+$", "")):match("^%s*(.-)%s*$") end
local function opens_ext(e, ext)
  for x in e.opens:gmatch("%S+") do if x == ext then return true end end
  return false
end
local function opens_line(e, ext)
  local out = opens_ext(e, ext) and { "." .. ext } or {}
  for x in e.opens:gmatch("%S+") do if x ~= ext then out[#out + 1] = "." .. x end end
  return table.concat(out, " ")
end

function open_name() return OP.name end

local function open_groups(ext)
  local fit, other = {}, {}
  for _, e in pairs(S.by_key) do
    if e.opener and not e.fit then table.insert(opens_ext(e, ext) and fit or other, e) end
  end
  table.sort(fit, by_name); table.sort(other, by_name)
  if #fit > OPEN_FEW and #other > 0 then
    return { { key = "fit", name = tr("Подходят"), items = fit }, { key = "other", name = tr("Другие"), items = other } }
  end
  local all = {}
  for _, e in ipairs(fit) do all[#all + 1] = e end
  for _, e in ipairs(other) do all[#all + 1] = e end
  return { { key = "all", name = tr("Программы"), items = all } }
end

local function op_group() return OP.groups[OP.si] end
local function op_col() local g = op_group(); return math.max(1, math.min(OP.col[g.key] or 1, #g.items)) end
local function op_item() return op_group().items[op_col()] end

local function program(id)
  for _, e in pairs(S.by_key) do if e.opener and e.id == id and not e.fit then return e end end
end

function open_file(name)
  OP.name, OP.ext, OP.size = name, ext_of(name), sys_file_size()
  OP.groups, OP.si, OP.col = open_groups(OP.ext), 1, {}
  OP.level = #OP.groups > 1 and 0 or 1
  if #OP.groups[1].items == 0 then sys_file_open(nil); return end
  OP.prog = program(S.opener[OP.ext] or "")
  go(OP.prog and "open_ask" or "open")
end

local function answer(launch)
  if OP.ext ~= "" and #OP.ext <= 8 then S.opener[OP.ext] = OP.prog.id end      -- Only extensions that fit an opens record (docs/cart.md) are saved: the C shell reads the same save.
  S.focus = { target = OP.prog.id, name = base_of(OP.name), launch = launch }
  save_state()
  go("shelf")
  sys_file_open(OP.prog.id)
end

-- Match the same name, else the longest name that begins the file name, because the host cuts long names.
function focus_game(s, f)
  local best
  for _, e in ipairs(s and s.items or {}) do
    if e.target == f.target and e.name ~= "" then
      if e.name == f.name then return e end
      if f.name:find(e.name, 1, true) == 1 and (not best or #e.name > #best.name) then best = e end
    end
  end
  return best
end

function find_focus()
  local f = S.focus
  if not f then return end
  local s, si = shelf_by_key("own")
  local e = focus_game(s, f)
  if not e then return end
  S.focus = nil; save_state()
  if S.mode ~= "shelf" then return end
  S.si, S.level = si, 1
  S.col[s.key] = item_index(s, e.key)
  if f.launch and not e.fit then start_launch(e, s) end
end

local function pane_open(e, x, w)
  local y = 3
  print(ellipsize(tr("Где открыть файл?"), w), x, y + 3)
  y = y + 20
  font(2)
  local lines = name_lines(OP.name, w // text_width("0"), 2)
  for _, s in ipairs(lines) do print(s, x, y); y = y + 17 end
  font(0)
  rule(x, y + 1, w); y = y + 5
  local cols = w // L.fw
  local fits = opens_ext(e, OP.ext)
  local verdict = fits and tr("%s открывает .%s"):format(e.name, OP.ext)
    or OP.ext == "" and tr("%s: файл без расширения может не открыться"):format(e.name)
    or tr("%s не рассчитан на .%s: файл может не открыться"):format(e.name, OP.ext)
  local foot = L.h - 2 * (FH + 1) - 3
  local sy = OP.size >= 0 and foot - 6 - FH or foot - 4
  para(wrap_text(verdict, cols), x, y, math.max((sy - y) // (FH + 1), 1), cols)
  if OP.size >= 0 then print(ellipsize(tr("Размер: ") .. kb(OP.size), w), x, sy) end
  rule(x, foot - 4, w)
  print(ellipsize(tr("Открывает файлы:"), w), x, foot)
  print(ellipsize(opens_line(e, OP.ext), w), x, foot + FH + 1)
end

local CHECK = sprite({ "......#", ".....##", "#...##.", "##.##..", ".###...", "..#...." })
local function check_mark(x, y, w, inv)
  if inv then drawmode("xor") end
  spr(CHECK, x + w - 3 - CHECK.w, y + (L.lrh - CHECK.h) // 2)
  drawmode("ink")
end
local function prog_row(e, x, y, w, sel, active, icon)
  local fits = active and opens_ext(e, OP.ext)
  row(x, y, w, e.name, icon and (ICON[e.id] or ICON.tiny9) or nil, sel, active, fits and "  " or nil)
  if fits then check_mark(x, y, w, sel) end
end

screens.open = {
  update = function()
    local g, c = op_group(), op_col()
    local two = #OP.groups > 1
    if OP.level == 0 then
      OP.si = list_step(OP.si, #OP.groups)
      if confirm() or btnp(BTN_RIGHT, -1) then OP.level = 1 end
      if btnp(BTN_B, -1) then sys_file_open(nil); go("shelf") end
      keys({ a = tr("открыть"), b = tr("отмена") })
      return
    end
    OP.col[g.key] = list_step(c, #g.items)
    if two and (btnp(BTN_LEFT, -1) or btnp(BTN_B, -1)) then OP.level = 0; return end
    if btnp(BTN_B, -1) then sys_file_open(nil); go("shelf"); return end
    if confirm() then OP.prog = op_item(); go("open_ask") end
    keys({ a = tr("выбрать"), b = two and tr("назад") or tr("отмена") })
  end,
  draw = function()
    cls(0); color(7)
    local g, c = op_group(), op_col()
    if L.one then
      local foot = L.h - FH - 1
      rectfill_wh(0, 0, L.w, FH); color(0)
      print(ellipsize(tr("Открыть %s"):format(OP.name), L.w - 2), 1, 0)
      color(7)
      rule(0, foot - 1, L.w)
      if OP.level == 0 then
        column(0, L.w, #OP.groups, OP.si, function(i, x, y, w) row(x, y, w, OP.groups[i].name, nil, i == OP.si, true, tostring(#OP.groups[i].items)) end, FH, foot - 1 - FH)
        print(ellipsize(g.items[1].name .. " " .. opens_line(g.items[1], OP.ext), L.w - 2), 1, foot + 1)
      else
        column(0, L.w, #g.items, c, function(i, x, y, w) prog_row(g.items[i], x, y, w, i == c, true, false) end, FH, foot - 1 - FH)
        print(ellipsize(g.items[c].name .. " " .. opens_line(g.items[c], OP.ext), L.w - 2), 1, foot + 1)
      end
      return
    end
    local lx = 0
    if #OP.groups > 1 then
      local gw = OP.level == 0 and L.gw or L.nw
      column(0, gw - 1, #OP.groups, OP.si, function(i, x, y, w)
        local sh = OP.groups[i]
        if OP.level == 0 then row(x, y, w, sh.name, nil, i == OP.si, true, tostring(#sh.items))
        else row(x, y, w, short_name(sh.name, w - 6), nil, i == OP.si, false) end
      end)
      rectfill_wh(gw - 1, 0, 1, L.h)
      lx = gw
    end
    column(lx, L.left - lx, #g.items, OP.level == 1 and c or nil, function(i, x, y, w) prog_row(g.items[i], x, y, w, i == c and OP.level == 1, OP.level == 1, true) end)
    rectfill_wh(L.left, 0, 1, L.h)
    pane_open(OP.level == 1 and g.items[c] or g.items[1], L.left + 6, L.rw - 8)
  end,
}

function ask_screen(title, icon, texts)
  cls(0); color(7)
  title_bar(title)
  local y = L.body_y
  if not L.compact then spr(icon, L.pad, y); y = y + 20 end
  for _, s in ipairs(lines_of(texts)) do
    if y + FH > L.h then break end
    print(s, L.pad, y); y = y + L.rh
  end
end

screens.open_ask = {
  update = function()
    if confirm() then answer(true)
    elseif btnp(BTN_B, -1) then answer(false)
    elseif btnp(BTN_SELECT, -1) then go("open") end
    keys({ a = tr("запустить"), b = tr("на полку"), select = tr("другая") })
  end,
  draw = function()
    local e = OP.prog
    local texts = { tr("Откроется в программе %s."):format(e.name) }
    if OP.size >= 0 then texts[2] = tr("Размер: ") .. kb(OP.size) end
    texts[#texts + 1] = ""
    texts[#texts + 1] = tr("Запустить сейчас?")
    ask_screen(OP.name, ICON[e.id] or ICON.tiny9, texts)
  end,
}

-- A file replacing a same-named game does not change the number of carts, so every catalog read looks for the game.
local poll, tries = 0, 0
function wait_focus()
  if not S.focus then tries = 0; return end
  poll = poll + 1
  if poll < OPEN_POLL then return end
  poll, tries = 0, tries + 1
  if tries > OPEN_TRIES then S.focus = nil; save_state(); return end
  local e = cur_item()
  reselect(cur_shelf().key, e and e.key)
  find_focus()
end
