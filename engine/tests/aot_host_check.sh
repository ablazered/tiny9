#!/bin/sh
# aot_host_check.sh [NAME ...] - the machine code of the emulators, the music player and Doom against wasm3, on this machine (tests/aot_host.c), and memory.grow until it is refused in both runtimes.
# For each program: its module is taken from its page cart, aot/build_elf.sh --c makes the C of its machine code (node: on the PATH or the docker image of build_elf.sh; wasm2c: the cached one of
# build/aot-cache), the C is compiled for this machine with the core, and the cart (with a record 0x0D, so that the launch tries the machine code) runs FRAMES frames in both runtimes. Heavy (Doom's C is
# 6 MB): not part of tests/run.sh. Output: build/aot-host/. usage: sh tests/aot_host_check.sh [grow check gray nes gameboy music chip8 zxspectrum arduboy kettle nightshift micropolis doom]
set -eu
cd "$(dirname "$0")/.."
. tools/env.sh
B=build/aot-host; mkdir -p $B
OBJS="$(native_objs) $(launch_objs $B/launch '-O2 -w' -O2)"
K=build/web-carts
ALL="grow check gray nes:$K/nes.t9:build/nes/carts/nes-stallar.t9:600 gameboy:$K/gameboy.t9:build/gameboy/carts/gb-tobu-tobu-girl.t9:600 music:$K/music.t9:build/music/carts/music-speedchip.t9:400
chip8:$K/chip8.t9:build/chip8/carts/br8kout.t9:600 zxspectrum:$K/zxspectrum.t9:build/zxspectrum/carts/zx-el-stompo.t9:600 arduboy:build/arduboy/carts/ab-pong.t9::600
kettle:build/carts/kettle-wars.t9::700 nightshift:build/carts/night-shift.t9:build/carts/night-shift-city.t9:700 micropolis:build/carts/micropolis.t9::700 doom:build/carts/doom.t9:build/carts/freedoom1.t9:700"
fail=0
for spec in $ALL; do
    name=${spec%%:*}
    [ $# -eq 0 ] || echo " $* " | grep -q " $name " || continue
    W=$B/$name; mkdir -p $W
    if [ "$name" = grow ]; then
        "$PY" - $W/mod.wasm <<'EOF'
import sys
def sec(i, b): return bytes([i, len(b)]) + b
grow = bytes.fromhex("0340" "4101" "4000" "417f" "47" "0d00" "0b" "0b")
body = lambda code: bytes([len(code) + 1, 0]) + code
code = b"\x03" + body(grow) + body(b"\x0b") + body(b"\x0b")
exp = b"\x04" + b"".join(bytes([len(n)]) + n + bytes([k, i]) for n, k, i in ((b"memory", 2, 0), (b"init", 0, 0), (b"update", 0, 1), (b"draw", 0, 2)))
m = b"\0asm\1\0\0\0" + sec(1, b"\x01\x60\x00\x00") + sec(3, b"\x03\x00\x00\x00") + sec(5, b"\x01\x00\x01") + sec(7, exp) + sec(10, code)
open(sys.argv[1], "wb").write(m)
EOF
        "$PY" -c "import sys; sys.path.insert(0, 'tools'); import pack; h, b = pack.build('wasm', 'grow', 'Grow', '', 1, True, open('$W/mod.wasm', 'rb').read()); open('$W/plain.t9', 'wb').write(h + b)"
        prog=$W/plain.t9; data=""; frames=0
    elif [ "$name" = check ] || [ "$name" = gray ]; then
        [ "$name" = check ] && src=tests/aot_check_prog.c || src=tests/gray_prog.c
        sh tools/build_wasm_prog.sh $src $W/mod.wasm
        prog=$W/plain.t9; data=""; frames=300
        "$PY" tools/pack.py --type wasm --id check --name Check $W/mod.wasm $prog > /dev/null
    else
        rest=${spec#*:}; prog=${rest%%:*}; rest=${rest#*:}; data=${rest%%:*}; frames=${rest#*:}
        [ -f "$prog" ] || { echo "aot_host_check: $name: no $prog (./t9 build first): SKIP"; continue; }
        "$PY" -c "import sys; sys.path.insert(0, 'tools'); import pack; open('$W/mod.wasm', 'wb').write(pack.parse(open('$prog', 'rb').read())['raw'])"
    fi
    sh aot/build_elf.sh --c $W/c $W/mod.wasm
    mem=$(sed -n 's/^mem_bytes=//p' $W/c/cfg)
    "$PY" -c "import sys; sys.path.insert(0, 'tools'); import pack; open('$W/prog.t9', 'wb').write(pack.aot_cart(open('$prog', 'rb').read(), bytes(64), 'esp32s3', $mem))"     # A dummy image of zero bytes is enough: the host test does not read the image and links the C code directly.
    $CC -std=gnu11 -O2 -w -DWASM_RT_USE_MMAP=0 -DWASM_RT_MEMCHECK_BOUNDS_CHECK=1 -I$W/c -Iaot -c $W/c/prog.c -o $W/prog.o
    $CC -std=gnu11 -O2 -w -DWASM_RT_USE_MMAP=0 -DWASM_RT_MEMCHECK_BOUNDS_CHECK=1 -I$W/c -Iaot -Icore -c $W/c/glue.c -o $W/glue.o
    $CC -std=gnu11 -O2 -Wall -Wextra -Werror -Icore -Iweb -Iaot tests/aot_host.c $W/glue.o $W/prog.o $CORE_SRC $OBJS -lm -lpthread -o $W/aot_host
    $W/aot_host "$frames" $W/prog.t9 $data || fail=1
done
[ $fail = 0 ] && echo "aot_host_check: OK" || { echo "aot_host_check: FAILED"; exit 1; }
