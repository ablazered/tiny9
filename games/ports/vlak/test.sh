#!/bin/sh
# test.sh: the 50 levels played with the author's solutions through the buttons, as they are and with cells taken back after a crash (robot.py). Needs Pillow.
set -eu
cd "$(dirname "$0")"; mkdir -p out; OUT=out/vlak.t9 sh pack.sh
T=../../../cli/dist/tiny9-linux-x86_64; [ -x "$T" ] || { echo "SKIP: no tiny9 tool"; exit 0; }
P=; for c in "${PY:-python3}" python3; do "$c" -c "import PIL" 2> /dev/null && { P=$c; break; }; done; [ -n "$P" ] || { echo "SKIP: no Pillow"; exit 0; }
export TMPDIR="$PWD/out"
for way in "" --back --late; do "$P" robot.py out/vlak.t9 "$T" $way; done
