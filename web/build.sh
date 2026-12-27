#!/bin/sh
# Builds web/dist/engine.wasm (wasm32-wasi: core + Lua + wasm3) and the self-contained web/dist/index.html
# with cartridges embedded (page ?cart=<key>; no parameter = the launcher, the shell cart).
set -eu
cd "$(dirname "$0")/../engine"
. tools/env.sh
# _WASI_EMULATED_SIGNAL: only for sig_atomic_t. sjlj: Lua's setjmp/longjmp as wasm exceptions. -mtail-call: wasm3's threaded interpreter
T="-DTC_TRUE_TONES=1 --target=wasm32-wasi -mexec-model=reactor -mexception-handling -mllvm -wasm-enable-sjlj -mtail-call -D_WASI_EMULATED_SIGNAL"
mkdir -p ../web/dist build
"$PY" tools/prelude_code.py --check

K=build/web-carts
mkdir -p $K
sh ../examples/c-example/build.sh build/c-example/c-example.wasm
sh ../emulators/chip8/build.sh build/chip8/chip8.wasm
cover() { sh tools/cover.sh "$1" "$2"; }
has() { [ -d "../emulators/$1" ] || [ -d "../examples/$1" ]; }
CARTS=""
cart() { has "$1" || return 0; if [ -f "$3" ]; then CARTS="$CARTS $2=$3"; else echo "build.sh: $3 is not built, $2 is left out" >&2; fi; }
has lua-example && "$PY" tools/pack.py --type lua $(cover lua-example ../examples/lua-example/main.lua) ../examples/lua-example/main.lua "$K/lua-example.t9" > /dev/null
has c-example && sh ../examples/c-example/pack.sh "$K/c-example.t9"
has api-tour && "$PY" tools/pack.py --type lua --module-dir ../examples/api-tour/pages ../examples/api-tour/main.lua "$K/api-tour.t9" > /dev/null
sh ../emulators/chip8/pack.sh "$K/chip8.t9"
"$PY" ../emulators/chip8/import_archive.py --fetch --carts build/chip8/carts > /dev/null
sh ../emulators/zxspectrum/build.sh build/zxspectrum/zxspectrum.wasm
sh ../emulators/zxspectrum/pack.sh "$K/zxspectrum.t9"
has gameboy && sh ../emulators/gameboy/build.sh build/gameboy/gameboy.wasm
has gameboy && sh ../emulators/gameboy/pack.sh "$K/gameboy.t9"
has nes && sh ../emulators/nes/build.sh build/nes/nes.wasm
has nes && sh ../emulators/nes/pack.sh "$K/nes.t9"
has sega && sh ../emulators/sega/build.sh build/sega/sega.wasm
has sega && sh ../emulators/sega/pack.sh "$K/sega.t9"
has ngp && sh ../emulators/ngp/build.sh build/ngp/ngp.wasm
has ngp && sh ../emulators/ngp/pack.sh "$K/ngp.t9"
has megadrive && sh ../emulators/megadrive/build.sh build/megadrive/megadrive.wasm
has megadrive && [ -f build/megadrive/megadrive.wasm ] && sh ../emulators/megadrive/pack.sh "$K/megadrive.t9"
has music && sh ../emulators/music/build.sh build/music/music.wasm
has music && sh ../emulators/music/pack.sh "$K/music.t9"
# Cart ids of the launcher's "Featured" shelf, in order. Ids without a cart are skipped. An empty list removes the shelf.
FEATURED=${FEATURED-"night-shift kettle-wars mega-man-2 sundial-isles isaac ksp"}
# Carts of these shelf names (record 0x06) join "Featured" after the FEATURED ids and get no shelf of their own. Empty = none.
FEATURED_SHELVES=${FEATURED_SHELVES-"Featured"}
# Shelf order after "Featured". "*" stands for the other shelves by name. Keep the list in sync with core/shell_c_data.inc.
SHELF_ORDER=${SHELF_ORDER-"Classics DOS * Music Examples"}
{ cat launcher/parts/*.lua; printf 'FEATURED = {'; for id in $FEATURED; do printf '"%s", ' "$id"; done; printf '}\n'
  printf 'FEATURED_SHELVES = {'; for n in $FEATURED_SHELVES; do printf '"%s", ' "$n"; done; printf '}\n'
  printf 'SHELF_ORDER = {'; set -f; for n in $SHELF_ORDER; do printf '"%s", ' "$n"; done; set +f; printf '}\n'; } > build/launcher.lua   # The tables go after the parts: the leading comment lines of the parts are the cart header
"$PY" tools/pack.py --type lua --id launcher --name "Launcher" build/launcher.lua "$K/launcher.t9" > /dev/null
# Shared instruments of the songs: not a player's cart, so the page and the device do not list it (TC_STORE_INSTRUMENTS)
sh tools/instruments.sh "$K/instruments.t9"
CARTS="$CARTS instruments=$K/instruments.t9"
cart lua-example lua-example "$K/lua-example.t9"
cart c-example c-example "$K/c-example.t9"
cart c-example c-example-file "$K/c-example-file.t9"
cart api-tour api-tour "$K/api-tour.t9"
cart chip8 chip8 "$K/chip8.t9"
for g in blackrainbow glitchGhost br8kout octogon danm8ku; do [ -f build/chip8/carts/$g.t9 ] && CARTS="$CARTS $g=build/chip8/carts/$g.t9"; done
"$PY" ../emulators/arduboy/tools/arduboy_build.py > /dev/null
# "page": false in games.json leaves a game out of the page. The cart of the game is built anyway.
for g in $("$PY" -c "import json; print(*[g['id'] for g in json.load(open('../emulators/arduboy/games.json')) if g.get('page', True)])"); do [ -f "build/arduboy/carts/ab-$g.t9" ] && CARTS="$CARTS ab-$g=build/arduboy/carts/ab-$g.t9"; done

"$PY" ../emulators/playdate/tools/playdate_build.py > /dev/null
for g in $("$PY" -c "import json; print(*[g['id'] for g in json.load(open('../emulators/playdate/games.json'))])"); do [ -f "build/playdate/carts/pd-$g.t9" ] && CARTS="$CARTS pd-$g=build/playdate/carts/pd-$g.t9"; done

CARTS="$CARTS zxspectrum=$K/zxspectrum.t9"
"$PY" ../emulators/zxspectrum/tools/zx_build.py
for c in build/zxspectrum/carts/*.t9; do [ -f "$c" ] && CARTS="$CARTS $(basename "$c" .t9)=$c"; done

# The Game Boy program uses Peanut-GB, fetched at build (emulators/gameboy/README.md).
cart gameboy gameboy "$K/gameboy.t9"
has gameboy && "$PY" ../emulators/gameboy/tools/gb_build.py
for c in build/gameboy/carts/*.t9; do [ -f "$c" ] && CARTS="$CARTS $(basename "$c" .t9)=$c"; done

# The NES program uses PeakRacing/nes, fetched at build and patched (emulators/nes/README.md).
cart nes nes "$K/nes.t9"
has nes && "$PY" ../emulators/nes/tools/nes_build.py
for g in $(has nes && "$PY" -c "import json; print(*[g['id'] for g in json.load(open('../emulators/nes/games.json'))['games'] if g.get('page', True)])"); do [ -f "build/nes/carts/nes-$g.t9" ] && CARTS="$CARTS nes-$g=build/nes/carts/nes-$g.t9"; done

cart sega sega "$K/sega.t9"
has sega && "$PY" ../emulators/sega/tools/sega_build.py
for g in $(has sega && "$PY" -c "import json; print(*[g['id'] for g in json.load(open('../emulators/sega/games.json'))['games'] if g.get('page', True)])"); do [ -f "build/sega/carts/sega-$g.t9" ] && CARTS="$CARTS sega-$g=build/sega/carts/sega-$g.t9"; done

cart ngp ngp "$K/ngp.t9"
has ngp && "$PY" ../emulators/ngp/tools/ngp_build.py
for g in $(has ngp && "$PY" -c "import json; print(*[g['id'] for g in json.load(open('../emulators/ngp/games.json'))['games'] if g.get('page', True)])"); do [ -f "build/ngp/carts/ngp-$g.t9" ] && CARTS="$CARTS ngp-$g=build/ngp/carts/ngp-$g.t9"; done

# The Mega Drive program uses Musashi, fetched at build (emulators/megadrive/README.md).
cart megadrive megadrive "$K/megadrive.t9"
has megadrive && [ -f "$K/megadrive.t9" ] && "$PY" ../emulators/megadrive/tools/md_build.py
for g in $(has megadrive && "$PY" -c "import json; print(*[g['id'] for g in json.load(open('../emulators/megadrive/games.json'))['games'] if g.get('page', True)])"); do [ -f "build/megadrive/carts/md-$g.t9" ] && CARTS="$CARTS md-$g=build/megadrive/carts/md-$g.t9"; done

cart music music "$K/music.t9"
has music && "$PY" ../emulators/music/tools/music_build.py
for c in build/music/carts/*.t9; do [ -f "$c" ] && CARTS="$CARTS $(basename "$c" .t9)=$c"; done

[ -n "${EXTRA_CARTS_DIR:-}" ] && for c in "$EXTRA_CARTS_DIR"/*.t9; do [ -f "$c" ] && CARTS="$CARTS $(basename "$c" .t9)=$c"; done

if [ "${PACK_GAMES:-1}" = 1 ]; then for p in ../games/*/*/pack.sh; do sh "$p" || echo "build.sh: $p failed, its cart is left as it was"; done; fi
for c in build/carts/*.t9; do [ -f "$c" ] && CARTS="$CARTS $(basename "$c" .t9)=$c"; done

# Device carts need ESP-IDF (docker image or xtensa-esp32s3-elf-gcc) and node, else skipped. TINY9_AOT_BUILD=script replaces aot/build_elf.sh
D=build/device-carts
if sh "${TINY9_AOT_BUILD:-aot/build_elf.sh}" --probe 2> /dev/null; then
    rm -rf $D; mkdir -p $D; AOT=1
    { for c in $K/gameboy.t9 $K/nes.t9 $K/sega.t9 $K/ngp.t9 $K/zxspectrum.t9 $K/chip8.t9 $K/music.t9 build/carts/doom.t9 build/carts/kettle-wars.t9 build/carts/night-shift.t9 build/carts/micropolis.t9 build/arduboy/carts/ab-*.t9; do [ -f "$c" ] && echo "$c"; done; } \
        | xargs -P "${AOT_JOBS:-4}" -I{} sh -c '"$0" tools/pack.py --add-aot esp32s3 "$1" "'$D'/$(basename "$1")"' "$PY" {}
else
    echo "build.sh: no toolchain for the machine code of carts (aot/README.md): no device carts with it" >&2; AOT=0
fi
# Built-in carts of a full device image (firmware/t9/full.sh), one KEY=FILE per line, paths from engine/
for kv in launcher=$K/launcher.t9 $CARTS; do f=${kv#*=}; [ "$AOT" = 1 ] && [ -f "$D/$(basename "$f")" ] && f=$D/$(basename "$f"); echo "${kv%%=*}=$f"; done > build/device-carts.list
"$PY" tests/check_cart_names.py build/device-carts.list "${EXTRA_CARTS_DIR:-}"
"$PY" tools/shelves.py build/device-carts.list build/shelves
KS=../cli/src
CON="$KS/board_json.c ../web/wasm_console.c ../web/wasm_check.c $KS/check.c $KS/program.c $KS/engine_need.c $KS/console.c $KS/con_play.c $KS/con_lua.c $KS/con_view.c $KS/sim_core.c $KS/report.c $KS/syntax.c $KS/buf.c $KS/deflate.c $KS/image.c $KS/pack.c $KS/input.c $KS/keys.c $KS/ragged.c $KS/layout.c $KS/i2s.c $KS/i2s_dither.c $KS/i2s_resample.c ../web/wasm_image.c"
OBJS="$(third_party_objs build/obj-wasi -O2 $T) $(run_objs build/obj-wasi '-Os -Wall -Wextra -Werror' $T) $(launch_objs build/obj-wasi '-Os -Wall -Wextra -Werror' $T)"
$CC -std=c11 -Os -Wall -Wextra -Werror -Icore -I$KS $LUA_FLAGS -D_POSIX_C_SOURCE=200809L -DTC_ARENA_HOST=1 -DTC_SCREEN_HOST=1 -DTC_LEASE_HOST=1 $T -Wl,-z,stack-size=262144 -Wl,--gc-sections -Wl,--strip-all \
    core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c core/host_heap.c \
    ../web/wasm_host.c ../web/wasm_native.c $CON $OBJS -o ../web/dist/engine.wasm
"$PY" ../web/assemble.py ../web/dist/engine.wasm ../web/dist/index.html $K/launcher.t9 $CARTS
echo "web/dist/index.html $(wc -c < ../web/dist/index.html) bytes, engine.wasm $(wc -c < ../web/dist/engine.wasm) bytes"
