# test.lua: game.lua with the art inlined, without the songs (size limit of plain Lua)
import os
g = open("game.lua").read().split("\n")
n = 0
while g[n].startswith("--"): n += 1
pre = ["BLOBS = {}"]
pre.append('function hexblob(s) return (s:gsub("..", function(h) return string.char(tonumber(h, 16)) end)) end')
for f in ("art.idx", "art.sheet"):
    b = open("blobs/" + f, "rb").read()
    eq = "=" * 3
    if f.endswith(".idx"): pre.append(f'BLOBS["{f}"] = [{eq}[\n{b.decode()}]{eq}]')
    else: pre.append(f'BLOBS["{f}"] = hexblob("{b.hex()}")')
pre.append("function data(n) return BLOBS[n] end")
open("test.lua", "w").write("\n".join(g[:n] + pre + g[n:]))
