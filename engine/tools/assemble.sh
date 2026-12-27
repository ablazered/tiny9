#!/bin/sh
# Joins the Lua files in DIR into OUT. PARTS: globs under DIR in join order (default parts/*.lua). PARTS_SKIP: egrep of names to skip.
set -eu
D=$1; OUT=$2
mkdir -p "$(dirname "$OUT")"
for p in ${PARTS:-parts/*.lua}; do ls $D/$p; done | { if [ -n "${PARTS_SKIP:-}" ]; then grep -v -E "$PARTS_SKIP"; else cat; fi; } | xargs cat > "$OUT"
