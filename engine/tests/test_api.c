/* Checks that every function in tools/api.def gives identical results, screen and audio from Lua and from WASM. */
#include <stdlib.h>
#include <string.h>
#include "cart.h"
#include "run_host.h"
#include "arena.h"
#include "sheet.h"
#include "tc_state.h"

typedef struct { uint32_t screen, audio, save; uint8_t save_img[1024]; } outcome;

static void play(int lua, const uint8_t *prog, uint32_t len, outcome *o) {
    static int16_t pcm[2048];
    tc_set_buttons(0);
    tc_input_latch();
    tc_set_scale(1);
    tc_set_program_id(lua ? "api-lua" : "api-wasm");
    CHECK_EQ(lua ? tc_run_lua((const char *)prog, len) : tc_run_wasm(prog, len), 0);
    tc_set_buttons(TC_BTN_A | TC_BTN_LEFT);
    CHECK_EQ(tc_advance(1000), 1);
    if (tc_run_error()) printf("  %s: %s\n", lua ? "Lua" : "WASM", tc_run_error());
    CHECK(tc_run_error() == NULL);
    tc_set_buttons(TC_BTN_LEFT);
    tc_advance(1017);
    CHECK(tc_run_error() == NULL);
    tc_audio_render(pcm, 2048);
    o->screen = fnv(tc_screen(), tc_phys_bytes());
    o->audio = fnv((const uint8_t *)pcm, sizeof pcm);
    CHECK_EQ(tc_save_get(0, o->save_img, sizeof o->save_img), 0);
    o->save = fnv(o->save_img, sizeof o->save_img);
    tc_set_program_id("");
}

void test_api_parity(void) {
    uint32_t ln, wn;
    uint8_t *lua = slurp("tests/api_all.lua", &ln), *wasm = slurp("build/api_all.wasm", &wn);
    static outcome a, b;
    play(1, lua, ln, &a);
    play(0, wasm, wn, &b);
    CHECK_EQ(a.screen, b.screen);
    CHECK_EQ(a.audio, b.audio);
    CHECK_EQ(a.save, b.save);
    const int32_t *r = (const int32_t *)a.save_img;
    printf("api parity: %d recorded values, first %d %d %d, save hash %08x\n", (int)(sizeof a.save_img / 4), r[0], r[1], r[2], a.save);
    CHECK(memcmp(a.save_img, b.save_img, sizeof a.save_img) == 0);
    const int32_t *w = (const int32_t *)b.save_img;
    for (int i = 0; i < 256; i++) if (r[i] != w[i]) printf("  recorded value %d: Lua %d, WASM %d\n", i, r[i], w[i]);
    CHECK(count_ink() > 100);
    CHECK(a.audio != fnv((const uint8_t *)"\0", 1));
    free(lua);
    free(wasm);
}

void test_api_no_sheets(void) {
    static const char lua[] = "function _init() sheet(1, 512, 512, 8, 8) font_sheet(1, 32) end function _update() end function _draw() end\n";
    uint32_t wn;
    uint8_t *wasm = slurp("build/engine_prog.wasm", &wn);
    CHECK_EQ(tc_run_lua(lua, (uint32_t)strlen(lua)), 0);
    CHECK(tc_run_error() == NULL);
    CHECK_EQ(tc_font(TC_FONT_SHEET), TC_FONT_SHEET);
    CHECK(tc_arena_leased_bytes() >= 2 * 512 * 512 / 8);
    CHECK_EQ(tc_run_wasm(wasm, wn), 0);
    CHECK_EQ(tc_font(TC_FONT_SHEET), 0);
    CHECK_EQ(tc_arena_leased_bytes(), 0);
    free(wasm);
}

void test_api_engine(void) {
    static const char lua[] = "function _init() save_put(0, string.pack('<i4', engine())) end function _update() end function _draw() end\n";
    uint32_t wn;
    uint8_t *wasm = slurp("build/engine_prog.wasm", &wn);
    int32_t got[2] = {-1, -1};
    for (int i = 0; i < 2; i++) {
        tc_set_program_id(i ? "engine-wasm" : "engine-lua");
        CHECK_EQ(i ? tc_run_wasm(wasm, wn) : tc_run_lua(lua, (uint32_t)strlen(lua)), 0);
        CHECK(tc_run_error() == NULL);
        CHECK_EQ(tc_save_get(0, (uint8_t *)&got[i], 4), 0);
    }
    tc_set_program_id("");
    CHECK_EQ(got[0], TC_ENGINE_VERSION);
    CHECK_EQ(got[1], TC_ENGINE_VERSION);
    free(wasm);
}

extern int64_t test_host_time;
void test_api_emulators(void) {
    static const char lua[] = "local n = 0 function _init() R = set_fps(50) T = clock() end function _update() n = n + 1 save_put(0, string.pack('<i4i4i4', R, n, T)) end function _draw() end\n";
    uint32_t wn;
    uint8_t *wasm = slurp("build/emu_prog.wasm", &wn);
    for (int i = 0; i < 2; i++) {
        int32_t got[5] = {0};
        test_host_time = 1800000123;
        tc_set_program_id(i ? "emu-wasm" : "emu-lua");
        CHECK_EQ(i ? tc_run_wasm(wasm, wn) : tc_run_lua(lua, (uint32_t)strlen(lua)), 0);
        CHECK(tc_run_error() == NULL);
        tc_advance(1000);
        for (uint32_t t = 1; t <= 1000; t++) tc_advance(1000 + t);
        CHECK(tc_run_error() == NULL);
        CHECK_EQ(tc_fps(), 50);
        CHECK_EQ(tc_save_get(0, (uint8_t *)got, i ? 20 : 12), 0);
        CHECK_EQ(got[0], 0);
        CHECK_EQ(got[1], 51);
        CHECK_EQ(got[2], 1800000123);
        if (i) { CHECK_EQ(got[3], 1); CHECK_EQ(got[4], 1); }
        tc_advance(2000 + 20 + 100);
        if (i) {
            CHECK_EQ(tc_save_get(0, (uint8_t *)got, 20), 0);
            CHECK(got[3] >= 2 && got[4] >= 2);
        }
    }
    tc_set_program_id("");
    test_host_time = 0;
    free(wasm);
}

void test_api_names(void) {
    static const char prog[] = "function _init() local t = {} for k, v in pairs(_G) do if type(v) == 'function' and k:sub(1, 1) ~= '_' then t[#t + 1] = k end end table.sort(t) save_put(0, table.concat(t, '\\n')) end\n"
                               "function _update() end function _draw() end\n";
    static uint8_t names[TC_SAVE_SIZE + 1];
    tc_set_program_id("api-names");
    CHECK_EQ(tc_run_lua(prog, (uint32_t)strlen(prog)), 0);
    CHECK_EQ(tc_save_get(0, names, TC_SAVE_SIZE), 0);
    tc_set_program_id("");
    FILE *f = fopen("build/lua_globals.txt", "wb");
    CHECK(f != NULL);
    if (!f) return;
    fwrite(names, 1, strlen((const char *)names), f);
    fclose(f);
}
