# Sourced by web/build.sh and tests/run.sh. CC must be set and the current directory must be engine/.
LUA_SRC="lapi lcode lctype ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser lstate lstring ltable ltm lundump lvm lzio lauxlib lbaselib lcorolib lmathlib lstrlib ltablib lutf8lib"
W3_SRC="m3_bind m3_code m3_compile m3_core m3_emit m3_env m3_exec m3_function m3_info m3_module m3_optimize m3_parse"
# luai_makeseed: fixed string-hash seed, so pairs() order does not depend on time or addresses
LUA_FLAGS="-DLUA_32BITS=1 -DTC_LUA_OPCOUNT=1 -Dluai_makeseed(L)=0u -Ithird_party/lua"
# The wasm3 memory cap is above the heap of any board, so the board's heap is the real limit.
W3_FLAGS="-fwrapv -Dd_m3MaxLinearMemoryPages=1024 -Dd_m3RecordBacktraces=1 -Ithird_party/wasm3"

fresh() { [ -f "$1" ] && [ -z "$(find third_party/lua third_party/wasm3 -name '*.[ch]' -newer "$1")" ]; }

third_party_objs() {
    dir="$1-$(printf %s "$LUA_FLAGS $W3_FLAGS $*" | cksum | cut -d' ' -f1)"; shift
    mkdir -p "$dir"
    for f in $LUA_SRC; do
        o="$dir/$f.o"; s="third_party/lua/$f.c"
        fresh "$o" || $CC -std=c99 -w $LUA_FLAGS "$@" -c "$s" -o "$o"
        echo "$o"
    done
    for f in $W3_SRC; do
        o="$dir/$f.o"; s="third_party/wasm3/$f.c"
        fresh "$o" || $CC -std=c99 -w $W3_FLAGS "$@" -c "$s" -o "$o"
        echo "$o"
    done
}

run_objs() {
    dir=$1; warn=$2; shift 2
    mkdir -p "$dir"
    $CC -std=c11 $warn -Icore "$@" -c core/run.c -o "$dir/run.o"
    $CC -std=c11 $warn -Icore $LUA_FLAGS "$@" -c core/run_lua.c -o "$dir/run_lua.o"
    for f in lua_p8 lua_cost lua_blob lua_array lua_sheet lua_algo lua_algo_grid lua_algo_ser lua_algo_bulk lua_algo_geom algo_geom p8_c_geom lua_algo_xform algo_xform p8_c_xform algo_life algo_noise algo_grid algo_ray algo_hit algo_bulk algo_sort lua_algo_sort p8_c_sort lua_algo_box algo_box algo_cell p8_c_box algo_math lua_algo_math p8_c_math sheet sheet_map sheet_draw sheet_move gfx_poly gfx_rspr gfx_cols grid gfx_grid gfx_grid_spr scene3 lua_scene3 lua_cols lua_grid p8_c_grid text_box fx_timer p8_gfx p8_draw p8_math p8_nil p8_repair p8_sys p8_sprite p8_text p8_shapes p8_ext p8_c gfx_list lua_gfx_list lua_fx fx_screen fx_particles fx_popup fx_trans fx_ease inflate wasm_check; do $CC -std=c11 $warn -Icore $LUA_FLAGS "$@" -c core/$f.c -o "$dir/$f.o"; done
    $CC -std=c11 $warn -Icore $W3_FLAGS "$@" -c core/run_wasm.c -o "$dir/run_wasm.o"
    echo "$dir/run.o $dir/run_lua.o $dir/lua_p8.o $dir/lua_cost.o $dir/lua_blob.o $dir/lua_array.o $dir/lua_sheet.o $dir/lua_algo.o $dir/lua_algo_grid.o $dir/lua_algo_ser.o $dir/lua_algo_bulk.o $dir/lua_algo_geom.o $dir/algo_geom.o $dir/p8_c_geom.o $dir/lua_algo_xform.o $dir/algo_xform.o $dir/p8_c_xform.o $dir/algo_life.o $dir/algo_noise.o $dir/algo_grid.o $dir/algo_ray.o $dir/algo_hit.o $dir/algo_bulk.o $dir/algo_sort.o $dir/lua_algo_sort.o $dir/p8_c_sort.o $dir/lua_algo_box.o $dir/algo_box.o $dir/algo_cell.o $dir/p8_c_box.o $dir/algo_math.o $dir/lua_algo_math.o $dir/p8_c_math.o $dir/sheet.o $dir/sheet_map.o $dir/sheet_draw.o $dir/sheet_move.o $dir/gfx_poly.o $dir/gfx_rspr.o $dir/gfx_cols.o $dir/grid.o $dir/gfx_grid.o $dir/gfx_grid_spr.o $dir/scene3.o $dir/lua_scene3.o $dir/lua_cols.o $dir/lua_grid.o $dir/p8_c_grid.o $dir/text_box.o $dir/fx_timer.o $dir/p8_gfx.o $dir/p8_draw.o $dir/p8_math.o $dir/p8_nil.o $dir/p8_repair.o $dir/p8_sys.o $dir/p8_sprite.o $dir/p8_text.o $dir/p8_shapes.o $dir/p8_ext.o $dir/p8_c.o $dir/gfx_list.o $dir/lua_gfx_list.o $dir/lua_fx.o $dir/fx_screen.o $dir/fx_particles.o $dir/fx_popup.o $dir/fx_trans.o $dir/fx_ease.o $dir/wasm_check.o $dir/inflate.o $dir/run_wasm.o"
}

# Objects built without tail calls for tests/test_wasm_stack.c, so wasm3 uses a native stack frame per operation, as on Xtensa.
nosib_objs() { echo "$(third_party_objs build/obj-nosib -O2 -fno-optimize-sibling-calls) $(run_objs build/obj-nosib '-O2 -Wall -Wextra' -O2 -fno-optimize-sibling-calls)"; }

# Cartridge launcher and loader. The host must define the tc_host_store_* hooks (core/store.h).
launch_objs() {
    dir=$1; warn=$2; shift 2
    mkdir -p "$dir"
    for f in arena aot hib hib_lz hib_df launch expand store cart cover crc32 shell modem_dsp modem_chirp modem_seg modem_rx modem_fec modem_pkt modem_rlnc; do
        $CC -std=c11 $warn -Icore $LUA_FLAGS "$@" -c core/$f.c -o "$dir/$f.o"
        printf '%s ' "$dir/$f.o"
    done
}
