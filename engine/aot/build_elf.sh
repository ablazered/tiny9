#!/bin/sh
# build_elf.sh IN.wasm OUT.elf - the machine code of a WASM program for the ESP32-S3 (engine/aot/README.md): wasm2c (WABT, pinned commit) -> C with a time budget -> Xtensa shared object.
# Writes OUT.elf and OUT.meta (mem_bytes). Toolchain: ESP-IDF's xtensa GCC and python3 on the PATH, or docker with the ESP-IDF image (DOCKER=command, default docker; AOT_IMAGE).
# Exit 3 when there is no toolchain (the caller leaves the cart without machine code), 2 when this module cannot be compiled this way, 1 on a failed build.
set -eu
PROBE=0; [ "${1:-}" = --probe ] && PROBE=1
C_OUT=""; [ "${1:-}" = --c ] && { C_OUT=$(realpath -m "$2"); shift 2; mkdir -p "$C_OUT"; }    # c DIR IN.wasm: write the generated C (glue.c, prog.c, headers) to DIR for a build on this machine. Requires python3 and wasm2c.
ENG=$(cd "$(dirname "$0")/.." && pwd)
WEB=$(cd "$ENG/../web" && pwd)      # aot/mkfuel.js reads wasmfuel.js there
CACHE=${AOT_CACHE:-$ENG/build/aot-cache}; mkdir -p "$CACHE"
IMAGE=${AOT_IMAGE:-espressif/idf:v5.5.6}
NODE_IMAGE=${AOT_NODE_IMAGE:-node:22-slim}
# aot/mkfuel.js adds the time budget to the module.
if command -v node > /dev/null 2>&1; then node_run() { node "$@"; }
elif ${DOCKER:-docker} image inspect "$NODE_IMAGE" > /dev/null 2>&1; then
    node_run() {        # node_run SCRIPT IN OUT: OUT must be in CACHE (the only writable mount in Docker).
        d=$(dirname "$2"); in_dir=""; case "$d" in "$CACHE"|"$CACHE"/*|"$ENG"|"$ENG"/*) ;; *) in_dir="-v $d:$d:ro" ;; esac
        ${DOCKER:-docker} run --rm -u "$(id -u):$(id -g)" -v "$ENG:$ENG:ro" -v "$WEB:$WEB:ro" -v "$CACHE:$CACHE" $in_dir "$NODE_IMAGE" node "$@"
    }
else echo "build_elf.sh: no node and no docker image $NODE_IMAGE (the time budget is put into the module by aot/mkfuel.js): no machine code" >&2; exit 3
fi
WABT_COMMIT=d3752ad25fc31abde55a8a2615954179e3a65481
have_toolchain() { command -v xtensa-esp32s3-elf-gcc > /dev/null 2>&1 && command -v cmake > /dev/null 2>&1; }
if [ "$PROBE" = 1 ]; then
    have_toolchain || ${DOCKER:-docker} image inspect "$IMAGE" > /dev/null 2>&1 || { echo "build_elf.sh: no xtensa-esp32s3-elf-gcc and no docker image $IMAGE" >&2; exit 3; }
    exit 0
fi
IN=$(realpath "$1"); OUT=$(realpath -m "${2:-$CACHE/none.elf}")
FUEL=$(mktemp "$CACHE/aotfuel.XXXXXX.wasm"); trap 'rm -f "$FUEL"' EXIT
node_run "$ENG/aot/mkfuel.js" "$IN" "$FUEL" || exit 2
cp "$IN" "${FUEL%.wasm}.orig"; trap 'rm -f "$FUEL" "${FUEL%.wasm}.orig"' EXIT
IN=$FUEL
if [ -n "$C_OUT" ]; then
    AOT_C_OUT=$C_OUT sh "$ENG/aot/inner.sh" "$ENG" "$CACHE" "$WABT_COMMIT" "$IN" "$OUT"
elif have_toolchain; then
    sh "$ENG/aot/inner.sh" "$ENG" "$CACHE" "$WABT_COMMIT" "$IN" "$OUT"
else
    D=${DOCKER:-docker}
    $D image inspect "$IMAGE" > /dev/null 2>&1 || { echo "build_elf.sh: no xtensa-esp32s3-elf-gcc and no docker image $IMAGE: no machine code" >&2; exit 3; }
    $D run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$ENG:/engine:ro" -v "$CACHE:/cache" -v "$(dirname "$IN"):/in:ro" -v "$(dirname "$OUT"):/out" "$IMAGE" \
        sh /engine/aot/inner.sh /engine /cache "$WABT_COMMIT" "/in/$(basename "$IN")" "/out/$(basename "$OUT")"
fi
