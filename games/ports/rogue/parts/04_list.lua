-- Flat level map arrays: PCH characters, PFL flags, PMO monsters.
PCH, PFL, PMO = {}, {}, {}
function pidx(y, x) return (x << 5) + y end
function chat(y, x) return PCH[(x << 5) + y] end
function flat(y, x) return PFL[(x << 5) + y] end
function moat(y, x) return PMO[(x << 5) + y] end
function winat(y, x) local m = PMO[(x << 5) + y]; if m ~= nil then return m.t_disguise end return PCH[(x << 5) + y] end
function new_list() return { h = nil } end

function _detach(list, item)
  if list.h == item then list.h = item.l_next end
  if item.l_prev ~= nil then item.l_prev.l_next = item.l_next end
  if item.l_next ~= nil then item.l_next.l_prev = item.l_prev end
  item.l_next = nil
  item.l_prev = nil
end
detach = _detach
function attach(list, item)
  if list.h ~= nil then
    item.l_next = list.h
    list.h.l_prev = item
    item.l_prev = nil
  else
    item.l_next = nil
    item.l_prev = nil
  end
  list.h = item
end
function discard(item) end
function free_list(list)
  while list.h ~= nil do
    local item = list.h
    list.h = item.l_next
    discard(item)
  end
end
function new_item()
  return { l_next = nil, l_prev = nil, o_type = 0, o_pos = { x = 0, y = 0 }, o_text = nil, o_launch = 0, o_packch = 0,
           o_damage = "", o_hurldmg = "", o_count = 0, o_which = 0, o_hplus = 0, o_dplus = 0, o_arm = 0, o_flags = 0,
           o_group = 0, o_label = nil }
end
function unctrl(c) if c < 32 then return "^" .. string.char(c + 64) elseif c == 127 then return "^?" end return string.char(c) end
