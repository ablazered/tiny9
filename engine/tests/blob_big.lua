-- This test needs the 1 MB blob from tests/gen_blobs.py.
local function want(i) return ((i - 1) * 31 + (i - 1) // 251) % 256 end

function _init()
  local b = data("big")
  assert(#b == 1048576, "len " .. #b)
  for k = 0, 1999 do
    local i = 1 + (k * 524287) % 1048576
    assert(b:byte(i) == want(i), "byte " .. i)
  end
  assert(b:byte(1048576) == want(1048576), "last byte")
  assert(b:sub(1048574, 1048576) == string.char(want(1048574), want(1048575), want(1048576)), "last bytes")
  assert(data("small"):sub(1, -1) == "tail", "second blob")
  ok = true
end
function _update() end
function _draw() if ok then pset(0, 0, 7) end end
