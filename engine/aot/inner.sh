#!/bin/sh
# Usage: inner.sh ENGINE CACHE WABT_COMMIT IN.wasm OUT.elf (IN.wasm has the time budget, IN.orig next to IN.wasm does not)
set -eu
ENG=$1; CACHE=$2; COMMIT=$3; IN=$4; OUT=$5
WABT=$CACHE/wabt
exec 9> "$CACHE/lock"; flock 9
if [ ! -x "$WABT/build/wasm2c" ]; then
    rm -rf "$WABT"; git clone -q https://github.com/WebAssembly/wabt "$WABT"
    git -C "$WABT" checkout -q "$COMMIT"; git -C "$WABT" submodule update -q --init --recursive
    cmake -S "$WABT" -B "$WABT/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=OFF -DBUILD_LIBWASM=OFF > /dev/null
    cmake --build "$WABT/build" --target wasm2c > /dev/null
fi
flock -u 9
W=$(mktemp -d "${TMPDIR:-/tmp}/aot.XXXXXX"); trap 'rm -rf "$W"' EXIT
cd "$W"
A="$ENG/aot"
python3 "$A/gen_glue.py" "$IN" "${IN%.wasm}.orig" glue.c cfg || exit 2
cp "$IN" prog.wasm
"$WABT/build/wasm2c" prog.wasm -n prog -o prog.c
cp "$WABT/wasm2c/wasm-rt.h" wasm-rt.h
sed -i 's/^#define WASM_RT_THREAD_LOCAL.*/#define WASM_RT_THREAD_LOCAL/' wasm-rt.h     # no thread-local storage in a loadable object
python3 "$A/patch_c.py" prog.c
if [ -n "${AOT_C_OUT:-}" ]; then cp glue.c prog.c prog.h wasm-rt.h cfg "$AOT_C_OUT"/; exit 0; fi
# -mno-strict-align: the chip supports unaligned access. Without the option, GCC splits every access into bytes.
CF="-DNDEBUG -O3 -mlongcalls -mno-strict-align -ffp-contract=off -fPIC -fdata-sections -ffunction-sections -fvisibility=hidden -DWASM_RT_USE_MMAP=0 -DWASM_RT_MEMCHECK_BOUNDS_CHECK=1 -I. -I$A"
for f in glue prog; do xtensa-esp32s3-elf-gcc $CF -c $f.c -o $f.o; done
xtensa-esp32s3-elf-gcc $CF -fno-builtin -fno-tree-loop-distribute-patterns -c "$A/libaot.c" -o libaot.o
LINK="xtensa-esp32s3-elf-gcc -nostartfiles -nostdlib -fPIC -shared -e tc_aot_entry -Wl,--no-keep-memory -Wl,-z,max-page-size=4 -Wl,-z,common-page-size=4"      # no page padding: the loader needs every section at the address of its file offset
$LINK glue.o prog.o libaot.o -lgcc -o full.elf
xtensa-esp32s3-elf-strip --strip-unneeded --remove-section=.comment --remove-section=.xt.lit --remove-section=.xt.prop --remove-section=.xtensa.info -o "$OUT" full.elf
python3 "$A/elf_fix.py" "$OUT"
if xtensa-esp32s3-elf-nm -u full.elf | grep -q .; then echo "inner.sh: the cart has undefined symbols: $(xtensa-esp32s3-elf-nm -u full.elf | tr '\n' ' ')" >&2; exit 1; fi
cp cfg "${OUT%.elf}.meta"
