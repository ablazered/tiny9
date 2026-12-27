#!/bin/sh
# build.sh: main.lua = the parts of src/ in order (one file for tiny9 check and pack)
cd "$(dirname "$0")"
cat src/main.lua src/guide.lua src/look.lua > main.lua
