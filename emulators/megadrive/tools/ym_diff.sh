#!/bin/sh
# Run from engine/. Arguments: YMFM_SRC OUT [SEEDS]. YMFM_SRC is a ymfm checkout at the commit named in md_ym.c.
set -eu
. tools/env.sh
P=../emulators/megadrive
mkdir -p "$2"
$CC -std=c11 -O2 -Wall -Wextra -Werror -c $P/md_ym.c -o "$2/md_ym.o"
$CC -std=c++17 -O2 -w -I$P -I"$1" $P/ym_diff.cpp "$1"/ymfm_opn.cpp "$1"/ymfm_ssg.cpp "$1"/ymfm_adpcm.cpp "$2/md_ym.o" -lc++ -o "$2/ym_diff"
"$2/ym_diff" ${3:-}
