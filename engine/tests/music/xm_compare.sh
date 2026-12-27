#!/bin/sh
# Renders the local test songs (build/music-songs/, never in the repository: see SOURCES.txt there) with the core and with libopenmpt and checks
# that they agree (tests/music/compare.py --check). Skipped when the songs or the reference renderer are not there. Needs numpy (NP=python with numpy).
set -eu
cd "$(dirname "$0")/../.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"
NP="${NP:-python3}"
"$NP" -c "import numpy" 2>/dev/null || { echo "xm_compare: no Python with numpy (set NP), skipped"; exit 0; }
[ -x build/ref_render ] || sh tests/music/build_ref.sh >/dev/null 2>&1 || { echo "xm_compare: no libopenmpt reference renderer, skipped"; exit 0; }
$PY -m ziglang cc -std=c11 -O2 -Wall -Wextra -Werror -Icore core/audio.c tests/music/render.c tests/music/block_host.c -o build/music_render
mkdir -p build/music-check
n=0
for f in build/music-songs/*.xm build/music-songs/*.mod; do
    [ -f "$f" ] || continue
    b=$(basename "${f%.*}" | tr _ -)
    ./build/music_render "$f" build/music-check/$b.ours.wav 120
    ./build/ref_render "$f" build/music-check/$b.reference.wav 120 > /dev/null
    echo "== $b"; "$NP" tests/music/compare.py build/music-check/$b.ours.wav build/music-check/$b.reference.wav --check | tail -3
    "$NP" tests/music/compare.py build/music-check/$b.ours.wav build/music-check/$b.reference.wav --check >/dev/null
    n=$((n + 1))
done
[ $n -gt 0 ] || echo "xm_compare: no songs in build/music-songs, skipped"
