-- Test code appended to the launcher. The probe writes a state summary to the save image at offset 2048 for tests/test_shell.c.
local bad_launch = sys_launch("no/such/key")

local bad, bad_what = 0, ""
local function inside(what, x, y, w, h)
  if x < 0 or y < 0 or x + w > width() or y + h > height() or what == "text '…'" then
    bad = bad + 1
    if bad_what == "" then bad_what = string.format("%s at %d,%d size %dx%d on a %dx%d screen (%s)", what, x, y, w, h, width(), height(), S.mode) end
  end
end
local real_sspr, real_clip = sspr, clip
local clipped = false
function sspr(sx, sy, sw, sh, dx, dy, dw, dh, ...) if not clipped then inside("sspr", dx, dy, dw or sw, dh or sh) end; return real_sspr(sx, sy, sw, sh, dx, dy, dw, dh, ...) end
function clip(x, y, w, h, ...) clipped = x ~= nil; if x then inside("clip", x, y, w, h) end; return real_clip(x, y, w, h, ...) end
local real_print, real_scaled, real_rect, real_rectfill, real_rect_wh, real_rectfill_wh, real_hline = print, text_scaled, rect, rectfill, rect_wh, rectfill_wh, hline
local function fh() return font() == 2 and 16 or 10 end
function print(s, x, y, c) inside("text '" .. s .. "'", x, y, text_width(s), fh()); return real_print(s, x, y, c) end
function text_scaled(s, x, y, sc) inside("text '" .. s .. "'", x, y, text_width(s) * sc, fh() * sc); return real_scaled(s, x, y, sc) end
function rect(x0, y0, x1, y1, c) inside("rect", x0, y0, x1 - x0 + 1, y1 - y0 + 1); return real_rect(x0, y0, x1, y1, c) end
function rectfill(x0, y0, x1, y1, c) inside("rectfill", x0, y0, x1 - x0 + 1, y1 - y0 + 1); return real_rectfill(x0, y0, x1, y1, c) end
function rect_wh(x, y, w, h, c) inside("rect", x, y, w, h); return real_rect_wh(x, y, w, h, c) end
function rectfill_wh(x, y, w, h, c) inside("rectfill", x, y, w, h); return real_rectfill_wh(x, y, w, h, c) end
function hline(x0, x1, y) inside("hline", x0, y, x1 - x0 + 1, 1); return real_hline(x0, x1, y) end
local real_pset, real_spr = pset, spr
function pset(x, y, c) inside("pset", x, y, 1, 1); return real_pset(x, y, c) end
function spr(img, x, y, ...) if type(img) ~= "number" then inside("spr", x, y, img.w, img.h) end; return real_spr(img, x, y, ...) end

if fit_words("Walk over a price tag", 20 * text_width("0")) ~= "Walk over a price…" then bad, bad_what = 1, "fit_words cuts a word" end
if fit_words("Walk over", 9 * text_width("0")) ~= "Walk over" then bad, bad_what = 1, "fit_words changes a text that fits" end
do
  local items = { { "a", "b" }, { "c" }, { "d", "e" } }
  local n5, all5 = items_fit(items, 5)
  local n4, all4 = items_fit(items, 4)
  local n3 = items_fit(items, 3)
  if n5 ~= 3 or not all5 or n4 ~= 2 or all4 or n3 ~= 1 then bad, bad_what = 1, "items_fit" end
end

local seen = {}
local real_update = _update
function _update()
  real_update()
  local mode = S.mode == "shelf" and (S.level == 0 and "groups" or "games") or S.mode
  seen[mode] = true
  local modes = {}
  for m in pairs(seen) do modes[#modes + 1] = m end
  table.sort(modes)
  local unfit, why, orphans = 0, "", 0
  for _, e in pairs(S.by_key) do if e.type == 3 and not e.platform then orphans = orphans + 1 end end
  for _, e in pairs(S.by_key) do if e.fit then unfit = unfit + 1; if why == "" then why = e.fit end end end
  local s, e = cur_shelf(), cur_item()
  if S.mode == "open" then s, e = op_group(), op_item()
  elseif S.mode == "open_ask" then s, e = { name = OP.name, items = {} }, OP.prog
  elseif S.mode == "arrived" then s, e = { name = "new", items = S.arrived }, S.arrived[1] end
  local names = {}
  for _, sh in ipairs(S.shelves) do names[#names + 1] = sh.name .. "=" .. #sh.items end
  save_put(2048, string.pack("<BBBBi4i4i4s1s1s1s1s1Bs1I2I2Bs1s2Bs1", #S.shelves, #s.items, cur_col(), orphans, bad_launch, sys_engine(), sys_free(),
    mode, s.name, e.name, S.last, S.shelf, unfit, why, width(), height(), math.min(bad, 255), bad_what, table.concat(names, "|"), math.min(e.dependents or 0, 255), table.concat(modes, " ")))
end
