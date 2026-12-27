function M.row(y)
  sheet(1)
  local bytes = {}
  for k = 0, 63 do
    local b = 0
    for i = 0, 7 do b = b << 1 | (sget(k * 8 + i, y) ~= 0 and 1 or 0) end
    bytes[k + 1] = b
  end
  sheet(0)
  return string.char(table.unpack(bytes))
end
