# Source this script with engine/ as the current directory.
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
if [ -z "${PY:-}" ]; then
    for _py in "$PWD/../.venv/bin/python" python3; do
        if "$_py" -c "import ziglang" 2>/dev/null; then PY=$_py; break; fi
    done
fi
[ -n "${PY:-}" ] || { echo "needs a Python with the ziglang package (run ./t9 build from the repository root to create ../.venv, or pip install ziglang there, or name a Python with PY=...)" >&2; exit 1; }
export PY
CC="$PY -W ignore -m ziglang cc -ffp-contract=off"      # -ffp-contract=off: the same float results on every processor
. tools/sources.sh
CORE_SRC="core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c"
native_objs() { echo "$(third_party_objs build/obj-native -O2) $(run_objs build/obj-native '-O2 -Wall -Wextra' -O2)"; }
