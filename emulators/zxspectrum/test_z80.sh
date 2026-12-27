#!/bin/sh
# Z80 core tests: prelim.com (T-states checked) and the zexdoc / zexall instruction exercisers (Frank Cringle, GPL-2),
# fetched from the pinned commit of github.com/superzazu/z80 (MIT) into build/zx/test; never stored in the repository.
# No network and no cached file: SKIP, rc 0. Usage: sh emulators/zxspectrum/test_z80.sh [zexall]   (zexdoc runs by default)
set -eu
cd "$(dirname "$0")/../../engine"
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-python3}"   # a Python with the ziglang module (pip install ziglang)
T=build/zx/test
P=../emulators/zxspectrum
REV=d64fe10a2274e5e40019b1086bf7d8990cbc5f23
mkdir -p $T
fetch() {
    [ -f "$T/$1" ] || curl -fsL --max-time 30 -o "$T/$1" "https://raw.githubusercontent.com/superzazu/z80/$REV/roms/$1" 2>/dev/null || rm -f "$T/$1"
    [ -f "$T/$1" ] || return 1
    [ "$(sha256sum "$T/$1" | cut -d' ' -f1)" = "$2" ] || { rm -f "$T/$1"; echo "FAIL: $1 differs from its pinned SHA-256"; echo "z80: FAILED"; exit 1; }
}
$PY -W ignore -m ziglang cc -std=c11 -O2 -Wall -Wextra -Werror ../emulators/common/z80_main.c ../emulators/common/z80_cb.c ../emulators/common/z80_ed.c $P/test_z80.c -o $T/test_z80
FAIL=0
if fetch prelim.com 3b3578f19030a4df7e25ce852f763af26053b12582a576c4dffb014aa7c590d1; then
    $T/test_z80 $T/prelim.com > $T/prelim.log || FAIL=1
    tail -2 $T/prelim.log
else echo "SKIP: z80 test ROMs not available (no network); instruction tests not run"; exit 0; fi
if [ "${1:-}" = zexall ]; then N=zexall.cim H=af7e5d86146d390a68440fb85668648f14a648602da29a1816d2ef11459411ae
else N=zexdoc.cim H=10b7c3972ff6765712ed160e5bd8750e4a13642f62b75711e062ef06a7f2f7b5; fi
if fetch $N $H; then
    $T/test_z80 $T/$N > $T/$N.log || FAIL=1
    grep -c " OK" $T/$N.log | sed 's/^/zex tests OK: /'
    if grep -q "ERROR" $T/$N.log; then grep ERROR $T/$N.log; FAIL=1; fi
    tail -2 $T/$N.log
else echo "SKIP: $N not available (no network); the instruction exerciser was not run"; fi
# differential test against the reference core's source (z80.c / z80.h, MIT), renamed so that both cores link into one program
getsrc() {
    [ -f "$T/ref_$1" ] || curl -fsL --max-time 30 -o "$T/ref_$1" "https://raw.githubusercontent.com/superzazu/z80/$REV/$1" 2>/dev/null || rm -f "$T/ref_$1"
    [ -f "$T/ref_$1" ]
}
if getsrc z80.c && getsrc z80.h; then
    sed -e 's/\bz80_step\b/z80_step_ref/g' $T/ref_z80.h > $T/z80ref.h
    sed -e 's/#include "z80.h"/#include "z80ref.h"/' -e 's/\bz80_step\b/z80_step_ref/g' $T/ref_z80.c > $T/z80ref.c
    $PY -W ignore -m ziglang cc -std=c11 -O2 -Wno-everything -I$P -I$T ../emulators/common/z80_main.c ../emulators/common/z80_cb.c ../emulators/common/z80_ed.c $P/test_z80_diff.c $T/z80ref.c -o $T/diff
    $T/diff 300000 > $T/diff.log || FAIL=1
    tail -3 $T/diff.log
else echo "SKIP: reference core not available (no network); differential test not run"; fi
[ $FAIL -eq 0 ] && echo "z80: ALL PASSED" || { echo "z80: FAILED"; exit 1; }
