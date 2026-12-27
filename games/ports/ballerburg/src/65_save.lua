SAVE_MARK = 19870429
SAVE_SIDE, SAVE_TRAIL, SAVE_PICTURE = 60, 140, 4096

SAVE_ROWS = 24                                -- Rows packed per frame. Packing the whole picture takes too long for one frame.

-- step_save packs the picture over the next frames. Nothing may draw on the world meanwhile, so shots and the market wait (update_turn).
function save_match()
  local a, at = array(1024, "i32"), 0
  local function put(v) a[at] = v at += 1 end
  put(SAVE_MARK) put(W) put(H) put(turn) put(wind)
  for i = 1, 6 do put(price[i]) end
  for n = 0, 1 do
    at = 20 + n * SAVE_SIDE
    local l, fl = last_shot[n], flag[n]
    put(who[n]) put(castle[n]) put(by[n]) put(gold[n]) put(powder[n]) put(balls[n]) put(people[n]) put(tax[n]) put(visits[n]) put(streak[n]) put(last_line[n] or -1) put(sel[n])
    put(fl and 1 or 0) put(l and l.ang or -1) put(l and l.pow or -1)
    for i = 0, 4 do local m = mines[n][i] put(m and m.x or -1) put(m and m.y or -1) end
    for g in all(guns[n]) do put(g.alive and 1 or 0) put(g.ang) put(g.pow) end
    at = SAVE_TRAIL + n * 440
    local p = trail[n] or {}
    local k = min(#p, 438)
    put(k)
    for i = 1, k do a[at + i - 1] = p[i] end
  end
  saving = {numbers = a, y = 0, rows = {}}
end
-- The store changes in one update, when all parts are ready. Leaving the match before that update keeps the previous save.
function step_save()
  local s, bytes = saving, (W + 7) \ 8
  if s.y < H then
    local h = min(SAVE_ROWS, H - s.y)
    sheet(WORLD)
    add(s.rows, sub(sheetpack(0, s.y, W, h), 1, bytes * h))      -- Keep only the ink plane. The mask plane follows it in the packed data.
    s.y += h
  else
    save_put(0, s.numbers:pack())
    for i, r in ipairs(s.rows) do save_put(SAVE_PICTURE + (i - 1) * SAVE_ROWS * bytes, r) end
    saving = nil
  end
end
function forget_match() saving = nil save_put(0, "\0\0\0\0") end

function load_match()
  local s = save_get(0, SAVE_PICTURE)
  if not s then return false end
  local a, at = array(1024, "i32", s), 3
  if a[0] ~= SAVE_MARK or a[1] ~= W or a[2] ~= H then return false end
  local function get() at += 1 return a[at - 1] end
  turn, wind = get(), get()
  for i = 1, 6 do price[i] = get() end
  sheet(WORLD, save_get(SAVE_PICTURE, (W + 7) \ 8 * H), W, H)
  for n = 0, 1 do
    at = 20 + n * SAVE_SIDE
    who[n], castle[n], by[n], gold[n], powder[n], balls[n], people[n], tax[n], visits[n], streak[n], last_line[n], sel[n] = get(), get(), get(), get(), get(), get(), get(), get(), get(), get(), get(), get()
    local c = CASTLES[castle[n]]
    flag[n] = get() == 1 and {x = side_x(n, c.flag[1]), y = by[n] - c.flag[2]} or nil
    local ang, pow = get(), get()
    last_shot[n] = pow > 0 and {ang = ang, pow = pow} or nil
    mines[n], guns[n], trail[n] = {}, {}, {}
    for i = 0, 4 do local x, y = get(), get() if y > 0 then mines[n][i] = {x = x, y = y} end end
    for i, g in ipairs(c.guns) do
      local gun = new_gun(n, g)
      gun.alive, gun.ang, gun.pow = get() == 1, get(), get()
      guns[n][i] = gun
    end
    at = SAVE_TRAIL + n * 440
    for i = 1, get() do add(trail[n], get()) end
  end
  me = turn % 2
  return true
end
