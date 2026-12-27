#!/bin/sh
# build.sh: main.lua from src/*.lua and the glyphs of art/glyphs.py
set -eu
cd "$(dirname "$0")"
"${PY:-python3}" - <<'P'
import re
g = dict(re.findall(r"G_(\w+) = \[==\[(.*?)\]==\]", open("art/glyphs.lua").read()))
out = [open("src/head.lua").read(), "\nFIRST_DEAL = 3879               -- an easy one: 33 moves, no free cell needed (tools/easy.lua)\n\n-- the pictures, written by art/glyphs.py: ranks and suits by height, the faces J, Q, K\n"]
for k in "R18 R16 R12 R7 R5 S27 S17 S15 S11 S7 S5 FACE".split():
    out.append('G_%s = [==[%s]==]\n' % (k, g[k]))
for f in ("rules", "solver", "table", "game"):
    out.append("\n" + open("src/%s.lua" % f).read())
open("main.lua", "w").write("".join(out))
P
