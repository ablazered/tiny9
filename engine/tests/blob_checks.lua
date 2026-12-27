-- Checks reads of data("name") against the blobs made by tests/gen_blobs.py.
local function eq(a, b, what)
  if a ~= b then error(what .. ": " .. tostring(a) .. " ~= " .. tostring(b), 2) end
end
local function fails(f, ...) return not pcall(f, ...) end

function blob_checks()
  local s = data("seq")
  eq(type(s), "userdata", "type")
  eq(#s, 1024, "len")
  eq(s:byte(1), 0, "byte 1") eq(s:byte(256), 255, "byte 256") eq(s:byte(257), 0, "byte 257") eq(s:byte(-1), 255, "byte -1")
  local a, b, c = s:byte(2, 4)
  eq(a, 1, "byte range") eq(b, 2, "byte range") eq(c, 3, "byte range")
  eq(select("#", s:byte(1025)), 0, "byte past the end")
  eq(select("#", s:byte(0)), 0, "byte 0")
  eq(select("#", s:byte(3, 2)), 0, "byte empty range")
  eq(select("#", s:byte(-5000, 3)), 3, "byte clamps the start")
  eq(select("#", s:byte(1020, 5000)), 5, "byte clamps the end")
  eq(s:sub(1, 3), "\0\1\2", "sub")
  eq(type(s:sub(1, 3)), "string", "sub type")
  eq(#s:sub(1, -1), 1024, "sub copy")
  eq(s:sub(1021, 5000), "\252\253\254\255", "sub clamps the end")
  eq(s:sub(5, 4), "", "sub empty")
  eq(s:sub(-2), "\254\255", "sub negative")
  eq(s:sub(0, 1), "\0", "sub 0")
  eq(s:sub(-5000, 1), "\0", "sub clamps the start")
  eq(s:unpack("<I2", 1), 256, "unpack at 1")
  eq(s:unpack("<I2", 255), 65534, "unpack at 255")

  local t = data("ints")
  local i4, u2, f, z, g, nxt = t:unpack("<i4 I2 f z >i2")
  eq(i4, -123456, "i4") eq(u2, 65535, "I2") eq(f, 1.5, "f") eq(z, "abc", "z") eq(g, -2, "i2") eq(nxt, 17, "next position")
  eq(t:unpack("<I2", 5), 65535, "unpack at offset")
  eq(t:unpack(">i2", -2), -2, "unpack negative position")
  eq(fails(t.unpack, t, "<i4", 15), true, "unpack past the end")
  eq(fails(t.unpack, t, "<i4", 18), true, "unpack position out of range")
  local za = data("za")
  eq(#za, 3, "za len")
  eq(fails(za.unpack, za, "z"), true, "z must not run on into the next blob")
  eq(za:unpack("c3"), "abc", "c3")

  eq(fails(function() s.x = 1 end), true, "write field")
  eq(fails(function() s[1] = 1 end), true, "write index")
  eq(fails(s.byte, s, "x"), true, "bad argument")
  eq(tostring(s), "data(1024 bytes)", "tostring")
  eq(data("seq"), s, "one userdata per name")
  eq(data("nope"), nil, "missing name")
  local names = data()
  eq(#names, 4, "names")
  eq(names[1] .. names[2] .. names[3] .. names[4], "seqintszazb", "name order")

  local sum = 0
  local function reads()
    for k = 1, 1000 do
      local x = data("seq")
      sum = sum + x:byte(k) + #x:sub(k, k + 3) + x:unpack("<I2", k) + #data()
    end
  end
  reads()                             -- Warm-up run: the string table may grow once.
  collectgarbage() collectgarbage()
  local before = collectgarbage("count")
  reads()
  collectgarbage() collectgarbage()
  local grew = collectgarbage("count") - before
  if grew > 2 then error("heap grew by " .. grew .. " KB over 1000 reads") end
  eq(sum > 0, true, "sum")
end
