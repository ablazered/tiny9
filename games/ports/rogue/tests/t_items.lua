test("item effects", function()
  local bad = 0
  for n, c in ipairs(ITEM_CASES) do
    local ok, text = pcall(item_case, c[1], c[2], c[3], c[4])
    if not ok then tick(); text = "ERROR " .. tostring(text) end
    if fnv(text) ~= c[5] then
      bad = bad + 1
      if bad <= 3 then note("MISMATCH case " .. n .. " seed " .. c[1] .. " type " .. c[2] .. " which " .. c[3] .. "\n" .. text) end
      expect(false, "item type " .. c[2] .. " which " .. c[3] .. " (seed " .. c[1] .. ") differs from the original")
    end
    tick()
  end
  note("item cases compared with the original: " .. #ITEM_CASES .. ", differing: " .. bad)
end)
