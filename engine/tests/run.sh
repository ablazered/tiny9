#!/bin/sh
# Build and run native tests, then compile the core for wasm32-freestanding.
set -eu
cd "$(dirname "$0")/.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/.zig-cache"
PY="${PY:-$PWD/../.venv/bin/python}"; [ -x "$PY" ] || PY=python3
"$PY" -c "import ziglang" 2>/dev/null || { echo "run.sh: needs a Python with the ziglang package (pip install ziglang, in ../.venv or any Python named by PY=...)" >&2; exit 1; }
CC="$PY -m ziglang cc -ffp-contract=off"      # the same float results on every processor (float_same.lua)
SRC="core/gfx.c core/shapes.c core/sprite.c core/text.c core/rand.c core/input.c core/sys.c core/audio.c"
PANELS="panels/panel_ls027b7dh01.c panels/panel_ssd1306.c panels/panel_rgb565.c panels/panel_axs15231b.c"
TESTS="tests/test_core.c tests/test_font.c tests/test_cjk.c tests/test_lang.c tests/test_gfx.c tests/test_present.c tests/test_sys.c tests/test_extreme.c tests/test_system.c tests/test_chords.c tests/test_backlight.c tests/test_kbd.c tests/test_invert.c tests/test_colors.c tests/test_settings.c tests/test_music.c tests/test_music_inst.c tests/test_pcm.c tests/test_music_grid.c tests/test_music_mod.c"
mkdir -p build build/verify build/kbd build/backlight build/menu8

$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests $SRC core/inflate.c $TESTS -o build/test_core
./build/test_core
for f in build/kbd/kbd-*-[0-9]*x[0-9]*.bin; do b=${f%.bin}; wh=${b##*-}; "$PY" tools/png.py "$f" "$b.png" 3 "$wh" >/dev/null; done
for f in build/backlight/caption-*.bin; do b=${f%.bin}; wh=${b##*-}; "$PY" tools/png.py "$f" "$b.png" 3 "$wh" >/dev/null; done
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore $SRC tests/music/synth_hash.c -o build/synth_hash
./build/synth_hash | diff - tests/music/synth_hash.expected || { echo "the sfx synth output changed (tests/music/synth_hash.expected)"; exit 1; }
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore $SRC tests/settings_load.c -o build/settings_load
./build/settings_load
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore $SRC core/inflate.c tests/test_pic.c -o build/test_pic
./build/test_pic
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Wno-format-extra-args -Icore $SRC core/inflate.c tests/test_gray.c -o build/test_gray
./build/test_gray
$CC -std=c11 -O2 -Wall -Wextra -Werror -DTC_TRUE_TONES=1 -DTC_ARENA_HOST=1 -DTC_SCREEN_HOST=1 -DTC_LEASE_HOST=1 -Icore $SRC core/host_heap.c core/inflate.c tests/test_tones.c -o build/test_tones
./build/test_tones
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests $SRC core/inflate.c core/algo_math.c core/gfx_cols.c core/grid.c core/gfx_grid.c tests/test_scene3.c -lm -o build/test_scene3
./build/test_scene3
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -DTC_ARENA_HOST=1 -Icore -Itests $SRC core/arena.c core/fx_timer.c tests/test_arena.c -o build/test_arena
./build/test_arena
ONDEMAND="$SRC core/arena.c core/gfx_cols.c core/grid.c core/gfx_grid.c core/gfx_grid_spr.c core/algo_noise.c core/algo_ray.c core/fx_popup.c core/p8_c.c core/text_box.c core/gfx_poly.c core/gfx_rspr.c core/fx_particles.c core/fx_timer.c core/fx_screen.c core/fx_trans.c core/fx_ease.c tests/test_ondemand.c"
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Wno-unused-function -DTC_ARENA_HOST=1 -DLUA_32BITS=1 -Ithird_party/lua -Icore -Itests $ONDEMAND -lm -o build/test_ondemand_host
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Wno-unused-function -DLUA_32BITS=1 -Ithird_party/lua -Icore -Itests $ONDEMAND -lm -o build/test_ondemand_static
./build/test_ondemand_host | tee build/ondemand_host.txt
./build/test_ondemand_static | tee build/ondemand_static.txt
[ "$(grep '^hash ' build/ondemand_host.txt)" = "$(grep '^hash ' build/ondemand_static.txt)" ] || { echo "test_ondemand: a table in a lease gives another picture or value than the static one"; exit 1; }
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Ipanels tests/test_st7305.c panels/panel_st7305.c -o build/test_st7305
./build/test_st7305
for f in 0 1 2; do
    ./build/test_core --dump-font build/font$f.bin $f
    "$PY" tools/png.py build/font$f.bin build/verify/font$f.png 4
done

"$PY" tests/check_lang_shell.py
"$PY" ../boards/tools/memory_map.py --check
(cd ../boards/tools && "$PY" -m unittest test_board_memory test_board_gen) || exit 1
"$PY" tools/gen_lang.py --check

"$PY" tools/gen_bindings.py build/gen/engine >/dev/null
for f in core/api_lua.inc core/api_wasm.inc include/tc_api.h core/p8_lua.inc ../web/api_native.inc ../web/api_native.js aot/api_host.h ../cli/src/api_since.inc ../cli/src/instrument_since.inc core/instrument_names.inc; do
    cmp -s "$f" "build/gen/engine/$f" || { echo "stale generated file $f: run python tools/gen_bindings.py"; exit 1; }
done

. tools/sources.sh
sh ../examples/c-example/build.sh build/c-example.wasm
sh tools/build_wasm_prog.sh tests/plain_prog.c build/plain_prog.wasm
rm -rf build/rel-call && mkdir -p build/rel-call/src && cp tests/plain_prog.c build/rel-call/src/game.c && sed -i 's|"../include/tc_api.h"|"../../../include/tc_api.h"|' build/rel-call/src/game.c
(cd build/rel-call && sh ../../tools/build_wasm_prog.sh src/game.c out/game.wasm)
cmp build/plain_prog.wasm build/rel-call/out/game.wasm || { echo "build_wasm_prog.sh: relative paths from another directory give another module"; exit 1; }
sh tools/build_wasm_prog.sh tests/api_all.c build/api_all.wasm
sh tools/build_wasm_prog.sh tests/math_prog.c build/math_prog.wasm
sh tools/build_wasm_prog.sh tests/engine_prog.c build/engine_prog.wasm
sh tools/build_wasm_prog.sh tests/emu_prog.c build/emu_prog.wasm
L=build/launch
mkdir -p $L
sh tools/build_wasm_prog.sh tests/cart_prog.c $L/cart_prog.wasm
sh tools/build_wasm_prog.sh tests/cart_badsig.c $L/cart_badsig.wasm
sh tools/build_wasm_prog.sh tests/dataread_prog.c $L/dataread_prog.wasm
sh tools/build_wasm_prog.sh tests/ranged_prog.c $L/ranged_prog.wasm
sh tools/build_wasm_prog.sh tests/exit_prog.c $L/exit_prog.wasm
sh tools/build_wasm_prog.sh tests/screen_border_prog.c $L/screen_border_prog.wasm
"$PY" - <<'PYEOF'
import pathlib, subprocess, sys
L = pathlib.Path("build/launch")
starter_lua = pathlib.Path("../examples/lua-example/main.lua").read_bytes().replace(b"-- hints: yes\n", b"").replace(b"-- shelf: Examples\n", b"")   # the sample Lua program without its hint zone and shelf: the fixtures below ask for exact screens
def pack(out, src, *args, data=None):
    if data is not None:
        src = L / (out + ".bin"); src.write_bytes(data)
    subprocess.run([sys.executable, "tools/pack.py", *args, str(src), str(L / (out + ".t9"))], check=True, stdout=subprocess.DEVNULL)
# a shell of a few lines that reads the storage manager through sys_st_* and writes what it got into its save (tests/test_shell.c test_storage_api)
storage_shell = b"""function _init() local d = sys_st_delete("u/probe", 1) local n = sys_st_scan()
  save_put(0, string.pack("<i4i4s1s1i4i4i4s1s1s1i4i4s1", n, sys_st_volumes(), sys_st_vol_name(0), sys_st_text(0, ST_KEY), sys_st_vol_num(0, ST_TOTAL), sys_st_vol_num(0, ST_USED), sys_st_num(0, ST_BYTES),
    sys_st_text(0, ST_KIND), sys_st_text(1, ST_SAVES), sys_st_text(2, ST_PROGRAM), sys_st_num(1, ST_DELETABLE), d, sys_st_text(5, ST_KEY))) end
function _update() end function _draw() cls() end
"""
pack("shell_storage", None, "--type", "lua", "--id", "launcher", "--name", "Storage probe", data=storage_shell)
# a shell of a few lines for the file the player gives without a program (tests/test_file_offer.c): what sys_file() says, A opens the file in "gameboy", B refuses it
file_shell = b"""local function put(off, s) save_put(off, string.pack("<s1", s or "<nil>")) end
function _init() put(0, sys_file()) end
function _update() put(128, sys_file())
  if btnp(4) then save_put(256, string.pack("<i4", sys_file_open("gameboy"))) end
  if btnp(5) then save_put(256, string.pack("<i4", sys_file_open(nil))) end end
function _draw() cls() end
"""
pack("shell_file", None, "--type", "lua", "--id", "launcher", "--name", "File probe", data=file_shell)
pack("prog_wasm", L / "cart_prog.wasm", "--type", "wasm", "--id", "cartprog", "--name", "Cart program", "--opens", "tst bin2 big3")
pack("heavy", L / "cart_prog.wasm", "--type", "wasm", "--id", "heavy", "--name", "Heavy", "--compiled")
pack("heavy_opens", L / "cart_prog.wasm", "--type", "wasm", "--id", "heavyo", "--name", "Heavy opener", "--opens", "hv", "--compiled")
pack("light", L / "cart_prog.wasm", "--type", "wasm", "--id", "light", "--name", "Light")
# six more programs that open .op (test_shell's sweep): more than five suitable programs make two groups on "Where to open the file?"
for i in range(1, 7):
    pack(f"prog_op{i}", L / "cart_prog.wasm", "--type", "wasm", "--id", f"op{i}", "--name", f"Opener number {i}", "--opens", "op")
# data_read (tests/dataread_prog.c): a program, the cart it is started with, a BIOS stored raw (--no-compress: read where it lies in the file) and a compressible one (deflated: inflated whole, then ranges)
pack("prog_dr", L / "dataread_prog.wasm", "--type", "wasm", "--id", "drprog", "--name", "Data read program")
pack("dr_game", None, "--type", "data", "--target", "drprog", "--name", "Game", data=b"GAME-ROM")
pack("dr_bios", None, "--type", "data", "--target", "drprog", "--name", "BIOS", "--no-compress", data=bytes(i for i in range(100)))
pack("dr_zip", None, "--type", "data", "--target", "drprog", "--name", "Zip", data=bytes(i * 7 % 251 for i in range(4000)) * 2)
# ranged data carts (flag 64, tests/ranged_prog.c): 768 KB and 1 MB of hashed bytes that deflate does not shrink. R768 is made ranged by the packer because the file would not fit the 448 KB file window, R1M is asked for. Both are larger than the file window
def mix(i):
    x = (i * 2654435761) & 0xFFFFFFFF
    x ^= x >> 15
    x = (x * 2246822519) & 0xFFFFFFFF
    x ^= x >> 13
    return x >> 24
pack("prog_rg", L / "ranged_prog.wasm", "--type", "wasm", "--id", "rgprog", "--name", "Ranged program")
pack("rg_768", None, "--type", "data", "--target", "rgprog", "--name", "R768", data=bytes(mix(i) for i in range(768 * 1024)))
pack("rg_1m", None, "--type", "data", "--target", "rgprog", "--name", "R1M", "--ranged", data=bytes(mix(i) for i in range(1024 * 1024)))
# the same bytes in blocks of every size of the format (docs/cart.md "Blocks"): blocky() of tests/ranged_prog.c, an odd length
blocky = bytes(mix(i) if (i >> 16) % 5 == 2 else mix(i >> 5) for i in range(5 * 65536 + 12345))
for kb in (4, 8, 16, 32, 64):
    pack(f"rg_b{kb}", None, "--type", "data", "--target", "rgprog", "--name", f"B{kb}", "--ranged", "--block-kb", str(kb), data=blocky)
pack("ab_one", L / "cart_prog.wasm", "--type", "wasm", "--id", "ab-one", "--name", "Arduboy one")      # the launcher groups the ids "ab-..." under a card "Arduboy"
pack("ab_two", L / "cart_prog.wasm", "--type", "wasm", "--id", "two-game", "--name", "Arduboy two", "--shelf", "Arduboy")   # no "ab-" prefix: the shelf groups it
pack("ai_one", L / "cart_prog.wasm", "--type", "wasm", "--id", "ai-one", "--name", "AI one")
# the hint zone (record 0x0B): a program that declares it, a data cart of such a program (alone, and with texts of its own), and the screen a requirement is checked against
pack("prog_hints", L / "cart_prog.wasm", "--type", "wasm", "--id", "hintprog", "--name", "Hint program", "--hints")
lua_hints = b"function _init() dset(0, height()) end function _update60() hints{A = 'go'} end function _draw() cls() end\n"
pack("hints_lua", None, "--type", "lua", "--id", "hintsg", "--name", "Hints game", "--hints", data=lua_hints)
pack("hints_fit", None, "--type", "lua", "--id", "hintsfit", "--name", "Hints 400x228", "--hints", "--screen", "400x228", data=lua_hints)
pack("hints_need", None, "--type", "lua", "--id", "hintsneed", "--name", "Hints 400x240", "--hints", "--screen", "400x240", data=lua_hints)
pack("data_hints", None, "--type", "data", "--target", "hintprog", "--name", "data_hints", data=b"Dhello")
pack("data_hints_how", None, "--type", "data", "--target", "hintprog", "--name", "data_hints_how", "--how", "Play it", data=b"Dhello")
pack("prog_badsig", L / "cart_badsig.wasm", "--type", "wasm", "--id", "badsig", "--name", "Bad signature")
pack("prog_lua", None, "--type", "lua", "--id", "starter-lua", "--name", "Starter", data=starter_lua)
pack("prog_plain", "build/plain_prog.wasm", "--type", "wasm", "--id", "plain", "--name", "Plain", "--opens", "tst")   # a program that exports no cart_buffer / cart_file
pack("prog_big", None, "--type", "lua", "--id", "big", "--name", "Big", data=b"--" + b"x" * 1100000)  # over the S3 profile's 1 MB pool
pack("prog_badwasm", None, "--type", "wasm", "--id", "bad", "--name", "Bad", data=b"not a module")
for name, target, data in (("data_ok", "cartprog", b"Dhello"), ("data_other", "cartprog", b"Dother"), ("data_refused", "cartprog", b"Xhello"),
        ("data_toobig", "cartprog", b"D" * 65), ("data_nohost", "nosuch", b"Dhello"),
        ("data_lua_target", "starter-lua", b"Dhello"), ("data_plain", "plain", b"Dhello"),
        ("data_badsig", "badsig", b"Dhello"),
        ("data_over_pool", "cartprog", b"D" + b"x" * 1100000)):   # over the pool (1024 KB), inside the data window (1216 KB): data is not code
    pack(name, None, "--type", "data", "--target", target, "--name", name, data=data)
# an ordinary data cart whose body is over the data window: pack.py makes a ranged cart of it (HANDED_MAX), another packer may not, and the launcher has to refuse it
(L / "data_over_file.bin").write_bytes(b"D" + b"x" * 1300000)
subprocess.run([sys.executable, "-c", "import sys; sys.path.insert(0, 'tools'); import pack; pack.HANDED_MAX = 1 << 30; pack.main()", "--type", "data", "--target", "cartprog", "--name", "data_over_file",
                str(L / "data_over_file.bin"), str(L / "data_over_file.t9")], check=True, stderr=subprocess.DEVNULL)
# a user's file: the extension of the file record picks the kind the program is told (cart_prog.c); big3 is refused by the program, nope (not in `opens`) is told kind 0, tst by a program without cart_file
for name, target, ext in (("file_tst", "cartprog", "tst"), ("file_bin2", "cartprog", "bin2"), ("file_big3", "cartprog", "big3"), ("file_nope", "cartprog", "nope"), ("file_noexport", "plain", "tst")):
    pack(name, None, "--type", "data", "--target", target, "--name", name, "--file-ext", ext, data=b"xyz123")
# names that do not fit a save key (core/launch.c data_id): 64 ASCII bytes twice with one start, and 63 bytes of multibyte characters
for name, label in (("g" * 64, "data_long1"), ("g" * 60 + "hhhh", "data_long2"), ("a" + "\u00e9" * 31, "data_utf8")):
    pack(label, None, "--type", "data", "--target", "cartprog", "--name", name, data=b"Dhello")
# board profiles (tests/test_board.c): carts that ask for a screen / memory, a code body between the C3 and S3 pools, and blobs between their file limits
pack("prog_sample", None, "--type", "lua", "--id", "sample", "--name", "Sample without a requirement", data=starter_lua)   # adapts to any display
pack("need_400", None, "--type", "lua", "--id", "n400", "--name", "Needs 400x240", "--screen", "400x240", data=starter_lua)
pack("need_400_wasm", L / "cart_prog.wasm", "--type", "wasm", "--id", "n400w", "--name", "Needs 400x240 (WASM)", "--screen", "400x240")
pack("need_128", None, "--type", "lua", "--id", "n128", "--name", "Needs 128x128", "--screen", "128x128", data=starter_lua)
pack("need_min_400", None, "--type", "lua", "--id", "nm400", "--name", "Needs at least 400x240", "--screen-min", "400x240", data=starter_lua)
pack("need_min_wasm", L / "cart_prog.wasm", "--type", "wasm", "--id", "nm400w", "--name", "Needs at least 400x240 (WASM)", "--screen-min", "400x240")
pack("need_heap", None, "--type", "lua", "--id", "nheap", "--name", "Needs 1500 KB", "--screen", "128x64", "--min-heap", "1500", data=starter_lua)
pack("need_pool", None, "--type", "lua", "--id", "npool", "--name", "Needs 512 KB pool", "--screen", "128x64", "--min-pool", "512", data=starter_lua)
pack("pool_100k", None, "--type", "lua", "--id", "p100k", "--name", "100 KB code", data=b"function _init() end function _update() end function _draw() end\n--" + b"x" * 100000)
# data carts of blobs for a Lua program (core/expand.c): the program reads them with data(name); the first cart by name wins a repeated name; one blob is too big for the data window next to its cart
exp_lua = b"""function _init()
  local names = data() dset(0, #names)
  local a = data("a.txt") dset(1, #a) dset(2, a:byte(1))
  local b = data("b.bin") dset(3, #b) dset(4, b:byte(256))
  dset(5, pcall(function() return a:byte(1) end) and 0 or 1)
  dset(6, data("nosuch") == nil and 1 or 0)
  local z = data("z.bin") dset(7, #z) dset(8, z:byte(2000)) dset(9, array(4, "u8", z)[0])
  dset(10, #data("a.txt"))
  local sum = 0 for i = 1, 20 do sum = sum + data("a.txt"):byte(i) end dset(11, sum)
  dset(12, data("b.bin"):byte(2)) dset(13, data("a.txt"):byte(1))
  local x, y = data("a.txt"), data("a.txt") dset(14, pcall(function() return x:byte(1) + y:byte(2) end) and 1 or 0)
  dset(15, data("z.bin"):byte(2000)) dset(16, data("a.txt"):byte(6000))
end function _update() end function _draw() cls() end
"""
pack("prog_exp", None, "--type", "lua", "--id", "expprog", "--name", "Expansion program", data=exp_lua)
big_lua = b"""function _init() local ok, msg = pcall(data, "huge") dset(0, ok and 1 or 0) dset(1, (not ok and tostring(msg):find("together", 1, true)) and 1 or 0) end function _update() end function _draw() cls() end
"""
pack("prog_expbig", None, "--type", "lua", "--id", "expbig", "--name", "Big blob program", data=big_lua)
def pack_blobs(out, target, name, files):
    d = L / (out + ".d"); d.mkdir(exist_ok=True)
    for n, b in files.items(): (d / n).write_bytes(b)
    subprocess.run([sys.executable, "tools/pack.py", "--type", "data", "--target", target, "--name", name, "--blob-dir", str(d), str(L / (out + ".t9"))], check=True, stdout=subprocess.DEVNULL)
import random
rng = random.Random(7)
pack_blobs("exp_blobs", "expprog", "Expansion A", {"a.txt": b"alpha " * 1000, "b.bin": bytes(range(256)) * 4})
pack_blobs("exp_zeta", "expprog", "Zeta", {"z.bin": bytes(i * 7 % 251 + 1 for i in range(3000)), "a.txt": b"zeta"})
pack_blobs("exp_huge", "expbig", "Huge", {"huge": bytes(rng.choice(b"abcdefgh") for _ in range(1000000))})   # 1 MB raw, about 375 KB deflated: raw + file does not fit the 1216 KB window
# a program with 20 and with 100 data carts of blobs and as many plain ones (core/expand.c has no limit on them): the program "expmanyN" reads blob m<i> of cart "Many <i>" for every i, then two of them in every frame;
# "Plain <i>" is read with data_read by the test. "Plain 003" is in two layers (versions 1 and 2).
def many(n):
    prog = ("function _init()\n  local names = data() dset(0, #names)\n  local found, sum = 0, 0\n  for i = 0, %d do local b = data('m' .. i) if b then found = found + 1 sum = sum + b:byte(1) end end\n  dset(1, found) dset(2, sum)\n"
            "  dset(5, data('nosuch') == nil and 1 or 0)\nend\nfunction _update() local f = (dget(3) or 0) + 1 dset(3, f) dset(4, data(f %% 2 == 0 and 'm1' or 'm%d'):byte(1)) end function _draw() cls() end\n") % (n - 1, n - 1)
    jobs = [("prog_many%d" % n, ["--type", "lua", "--id", "expmany%d" % n, "--name", "Many program %d" % n], prog.encode())]
    for i in range(n):
        d = L / ("many%d_%03d.d" % (n, i)); d.mkdir(exist_ok=True)
        (d / ("m%d" % i)).write_bytes(bytes([i % 250 + 1]) * 200)
        jobs.append(("many%d_%03d" % (n, i), ["--type", "data", "--target", "expmany%d" % n, "--name", "Many %03d" % i, "--blob-dir", str(d)], None))
        jobs.append(("plain%d_%03d" % (n, i), ["--type", "data", "--target", "expmany%d" % n, "--name", "Plain %03d" % i], bytes([i % 250 + 1]) * 64))
    jobs.append(("plain%d_003v2" % n, ["--type", "data", "--target", "expmany%d" % n, "--name", "Plain 003", "--version", "2"], bytes([99]) * 64))
    def one(j):
        out, args, body = j
        if body is None: subprocess.run([sys.executable, "tools/pack.py", *args, str(L / (out + ".t9"))], check=True, stdout=subprocess.DEVNULL)
        else:
            src = L / (out + ".bin"); src.write_bytes(body)
            subprocess.run([sys.executable, "tools/pack.py", *args, str(src), str(L / (out + ".t9"))], check=True, stdout=subprocess.DEVNULL)
    return jobs, one
from concurrent.futures import ThreadPoolExecutor
with ThreadPoolExecutor(6) as ex:
    for n in (20, 100):
        jobs, one = many(n)
        list(ex.map(one, jobs))
(L / "z1100k.bin").write_bytes(bytes(1100 * 1024))
pack("blob_1100k", None, "--type", "lua", "--id", "b1100k", "--name", "1100 KB blob", "--blob", "z=" + str(L / "z1100k.bin"), data=starter_lua)
good = (L / "prog_wasm.t9").read_bytes()
(L / "bad_crc.t9").write_bytes(good[:25] + bytes([good[25] ^ 1]) + good[26:])   # a name byte: the CRC covers the header
(L / "truncated.t9").write_bytes(good[:len(good) // 2])
(L / "garbage.t9").write_bytes(b"this is not a cartridge at all, just text")
PYEOF
"$PY" tests/gen_blobs.py $L
mkdir -p build/help build/hints build/receive
"$PY" tests/gen_help.py build/help
UB="-O1 -g -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=undefined"
OBJS="$(third_party_objs build/obj-native -O2) $(run_objs build/obj-ubsan "$UB")"
"$PY" tests/test_aot.py
$CC -std=c11 $UB -Icore -Ipanels -Itests $SRC $PANELS $OBJS $(launch_objs build/obj-ubsan "$UB") tests/test_run.c tests/test_panels.c tests/test_lua_limits.c tests/test_lua_idle.c tests/test_lua_alloc.c tests/test_wasm_limits.c tests/test_sleep.c tests/test_untrusted.c tests/test_api.c tests/test_launch.c tests/test_aot_cart.c tests/test_blobs.c tests/test_relaunch.c tests/test_p8.c tests/test_pico8.c tests/test_array.c tests/test_sheet.c tests/test_board.c tests/test_board_carts.c tests/test_algo.c tests/test_algo_cost.c tests/test_geom.c tests/test_xform.c tests/test_math.c tests/test_rnd.c tests/test_sort.c tests/test_algo_box.c tests/test_dlist.c tests/algo_det.c tests/test_fx.c tests/test_fx_ease.c tests/test_help.c tests/test_receive.c tests/test_hints.c tests/test_battery.c tests/test_icons.c tests/test_graphics.c tests/test_cjk_wrap.c tests/test_columns.c tests/test_columns_auto.c tests/test_terrain_run.c tests/test_planet.c tests/test_seam.c tests/test_grid.c tests/test_grid_portal.c tests/test_grid_edges.c tests/test_grid_mixed.c tests/test_grid_open.c tests/test_grid_spr.c tests/test_grid_auto.c tests/test_grid_wall.c tests/test_par.c tests/test_ls027b7dh01.c -Ithird_party/wasm3 -lm -lpthread -o build/test_run
# tcache_count=0: mallinfo counts chunks in glibc's tcache as in use, which distorts the heap growth that test_relaunch measures.
mkdir -p build/algo
"$PY" tests/gen_algo_vectors.py build/algo/vectors.lua
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore --target=wasm32-wasi -mcpu=mvp -mexec-model=reactor -fno-math-errno -Wl,--gc-sections -Wl,-z,stack-size=16384 -Wl,--initial-memory=131072 \
    -Wl,--export=det_noise -Wl,--export=det_ray -Wl,--export=det_ray_float tests/algo_det.c core/algo_noise.c core/algo_ray.c -o build/algo/det.wasm
GLIBC_TUNABLES=glibc.malloc.tcache_count=0 ./build/test_run ../examples/lua-example/main.lua build/c-example.wasm tests/p8_checks.lua tests/array_checks.lua tests/sheet_checks.lua
$CC -std=c11 $UB -Icore -Itests $SRC $OBJS tests/p8_run.c -lm -lpthread -o build/p8_run
./build/p8_run tests/float_same.lua 40 build/float_same.bin | sed -n 's/^.*\(SAME .*\)$/\1/p' > build/float_same.txt
diff build/float_same.txt tests/float_same.expected || { echo "a float function gives other bits than tests/float_same.expected"; exit 1; }
# 12 KB is the stack for wasm3 on a board with a 16 KB engine task. Stack frames on this host are larger than on Xtensa.
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore $SRC $(nosib_objs) tests/test_wasm_stack.c -lm -lpthread -o build/test_wasm_stack
for m in api_all emu_prog engine_prog math_prog plain_prog c-example; do ./build/test_wasm_stack build/$m.wasm 12288 || exit 1; done
./build/test_wasm_stack build/api_all.wasm 0 - 3000     # A stack limit 3 KB below the start must give the stack error, not a crash.
"$PY" tests/check_api_names.py build/lua_globals.txt
$CC -std=c11 $UB -Icore -Itests $SRC $OBJS tests/test_bigscreen.c -lm -lpthread -o build/test_bigscreen
./build/test_bigscreen
for f in build/help/*-[0-9]*x[0-9]*.bin; do b=${f%.bin}; wh=${b##*-}; "$PY" tools/png.py "$f" "build/verify/${b#build/help/}.png" 3 "$wh" >/dev/null; done
for f in build/receive/*-[0-9]*x[0-9]*.bin; do b=${f%.bin}; wh=${b##*-}; "$PY" tools/png.py "$f" "build/verify/rx-${b#build/receive/}.png" 3 "$wh" >/dev/null; done
"$PY" tests/check_qr.py build/receive
for f in build/hints/hints-*-[0-9]*x[0-9]*.bin; do b=${f%.bin}; wh=${b##*-}; "$PY" tools/png.py "$f" "build/verify/${b#build/hints/}.png" 3 "$wh" >/dev/null; done
"$PY" tools/png.py build/hints/icons-400x240.bin build/hints/icons-wide.png 3 >/dev/null


$CC -std=c11 $UB -Icore -Itests $SRC $OBJS tests/test_chip.c tests/test_chip_enforce.c tests/test_chip_panel.c -lm -o build/test_chip
./build/test_chip

$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests tests/test_box_core.c core/algo_box.c core/algo_cell.c -lm -o build/test_box_core
./build/test_box_core
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests tests/test_segs_order.c core/algo_hit.c core/algo_box.c -lm -o build/test_segs_order
./build/test_segs_order
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore --target=wasm32-freestanding -nostdlib \
    -fno-builtin -rdynamic -Wl,--no-entry $SRC core/mem.c -o build/core.wasm
echo "wasm32-freestanding: core links ($(wc -c < build/core.wasm) bytes)"

I2S="../cli/src/i2s.c ../cli/src/i2s_dither.c ../cli/src/i2s_resample.c"
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -I../cli/src $I2S tests/test_i2s.c -lm -o build/test_i2s
./build/test_i2s

CART="core/cart.c core/crc32.c core/inflate.c"
"$PY" third_party/lua-dict/gen.py --check >/dev/null
"$PY" tests/gen_fixtures.py build/cart
"$PY" tests/test_pack.py
CC="$CC" "$PY" tests/test_engine_need.py
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore core/aot.c $CART tests/test_aot.c -o build/test_aot
./build/test_aot
$CC -std=c11 -O1 -Wall -Wextra -Werror -w -Icore tests/test_aot_math.c -lm -o build/test_aot_math
./build/test_aot_math
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore tests/test_aot_entry.c -o build/test_aot_entry
./build/test_aot_entry
CART_TESTS="tests/test_cart.c tests/test_cart_fields.c tests/test_cart_opens.c tests/test_inflate.c tests/test_inflate_dyn.c tests/test_dict.c"
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests $CART $CART_TESTS -o build/test_cart
./build/test_cart
$CC -std=gnu11 -O2 -Wall -Wextra -Werror -Icore core/inflate.c tests/test_p8z.c -o build/test_p8z
./build/test_p8z
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests core/crc32.c core/inflate.c tests/test_cart_unknown_flag.c -o build/test_cart_unknown_flag
./build/test_cart_unknown_flag
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests \
    $CART $CART_TESTS -o build/test_cart_ubsan
./build/test_cart_ubsan
FUZZ="-std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests/fuzz tests/fuzz/fuzz.c"
$CC $FUZZ $SRC core/inflate.c tests/fuzz/fuzz_music.c -o build/fuzz_music
./build/fuzz_music tests/fuzz/crash/music/* 2> build/fuzz_music.log || { cat build/fuzz_music.log; exit 1; }
$CC $FUZZ core/arena.c core/modem_dsp.c core/modem_chirp.c core/modem_seg.c core/modem_rx.c core/modem_fec.c core/modem_pkt.c core/modem_rlnc.c core/rand.c $CART tests/modem_host.c tests/fuzz/fuzz_modem_pkt.c \
    -Wl,--wrap=mrx_chirp_search,--wrap=mrx_header,--wrap=mrx_demod -o build/fuzz_modem_pkt
./build/fuzz_modem_pkt tests/fuzz/crash/modem_pkt/* 2> build/fuzz_modem_pkt.log || { cat build/fuzz_modem_pkt.log; exit 1; }
$CC $FUZZ $CART core/store.c core/arena.c core/expand.c core/aot.c core/cover.c tests/fuzz/fuzz_cart.c -o build/fuzz_cart
./build/fuzz_cart tests/fuzz/crash/cart/* 2> build/fuzz_cart.log || { cat build/fuzz_cart.log; exit 1; }
# wasm3 0.5.0 writes outside its memory on some of these modules, which are published proof-of-concept files.
mkdir -p build/wasm_gen
sed -nE 's/^ *(\{"[a-z0-9_]+", "[vi]\(i*\)"), w_.*/\1},/p' core/api_wasm.inc > build/wasm_gen/api_list.inc
"$PY" -c "import random; r = random.Random(5); [open(f'build/wasm_gen/{i:03}.bin', 'wb').write(r.randbytes(200 + i * 9)) for i in range(400)]"
$CC $FUZZ $W3_FLAGS $SRC $OBJS tests/fuzz/fuzz_wasm.c -lm -lpthread -o build/fuzz_wasm
./build/fuzz_wasm tests/fuzz/crash/wasm/* > build/fuzz_wasm.log 2>&1 || { tail -20 build/fuzz_wasm.log; exit 1; }
$CC $FUZZ $W3_FLAGS $SRC $OBJS -DFUZZ_WASM_GEN -Ibuild/wasm_gen tests/fuzz/fuzz_wasm.c -lm -lpthread -o build/fuzz_wasm_gen
./build/fuzz_wasm_gen build/wasm_gen/*.bin > build/fuzz_wasm_gen.log 2>&1 || { tail -20 build/fuzz_wasm_gen.log; exit 1; }
STORE_TESTS="tests/test_store.c"
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests \
    core/store.c core/arena.c $CART $STORE_TESTS -o build/test_store
./build/test_store
W=build/window
rm -rf $W && mkdir -p $W/blobs
"$PY" - <<'PYEOF'
import pathlib, subprocess, sys
W = pathlib.Path("build/window")
pat = lambda n: bytes(i * 7 % 251 for i in range(n))
(W / "blobs" / "small").write_bytes(pat(100 << 10))
(W / "blobs" / "big").write_bytes(pat(700 << 10))
def pack(out, *args): subprocess.run([sys.executable, "tools/pack.py", "--type", "data", "--target", "wprog", *args, str(W / out)], check=True, stdout=subprocess.DEVNULL)
pack("blobs.t9", "--name", "Blobs", "--blob-dir", str(W / "blobs"))
for name, n in (("Zipsmall", 100 << 10), ("Zipbig", 600 << 10)):
    (W / (name + ".bin")).write_bytes(pat(n))
    pack(name.lower() + ".t9", "--name", name, str(W / (name + ".bin")))
(W / "Stored.bin").write_bytes(pat(316 << 10))
pack("stored.t9", "--name", "Stored", "--no-compress", str(W / "Stored.bin"))
# a ranged body of 64 KB blocks: 2 MB and a tail, text-like runs, and noise in every fifth block (stored as it is)
import random
rng = random.Random(3)
words = [bytes(rng.randrange(97, 123) for _ in range(rng.randrange(3, 9))) + b" " for _ in range(300)]
body = bytearray()
for i in range(33):
    if i % 5 == 2: body += bytes(rng.randrange(256) for _ in range(65536))
    else:
        blk = bytearray()
        while len(blk) < 65536: blk += rng.choice(words)
        body += blk[:65536]
body = bytes(body[:(2 << 20) + 12345])
(W / "Blocks.bin").write_bytes(body)
pack("blocks.t9", "--name", "Blocks", "--ranged", str(W / "Blocks.bin"))
PYEOF
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests $SRC $CART core/arena.c core/expand.c core/fx_timer.c tests/test_window.c -lm -o build/test_window
./build/test_window
"$PY" tests/test_instruments.py
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests $SRC $CART core/arena.c core/expand.c core/fx_timer.c tests/test_instruments.c -lm -o build/test_instruments
./build/test_instruments
sh tests/check_statics.sh "$CC"
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests core/hib.c core/hib_lz.c core/hib_df.c core/inflate.c core/crc32.c tests/test_hib.c -o build/test_hib
./build/test_hib
for f in $CART; do
    $CC -std=c11 -Os -Wall -Wextra -Werror -Icore --target=wasm32-freestanding -nostdlib -fno-builtin \
        -c "$f" -o "build/$(basename "${f%.c}").o"
done
$CC --target=wasm32-freestanding -nostdlib -Wl,--no-entry -Wl,--export=tc_cart_parse \
    -Wl,--export=tc_cart_body build/cart.o build/crc32.o build/inflate.o -o build/cart.wasm -Icore core/mem.c
echo "wasm32-freestanding: cart.o $(wc -c < build/cart.o) + crc32.o $(wc -c < build/crc32.o) + inflate.o $(wc -c < build/inflate.o) bytes; linked cart.wasm $(wc -c < build/cart.wasm) bytes"

# Modem tests run only with MODEM_REF (reference encoder directory with vectors/) and MODEM_PY (Python with numpy, scipy, reedsolo).
if [ -d "${MODEM_REF:-}/vectors" ] && [ -x "${MODEM_PY:-}" ]; then
export MODEM_REF
M=build/modem
mkdir -p $M
"$PY" tests/gen_modem_vectors.py build/modem_vectors.h
# Only the first 76000 bytes of core.wasm: the receiver accepts a packed cart of at most about 29.8 KB.
head -c 76000 build/core.wasm > $M/e2e_sample.wasm
"$PY" tools/pack.py --type wasm --id modem-e2e --name "Modem e2e" $M/e2e_sample.wasm $M/e2e.t9 >/dev/null
"$MODEM_PY" -W ignore tests/gen_modem_e2e.py $M/e2e.t9 $M 2>/dev/null
MODEM="core/modem_fec.c core/modem_pkt.c core/modem_rlnc.c core/rand.c core/crc32.c core/cart.c core/inflate.c"
MODEM_TESTS="tests/test_modem.c tests/test_modem_fec.c tests/test_modem_pkt.c tests/test_modem_rlnc.c tests/test_modem_e2e.c"
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests -Ibuild $MODEM $MODEM_TESTS -o build/test_modem
./build/test_modem
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests -Ibuild \
    $MODEM $MODEM_TESTS -o build/test_modem_ubsan
./build/test_modem_ubsan >/dev/null
for f in core/modem_fec.c core/modem_pkt.c core/modem_rlnc.c core/rand.c core/crc32.c; do
    $CC -std=c11 -Oz -Wall -Wextra -Werror -Icore --target=wasm32-freestanding -nostdlib -fno-builtin \
        -c "$f" -o "$M/$(basename "${f%.c}").o"
done
EXPORTS="$(for f in tc_gf_init tc_gf_mul tc_gf_inv tc_rs_decode tc_crc8 tc_crc16 tc_pkt_parity tc_pkt_dl tc_pkt_len tc_pkt_parse \
    tc_pkt_decode tc_seg_hdr_parse tc_seg_bsym tc_seg_groups tc_grp_deinterleave tc_grp_dewhiten tc_rlnc_bytes tc_rlnc_init \
    tc_rlnc_matches tc_rlnc_add tc_rlnc_finish; do printf ' -Wl,--export=%s' $f; done)"
$CC -Oz -fno-builtin --target=wasm32-freestanding -nostdlib -Wl,--no-entry $EXPORTS -Wl,--strip-all $M/modem_fec.o $M/modem_pkt.o $M/modem_rlnc.o \
    $M/rand.o $M/crc32.o core/mem.c -Icore -o $M/modem.wasm
echo "wasm32-freestanding -Oz: modem_fec.o $(wc -c < $M/modem_fec.o) + modem_pkt.o $(wc -c < $M/modem_pkt.o) + modem_rlnc.o $(wc -c < $M/modem_rlnc.o) bytes; linked with rand, crc32, mem, all exported, stripped: modem.wasm $(wc -c < $M/modem.wasm) bytes"

if [ ! -f $M/rx/.done ] || [ tests/gen_modem_rx.py -nt $M/rx/.done ] || [ $M/e2e_cart.bin -nt $M/rx/.done ]; then
    "$MODEM_PY" -W ignore tests/gen_modem_rx.py $M/e2e_cart.bin $M >/dev/null 2>&1
    touch $M/rx/.done
fi
RX="tests/modem_host.c core/arena.c core/modem_dsp.c core/modem_chirp.c core/modem_seg.c core/modem_rx.c core/modem_fec.c core/modem_pkt.c core/modem_rlnc.c core/rand.c core/crc32.c core/cart.c core/inflate.c"
$CC -std=c11 -O2 -Wall -Wextra -Werror -Icore -Itests $RX tests/test_modem_rx.c -o build/test_modem_rx
./build/test_modem_rx
$CC -std=c11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined -Wall -Wextra -Werror -Icore -Itests $RX tests/test_modem_rx.c \
    -o build/test_modem_rx_ubsan
./build/test_modem_rx_ubsan >/dev/null
for f in tests/modem_host.c core/arena.c core/modem_dsp.c core/modem_chirp.c core/modem_seg.c core/modem_rx.c; do
    $CC -std=c11 -Oz -Wall -Wextra -Werror -Icore --target=wasm32-freestanding -nostdlib -fno-builtin \
        -c "$f" -o "$M/$(basename "${f%.c}").o"
done
$CC -Oz -fno-builtin --target=wasm32-freestanding -nostdlib -Wl,--no-entry -Wl,--export=tc_modem_reset -Wl,--export=tc_modem_push16 \
    -Wl,--export=tc_modem_push48 -Wl,--export=tc_modem_flush -Wl,--export=tc_modem_status -Wl,--export=tc_modem_result -Wl,--strip-all \
    $M/modem_host.o $M/arena.o $M/modem_dsp.o $M/modem_chirp.o $M/modem_seg.o $M/modem_rx.o $M/modem_fec.o $M/modem_pkt.o $M/modem_rlnc.o $M/rand.o $M/crc32.o \
    core/mem.c -Icore -o $M/modem_rx.wasm
echo "wasm32-freestanding -Oz: modem receiver (DSP + integer layer, rand, crc32, mem) modem_rx.wasm $(wc -c < $M/modem_rx.wasm) bytes"
else
    echo "SKIP modem receiver tests: MODEM_REF and MODEM_PY are not set to a reference modem"
fi
"$PY" tests/gen_cover.py build/cover
Sh=build/shell
mkdir -p $Sh
cat launcher/parts/*.lua tests/shell_probe.lua > $Sh/launcher_probe.lua
"$PY" tools/pack.py --type lua --id launcher --name Launcher $Sh/launcher_probe.lua $Sh/launcher_probe.t9 >/dev/null
printf 'function _init() end function _update() end function _draw() end\n' > $Sh/mine.lua
"$PY" tools/pack.py --type lua --id mine --name Mine $Sh/mine.lua $Sh/mine.t9 >/dev/null
"$PY" tools/pack.py --type lua --id longest --name "A program name, 32 characters.." --shelf "A shelf name of 32 bytes, at max" $Sh/mine.lua $Sh/long.t9 >/dev/null
"$PY" tools/pack.py --type lua --id taglua --name "Tag game" --shelf "Tag shelf" $Sh/mine.lua $Sh/taglua.t9 >/dev/null
"$PY" tools/pack.py --type wasm --id tagprog --name "Tag player" --shelf "Tag shelf" --opens tg build/launch/cart_prog.wasm $Sh/tagprog.t9 >/dev/null
for d in "alpha:cartprog:Alpha data" "beta:cartprog:Beta data" "user:cartprog:User data" "user2:cartprog:User data 2" "tag:tagprog:Tag data" "mine:mine:Mine data"; do
    n=${d%%:*}; r=${d#*:}; target=${r%%:*}; name=${r#*:}
    printf 'D%s' "$n" > $Sh/data_$n.bin
    "$PY" tools/pack.py --type data --target "$target" --name "$name" $Sh/data_$n.bin $Sh/data_$n.t9 >/dev/null
done
$CC -std=c11 $UB -Icore -Itests $SRC $OBJS $(launch_objs build/obj-ubsan "$UB") tests/test_shell.c -lm -o build/test_shell
./build/test_shell
$CC -std=c11 $UB -Icore -Itests $SRC $OBJS $(launch_objs build/obj-ubsan "$UB") tests/test_shell_c.c -lm \
    -Wl,--wrap=tc_cls,--wrap=tc_text,--wrap=tc_textbox,--wrap=tc_rect,--wrap=tc_rectfill,--wrap=tc_hline,--wrap=tc_clip,--wrap=tc_clip_reset,--wrap=tc_modem_status,--wrap=tc_modem_result -o build/test_shell_c
./build/test_shell_c
$CC -std=c11 $UB -DTC_ARENA_HOST=1 -Icore -Itests $SRC $(third_party_objs build/obj-native -O2) $(run_objs build/obj-arena-run "$UB" -DTC_ARENA_HOST=1) $(launch_objs build/obj-arena-launch "$UB" -DTC_ARENA_HOST=1) tests/test_shell_c.c -lm \
    -Wl,--wrap=tc_cls,--wrap=tc_text,--wrap=tc_textbox,--wrap=tc_rect,--wrap=tc_rectfill,--wrap=tc_hline,--wrap=tc_clip,--wrap=tc_clip_reset,--wrap=tc_modem_status,--wrap=tc_modem_result -o build/test_shell_c_host
./build/test_shell_c_host
$CC -std=c11 $UB -Icore -Itests $SRC $OBJS $(launch_objs build/obj-ubsan "$UB") tests/test_cover.c -lm -o build/test_cover
./build/test_cover
$CC -std=c11 $UB -Icore -Itests $SRC $OBJS $(launch_objs build/obj-ubsan "$UB") tests/test_file_offer.c -lm -o build/test_file_offer
./build/test_file_offer
# music: the module player against libopenmpt on the local test songs (build/music-songs, never in the repository); skipped when they are not there
sh tests/music/xm_compare.sh
