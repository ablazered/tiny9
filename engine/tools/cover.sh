#!/bin/sh
# cover.sh [--at FRAME] [--crop X,Y,W,H] [--method fs|bayer|thresh|outline] ID CART [ARGS]: prints the pack.py arguments of the cover of a cart (nothing when it cannot be made). ARGS go to `tiny9 run`: --target PROGRAM.t9 for a data cart, --keys "TEXT" for a game that waits for a button.
# --at FRAME takes that frame as the cover with no ink test (a game whose best picture is known: after the notices, after START); --crop X,Y,W,H (in the x2 shot) keeps the part
# where the game is drawn (an emulator draws its machine's screen in the middle of the display) and replaces the crop that a `needs: screen` of the cart gives;
# --method is the dither (default thresh: clean for line art; fs keeps the gray patterns of a dithered game, which thresh drops).
# Only a title picture (the game's name readable at the cover size) is a cover; with no --at, the cover is a screenshot of the program running with no input: the first one from 2 s on (frame 120) with at least 2 % of the screen inked, looked at every
# half second up to 10 s (frame 600); when none is, the last one. Run by the `tiny9` CLI (cli/dist, or TINY9=...); no binary or a failed run = no cover.
set -eu
cd "$(dirname "$0")/.."
PY="${PY:-python3}"
T9="${TINY9:-../cli/dist/tiny9-linux-x86_64}"
[ -x "$T9" ] || exit 0
at=; crop=; method=thresh
while [ "${1:-}" = --at ] || [ "${1:-}" = --crop ] || [ "${1:-}" = --method ]; do case $1 in --at) at=$2;; --crop) crop=$2;; --method) method=$2;; esac; shift 2; done
d=build/covers/$1; mkdir -p $d; rm -f $d/f*.png
id=$1; cart=$2; shift 2
shots=${at:-120,150,180,210,240,270,300,330,360,390,420,450,480,510,540,570,600}
"$T9" run "$cart" "$@" --frames ${at:-600} --shots $shots --out $d > /dev/null 2>&1 || { echo "cover.sh: no title shot of $id, it has no cover" >&2; exit 0; }
# A smaller --screen game is centered at the largest whole scale that fits. The shot is twice the display size. At scale 1 the game is top-left.
set -- $("$PY" tools/pack.py --info "$cart" | sed -n 's/^needs: *screen \([0-9]*\)x\([0-9]*\).*/\1 \2/p')
if [ -z "$crop" ] && [ $# = 2 ] && [ "$1" -gt 0 ] && [ "$2" -gt 0 ] && { [ "$1" -lt 400 ] || [ "$2" -lt 240 ]; }; then
    sc=$((400 / $1)); [ $((240 / $2)) -lt $sc ] && sc=$((240 / $2))
    if [ $sc -ge 2 ]; then crop="$((400 - $1 * sc)),$((240 - $2 * sc)),$(($1 * sc * 2)),$(($2 * sc * 2))"; else crop="0,0,$(($1 * 2)),$(($2 * 2))"; fi
fi
pick=; for f in ${at:-120 150 180 210 240 270 300 330 360 390 420 450 480 510 540 570 600}; do
    [ -f $d/f$f.png ] || continue
    pick=$d/f$f.png
    [ -n "$at" ] && break
    "$T9" image $pick --size 200x120 --method $method ${crop:+--crop $crop} --json | "$PY" -c "import json,sys; j=json.load(sys.stdin); sys.exit(0 if j['ink'] * 50 >= j['w'] * j['h'] else 1)" && break
done
[ -n "$pick" ] && echo "--cover $pick --cover-method $method${crop:+ --cover-crop $crop}"
exit 0
