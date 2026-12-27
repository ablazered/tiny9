#!/bin/sh
# build.sh BOARD [BOARDS_DIR] - builds the device image (and, for a board with T9_RECEIVER, the receiver image build/BOARD-rx/t9.bin) for boards/<BOARD>.json (or BOARDS_DIR/<BOARD>.json) with ESP-IDF v5.5.6 in docker; images go to build/<BOARD>/. Never flashes. T9_DEBUG_SHELL=1 in the environment builds the debug image with the serial test commands (main/debug_shell.c) on the board's console (UART0 or the chip's USB port).
# The generated files must be current: python3 boards/tools/board_gen.py [--boards BOARDS_DIR] --check. Docker must be usable by this user (or set DOCKER="sudo docker").
set -eu
cd "$(dirname "$0")"
B="${1:?board id}"
BD="${2:-../../boards}"
BD=$(cd "$BD" && pwd)
python3 ../../boards/tools/board_gen.py --boards "$BD" --check 2> /dev/null || { echo "generated files of $BD are stale: python3 boards/tools/board_gen.py --boards $BD"; exit 1; }
python3 ../../engine/tools/prelude_code.py --check || exit 1
T=$(sed -n 's/^CONFIG_IDF_TARGET="\(.*\)"/\1/p' "$BD/generated/$B/sdkconfig.board")
REPO=$(cd ../.. && pwd)
case "$BD" in "$REPO"/*) ;; *) echo "the boards directory must be inside the repository ($REPO)"; exit 1;; esac
REL=${BD#"$REPO"/}
# build/ can be a link to a directory on another disk. The container also gets that directory, under the same path.
OUTSIDE=; [ ! -L build ] || OUTSIDE=$(cd build && pwd -P)
idf() {
    D=$1; RX=$2
    ${DOCKER:-docker} run --rm -u "$(id -u):$(id -g)" -e T9_RECEIVER_IMAGE="$RX" -e HOME=/tmp -e IDF_COMPONENT_MANAGER=0 -e IDF_TARGET="$T" -v "$REPO:/work" ${OUTSIDE:+-v "$OUTSIDE:$OUTSIDE"} -w /work/firmware/t9 espressif/idf:v5.5.6 \
        idf.py -B "build/$D" -DSDKCONFIG="/work/firmware/t9/build/$D/sdkconfig" -DT9_BOARD="$B" -DT9_BOARDS_GEN="/work/$REL/generated" -DT9_DEBUG_SHELL=$([ -n "${T9_DEBUG_SHELL:-}" ] && echo ON || echo OFF) -DT9_PROF=$([ -n "${T9_PROF:-}" ] && echo ON || echo OFF) -DT9_RX_DEBUG=$([ -n "${T9_RX_DEBUG:-}" ] && echo ON || echo OFF) build
}
idf "$B" 0
if grep -q '^#define T9_RECEIVER ' "$BD/generated/$B/t9_board.h"; then idf "$B-rx" 1; else echo "build.sh: $B has no Wi-Fi receive (flash under 8 MB): one image"; fi
if grep -q '^CONFIG_SPIRAM=y' "$BD/generated/$B/sdkconfig.board"; then
    python3 - "build/$B/t9.bin" "../../boards/chips/$T.json" "$B" <<'PY' || exit 1
import json, struct, sys
img, chip, board = sys.argv[1:]
xip = json.load(open(chip)).get("xip_psram_kb", 0)
data = open(img, "rb").read()
off, pages = 24, {"irom": 0, "drom": 0}
for _ in range(data[1]):                                           # the segments of the app image: address, length, bytes
    addr, n = struct.unpack_from("<II", data, off)
    off += 8 + n
    kind = "irom" if 0x42000000 <= addr < 0x44000000 else "drom" if 0x3C000000 <= addr < 0x3E000000 else None
    if kind:
        pages[kind] += n
need = sum(-(-n // 65536) * 64 for n in pages.values())
spare = {k: -n % 65536 for k, n in pages.items()}                  # what is left in the last page of each kind: a byte more than this takes a whole page
print(f"build.sh: {board} runs from PSRAM: code {pages['irom'] // 1024} KB + read-only data {pages['drom'] // 1024} KB in 64 KB pages = {need} KB of the {xip} KB the board's memory budget keeps (room in the last pages: code {spare['irom'] // 1024} KB, data {spare['drom'] // 1024} KB)")
if xip and need > xip:
    sys.exit(f"build.sh: the firmware needs {need} KB of PSRAM, over the {xip} KB of boards/chips/{chip.split('/')[-1]}: raise xip_psram_kb and lower heap_kb of the boards")
PY
fi
if grep -q '^CONFIG_SPIRAM=y' "$BD/generated/$B/sdkconfig.board"; then
    python3 - "build/$B/t9.map" "$BD/generated/$B/t9_board.h" "$B" <<'PY' || exit 1
import re, sys
text = open(sys.argv[1], errors="replace").read()
end = re.search(r"0x([0-9a-f]+)\s+_ext_ram_bss_end = ", text)
statics = re.search(r"#define T9_PSRAM_STATICS_KB (\d+)", open(sys.argv[2]).read())
if not end or not statics:
    sys.exit(f"build.sh: no _ext_ram_bss_end in {sys.argv[1]} or no T9_PSRAM_STATICS_KB in {sys.argv[2]}")
used = int(end[1], 16) - 0x3C000000                                  # offset in the PSRAM window of the data bus
page = -(-used // 65536) * 64
room = page * 1024 - used
print(f"build.sh: {sys.argv[3]}: statics in PSRAM end at {used // 1024} KB, heap from {page} KB, the model allows {statics[1]} KB (room before the next 64 KB boundary: {room} B)")
if page > int(statics[1]):
    sys.exit(f"build.sh: the statics in PSRAM end at {used} B, the heap starts at {page} KB, over the {statics[1]} KB boards/tools/board_memory.py assumes: the engine area is a page smaller and heap_kb cannot be kept; move the statics out of .ext_ram.bss or lower the board's limits")
PY
fi
DRAM_MARGIN_KB=16
for D in "$B" "$B-rx"; do
    [ -f "build/$D/t9.map" ] || continue
    python3 - "build/$D/t9.map" "$D" "$DRAM_MARGIN_KB" <<'PY' || exit 1
import re, sys
text = open(sys.argv[1], errors="replace").read()
seg = re.search(r"^dram0_0_seg\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)", text, re.M)
end = re.search(r"0x([0-9a-f]+)\s+_bss_end = ", text)
if not seg or not end:
    sys.exit(f"build.sh: no dram0_0_seg or _bss_end in {sys.argv[1]}")
origin, length, bss_end = int(seg[1], 16), int(seg[2], 16), int(end[1], 16)
margin = length - (bss_end - origin)
need = int(sys.argv[3]) * 1024
print(f"build.sh: {sys.argv[2]}: internal RAM margin {margin} B ({margin // 1024} KB) of the {length // 1024} KB data segment, held to {sys.argv[3]} KB")
if margin < need:
    sys.exit(f"build.sh: the static data of {sys.argv[2]} leaves {margin} B free, under the {need} B margin: move a large or cold static to PSRAM (TC_BIG_BSS, engine/core/board.h) or to flash (const)")
PY
done
# The engine has weak default host hooks. A firmware file missing from the image causes no link error, only a missing feature.
for D in "$B" "$B-rx"; do
    [ -f "build/$D/t9.elf" ] || continue
    python3 hooks_check.py "build/$D" "$BD/generated/$B" "$D" || exit 1
done
