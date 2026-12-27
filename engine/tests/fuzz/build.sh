#!/bin/sh
# Builds the fuzz targets into build/fuzz with GCC (AddressSanitizer, UndefinedBehaviorSanitizer, coverage of every branch and comparison). Linux, gcc 12 or newer.
#   sh tests/fuzz/build.sh && python3 tests/fuzz/seeds.py build/fuzz && mkdir -p build/fuzz/out-cart
#   build/fuzz/cart --fuzz build/fuzz/seeds-cart build/fuzz/out-cart 1800 262144        # seconds, longest input
#   build/fuzz/cart --min build/fuzz/out-cart/NAME.bin tests/fuzz/crash/cart/NAME.bin   # then fix, and the file stays as the test (tests/run.sh)
# ASAN_OPTIONS=detect_leaks=0:hard_rss_limit_mb=1800 limits the memory.
set -eu
cd "$(dirname "$0")/../.."
B=build/fuzz
GCC=${GCC:-gcc}
mkdir -p $B/gaps/core
ln -sfn ../../../boards $B/boards          # core/board.h includes ../../boards
SAN="-std=gnu11 -O2 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined -w -Icore -Itests/fuzz"
COV="-fsanitize-coverage=trace-pc,trace-cmp"
$GCC -std=gnu11 -O2 -g -fsanitize=address -Wall -Wextra -Werror -Itests/fuzz -c tests/fuzz/fuzz.c -o $B/fuzz.o

objs() {
    dir=$1 first=$2 flags=$3; shift 3
    dir=o-$dir; mkdir -p $B/$dir; list=
    for s in "$@"; do o=$B/$dir/$(basename "${s%.c}").o; $GCC $first $SAN $COV $flags -c "$s" -o "$o" & list="$list $o"; done
    wait
    for o in $list; do [ -f "$o" ] || { echo "build.sh: $o was not made" >&2; exit 1; }; done
}
rm -f $B/*/*.o
CART="core/cart.c core/crc32.c core/inflate.c"

# ibxm shifts negative numbers left, so only the shift-base check is off
objs music "" "-fno-sanitize=shift-base" core/audio.c tests/fuzz/fuzz_music.c; M=$list
objs music-core "" "" core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/inflate.c
$GCC -fsanitize=address,undefined $B/fuzz.o $M $list -lm -o $B/music

# A poisoned gap after each member of the receiver workspace struct makes a write past an array get reported.
cp core/*.c core/*.h core/*.inc $B/gaps/core/
awk '/^typedef struct mrx_ws/ { ws = 1; print; next } ws && /^} mrx_ws;/ { ws = 0 } { print } ws && /;/ { print "    _Alignas(8) uint8_t gap" ++n "[64];" } END { print "" }' core/modem_rx_int.h > $B/gaps/core/modem_rx_int.h
MODEM="modem_dsp modem_chirp modem_seg modem_rx modem_fec modem_pkt modem_rlnc arena rand crc32 cart inflate"
objs modem "-I$B/gaps/core" "" $(for f in $MODEM; do echo $B/gaps/core/$f.c; done) tests/fuzz/modem_gaps.c tests/fuzz/fuzz_modem_wave.c tests/fuzz/fuzz_modem_pkt.c
MO=$(echo "$list" | tr ' ' '\n' | grep -v fuzz_modem)
$GCC -fsanitize=address,undefined $B/fuzz.o $MO $B/o-modem/fuzz_modem_wave.o -lm -o $B/modem_wave
$GCC -fsanitize=address,undefined -Wl,--wrap=mrx_chirp_search,--wrap=mrx_header,--wrap=mrx_demod $B/fuzz.o $MO $B/o-modem/fuzz_modem_pkt.o -lm -o $B/modem_pkt

objs cart "" "" $CART core/store.c core/arena.c core/expand.c core/aot.c core/cover.c tests/fuzz/fuzz_cart.c
$GCC -fsanitize=address,undefined $B/fuzz.o $list -lm -o $B/cart
# The wasm target fuzzes modules as they are, wasm_gen fuzzes valid modules made from the bytes. wasm3 does unaligned 64-bit reads and signed shifts on purpose.
W3="-DTC_WASM_FUEL=20000 -Dd_m3MaxLinearMemoryPages=1024 -Dd_m3RecordBacktraces=1 -Ithird_party/wasm3"
LUA="-DLUA_32BITS=1 -DTC_LUA_OPCOUNT=1 -Dluai_makeseed(L)=0u -Ithird_party/lua"
mkdir -p $B/gen
sed -nE 's/^ *(\{"[a-z0-9_]+", "[vi]\(i*\)"), w_.*/\1},/p' core/api_wasm.inc > $B/gen/api_list.inc
NOT="launch store cart cover crc32 shell expand aot hib hib_lz hib_df host_heap mem modem_dsp modem_chirp modem_seg modem_rx modem_fec modem_pkt modem_rlnc run_wasm wasm_check"
RT=$(for f in core/*.c; do n=$(basename $f .c); case " $NOT " in *" $n "*) ;; *) echo $f ;; esac; done)
objs wasm-rt "" "$LUA" $RT; R=$list
objs wasm-lua "" "$LUA -fno-sanitize=all" $(ls third_party/lua/*.c | grep -vE '/(liolib|loslib|loadlib|ldblib|linit|lua|luac)\.c'); R="$R $list"
objs wasm-w3 "" "$W3 -fwrapv -fno-sanitize=alignment,shift" $(for n in bind code compile core emit env exec function info module optimize parse; do echo third_party/wasm3/m3_$n.c; done); R="$R $list"
objs wasm-run "" "$W3" core/run_wasm.c core/wasm_check.c; R="$R $list"
objs wasm-t "" "$W3" tests/fuzz/fuzz_wasm.c
$GCC -fsanitize=address,undefined $B/fuzz.o $R $list -lm -lpthread -o $B/wasm
objs wasm-g "-I$B/gen" "$W3 -DFUZZ_WASM_GEN" tests/fuzz/fuzz_wasm.c
$GCC -fsanitize=address,undefined $B/fuzz.o $R $list -lm -lpthread -o $B/wasm_gen
ls -la $B/music $B/modem_wave $B/modem_pkt $B/cart $B/wasm $B/wasm_gen
