#!/bin/sh
set -e
# Indentation and whole-line comments after the header are stripped to keep the cart under the source limit.
cd "$(dirname "$0")"
cat src/*.lua | python3 -c '
import sys
lines = sys.stdin.read().split("\n")
out, head = [], True
for l in lines:
    t = l.strip()
    if head:
        if t == "" or t.startswith("--"):
            out.append(l); continue
        head = False
    if t == "" or (t.startswith("--") and not t.startswith("--[[")):
        continue
    out.append(t)
sys.stdout.write("\n".join(out) + "\n")
' > game.lua
python3 ../../../engine/tools/pack.py --type lua --min-heap 1650 --min-pool 480 --blob-dir blobs --shelf Featured --hints game.lua ksp.t9 > /dev/null
