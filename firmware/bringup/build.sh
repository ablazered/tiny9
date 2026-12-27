#!/bin/sh
# build.sh BOARD [BOARDS_DIR] - builds the bring-up image for boards/<BOARD>.json (or BOARDS_DIR/<BOARD>.json) with ESP-IDF v5.5.6 in docker; images go to build/<BOARD>/. Never flashes.
# The generated files must be current: python3 boards/tools/board_gen.py [--boards BOARDS_DIR] --check. BOARDS_DIR must lie inside the repository (the container sees it as /work).
set -eu
cd "$(dirname "$0")"
B="${1:?board id, e.g. esp32s3-ls027b7dh01}"
BD="${2:-../../boards}"
BD=$(cd "$BD" && pwd)
python3 ../../boards/tools/board_gen.py --boards "$BD" --check 2> /dev/null || { echo "generated files of $BD are stale: python3 boards/tools/board_gen.py --boards $BD"; exit 1; }
T=$(sed -n 's/^CONFIG_IDF_TARGET="\(.*\)"/\1/p' "$BD/generated/$B/sdkconfig.board")
REPO=$(cd ../.. && pwd)
case "$BD" in "$REPO"/*) ;; *) echo "the boards directory must be inside the repository ($REPO)"; exit 1;; esac
REL=${BD#"$REPO"/}
${DOCKER:-docker} run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -e IDF_COMPONENT_MANAGER=0 -e IDF_TARGET="$T" -v "$REPO:/work" -w /work/firmware/bringup espressif/idf:v5.5.6 \
    idf.py -B "build/$B" -DSDKCONFIG="/work/firmware/bringup/build/$B/sdkconfig" -DT9_BOARD="$B" -DT9_BOARDS_GEN="/work/$REL/generated" build
