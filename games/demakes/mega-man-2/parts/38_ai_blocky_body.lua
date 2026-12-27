-- Blocky's lower body ($32). e.state holds the parent slot.
E.AI[0x32] = function(e, slot)
  local par = E.ent[e.state]
  if not par or par.flags & 0x80 == 0 or par.flags & 0x08 ~= 0 then
    E.free(slot)
    return
  end
  e.x = par.x
  e.y = par.y + 8
  E.apply_alt(e)
end
