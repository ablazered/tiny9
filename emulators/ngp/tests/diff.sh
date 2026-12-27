#!/bin/sh
# diff.sh - the processor and the free games in this machine and in NgpCraft Emulator (Tixul, MIT, whose author compared it with a console), side by side. Run from anywhere; needs git, network, about 5 minutes.
#   1. diff_tlcs: random instructions, one at a time: registers, flags, memory, time
#   2. diff_frame: each game for 1500 frames with the same buttons: the share of equal pixels
set -eu
cd "$(dirname "$0")/../../../engine"
. tools/env.sh
P=../emulators/ngp; B=build/ngp; Z=../emulators/zxspectrum; R=$B/src/ngpcraft
[ -f $B/runner ] || sh $P/build_native.sh
"$PY" tools/fetch.py git $R https://github.com/Tixul/Ngpcraft_emulator a73ca3dc8a4a40c81aacfd118ea86cae89569072
[ -f $B/libngpc.so ] || $CC -x c++ -std=c++17 -O2 -w -fPIC -shared -fno-sanitize=undefined -I$R/cpp/include $R/cpp/src/*.cpp -lc++ -o $B/libngpc.so
F="-std=gnu11 -O2 -Wall -Wextra -fno-sanitize=undefined -I$R/cpp/include"
$CC $F -DBYTE_WAIT=0 $P/tests/diff_tlcs.c $P/tlcs.c -ldl -o $B/diff_tlcs
$CC $F -DTLCS_COUNT $P/tests/diff_frame.c $P/ngp_core.c $P/ngp_flash.c $P/ngp_video.c $P/ngp_psg.c $P/tlcs.c $B/bios.c ../emulators/common/z80_main.c ../emulators/common/z80_cb.c ../emulators/common/z80_ed.c -ldl -o $B/diff_frame
fail=0
for seed in 1 2 3; do $B/diff_tlcs $B/libngpc.so 300000 $seed 20 > $B/diff_tlcs.log || { fail=1; head -20 $B/diff_tlcs.log; }; grep "^compared" $B/diff_tlcs.log; done
mkdir -p $B/diff
for g in $B/src/games/*.ng[pc]; do echo "$(basename "$g"): $($B/diff_frame $B/libngpc.so $B/src/bios_hle.bin "$g" 1500 500 $B/diff 300:16 310:0 400:64 410:0 450:16 455:0 600:24 640:20 700:8 | tail -1)"; done
[ $fail = 0 ] && echo "diff.sh: OK" || { echo "diff.sh: FAILED"; exit 1; }
