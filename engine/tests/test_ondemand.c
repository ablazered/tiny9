/* Test of the engine's drawing tables, leased (TC_ARENA_HOST) or static. run.sh builds both variants and compares their outputs. */
#include <stdlib.h>
#include "arena.h"
#include "algo.h"
#include "cols_scene.h"
#include "wolf_scene.h"
#include "fx.h"
#include "p8_c.h"
#include "grid_int.h"
#include "run.h"

uint32_t tc_wasm_memory_bytes(void) { return 0; }

int test_failures;
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

#ifdef TC_ARENA_HOST
static void *held[16]; static size_t held_len[16]; static int held_n, lease_calls;
void *tc_host_lease(tc_lease_kind k, size_t bytes) {
    (void)k;
    lease_calls++;
    held[held_n] = aligned_alloc(16, (bytes + 15) & ~(size_t)15);
    memset(held[held_n], 0, bytes);
    held_len[held_n] = bytes;
    return held[held_n++];
}
int tc_host_lease_apart(const void *p) { (void)p; return 0; }
void tc_host_unlease(void *p, size_t bytes) { CHECK(held_n > 0 && p == held[held_n - 1] && bytes == held_len[held_n - 1]); free(held[--held_n]); }
static uint8_t *given;
void *tc_host_arena(size_t need) { free(given); given = aligned_alloc(16, (need + 15) & ~(size_t)15); memset(given, 0, need); return given; }
#endif

const uint32_t p8_btn_bit[10];
int p8_ink(int c) { return c; }
void p8_tc_color(int c) { tc_color(c); }
void p8_solid(void) { tc_color(1); tc_dither(16); }
void p8_dither(void) {}
void p8_set_pen(int c) { (void)c; }
void tc_api_blit(const uint8_t *bits, int w, int h, int x, int y, int flags) { (void)bits; (void)w; (void)h; (void)x; (void)y; (void)flags; }

static uint32_t fnv(uint32_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u; return h; }
static uint32_t picture(void) { uint32_t h = 2166136261u; for (int y = 0; y < tc_height(); y++) for (int x = 0; x < tc_width(); x++) { uint8_t p = (uint8_t)tc_pget(x, y); h = fnv(h, &p, 1); } return h; }

static uint8_t p_h[128 * 64], p_m[128 * 64];
static int planet_draw(const char **why) {
    uint32_t s = 7;
    for (int i = 0; i < 128 * 64; i++) { s = s * 1664525u + 1013904223u; p_m[i] = (uint8_t)(1 + (s >> 24) % 3); p_h[i] = (uint8_t)(100 + (s >> 16) % 50); }
    float v[CAM_FIELDS];
    pose p = {128.0f, 128.0f, 50.0f, 3000.0f, 0.0f, 58.0f, 60000.0f};
    cam_set(v, &p);
    v[CAM_T0] = 20.0f; v[CAM_STEP] = 1.0f; v[CAM_REL] = 0.02f; v[CAM_YSTEP] = 1.0f; v[CAM_SUN_E] = 0.2f; v[CAM_SUN_N] = 0.3f; v[CAM_SUN_U] = 0.93f;
    v[CAM_LAT] = 0.3f; v[CAM_LON] = 0.5f; v[CAM_AZ] = 0.4f; v[CAM_BLOCK] = 2.0f; v[CAM_HSCALE] = 3.0f; v[CAM_GW] = 128; v[CAM_GH] = 64; v[CAM_FLAGS] = (float)COL_REFINE;
    tc_cam c;
    tc_planet_in in = {{p_h, sizeof p_h}, {p_m, sizeof p_m}, PATS};
    clear_screen();
    return cam_parse(v, &c) ? -1 : tc_planet(&in, &c, why);
}
static int terrain_draw(const char **why) {
    for (int i = 0; i < GN * GN; i++) { g_h[i] = 30.0f * sinf((float)(i % GN) * 0.07f) * cosf((float)(i / GN) * 0.05f); g_mat[i] = (uint8_t)(1 + (i / 5) % 3); }
    float v[CAM_FIELDS];
    pose p = {128.0f, 20.0f, 25.0f, 60.0f, 0.0f, 12.0f, 600000.0f};
    tc_cam c;
    tc_terrain_in in = {{(const uint8_t *)g_h, sizeof g_h}, {g_mat, sizeof g_mat}, PATS, {NULL, 0}, GN, 0};
    cam_set(v, &p);
    clear_screen();
    return cam_parse(v, &c) ? -1 : tc_terrain(&in, &c, why);
}
static uint32_t noise_hash(int *refused) {
    uint32_t h = 2166136261u;
    tc_noise_reset(); tc_noise_seed(4242); tc_noise_detail(4, 0);
    for (int i = 0; i < 400; i++) {
        uint32_t n = 0;
        if (tc_noise_q16((int64_t)i * 3011, (int64_t)i * 977, (int64_t)i * 131, &n)) { *refused = 1; return 0; }
        h = fnv(h, &n, 4);
    }
    return h;
}
static int popup_draw(void) {
    clear_screen();
    if (tc_fx_popup("+100", 60, 100, 30, 2)) return -1;
    if (tc_fx_popup("HIT!", 200, 120, 30, 1)) return -1;
    tc_fx_particles();
    return 0;
}
static int textbox_draw(int *lines, int *height) {
    static const char text[] = "The quick brown fox jumps over the lazy dog and keeps running to the end of the line";
    clear_screen();
    *lines = p8_c_textbox((const uint8_t *)text, (int)sizeof text - 1, 10, 10, 120, 0);
    *height = p8_c_textbox_size((const uint8_t *)text, (int)sizeof text - 1, 120);
    return *lines < 0 || *height < 0 ? -1 : 0;
}
static wolf w;
static int grid_draw(const char **why, int panels) {
    float v[CAM_FIELDS];
    tc_cam c;
    tc_bytes raw = {(const uint8_t *)v, sizeof v};
    tc_grid g = wolf_grid(&w, panels);
    wolf_cam(v, 11.3f, 12.4f, 101.0f, 1, 0);
    clear_screen();
    return tc_cam_parse(&raw, &c, why) ? -1 : tc_gridview(&g, &c, why);
}
static uint32_t ray_hash(const char **why, int *refused) {
    tc_grid g = wolf_grid(&w, 1);
    uint32_t h = 2166136261u;
    if (tc_grid_ray_panels(&g, why)) { *refused = 1; return 0; }
    for (int i = 0; i < 64; i++) {
        float o[GRID_OUT_FIELDS], a = (float)i * 0.098f;
        tc_grid_ray(&g, 11.3f, 12.4f, 0.5f, cosf(a), sinf(a), 0.0f, 1.0e4f, o);
        h = fnv(h, o, sizeof o);
    }
    return h;
}

#ifdef TC_ARENA_HOST
static const tc_lease_kind NEW_KINDS[] = {TC_LEASE_PLANET_LIT, TC_LEASE_TERRAIN_LIT, TC_LEASE_NOISE, TC_LEASE_PANELS, TC_LEASE_RAY_PANELS, TC_LEASE_POPUPS, TC_LEASE_TEXTBUF};
static int none_leased(void) { for (size_t i = 0; i < sizeof NEW_KINDS / sizeof *NEW_KINDS; i++) if (tc_arena_leased(NEW_KINDS[i])) return 0; return tc_arena_leased_bytes() == 0 && held_n == 0; }
static void room_for(size_t extra) { tc_lua_mem_cap = (uint32_t)(tc_arena_leased_bytes() + extra); }

static void check_leases(const tc_board *b) {
    const char *why = "";
    const uint32_t cap = tc_lua_mem_cap;
    int refused = 0;
    CHECK(none_leased());
    room_for(tc_lease_size(TC_LEASE_TERRAIN_LIT, b) - 16);
    CHECK_EQ(terrain_draw(&why), -1);
    CHECK(strstr(why, "terrain: not enough memory") && none_leased());
    room_for(tc_lease_size(TC_LEASE_TERRAIN_LIT, b));
    CHECK_EQ(terrain_draw(&why), 0);
    CHECK_EQ(tc_arena_leased_bytes(), tc_lease_size(TC_LEASE_TERRAIN_LIT, b));
    tc_arena_release();
    CHECK(none_leased());

    room_for(tc_lease_size(TC_LEASE_PLANET, b) + tc_lease_size(TC_LEASE_PLANET_LIT, b) - 16);
    CHECK_EQ(planet_draw(&why), -1);
    CHECK(strstr(why, "planet: not enough memory") && tc_arena_leased(TC_LEASE_PLANET_LIT) == NULL);
    room_for(tc_lease_size(TC_LEASE_PLANET_LIT, b));
    CHECK_EQ(planet_draw(&why), 0);
    CHECK_EQ(tc_arena_leased_bytes(), tc_lease_size(TC_LEASE_PLANET, b) + tc_lease_size(TC_LEASE_PLANET_LIT, b));
    tc_arena_release();
    CHECK(none_leased());

    room_for(TC_NOISE_BYTES - 16);
    (void)noise_hash(&refused);
    CHECK(refused && none_leased());
    refused = 0;
    room_for(TC_NOISE_BYTES);
    (void)noise_hash(&refused);
    CHECK(!refused && tc_arena_leased_bytes() == TC_NOISE_BYTES);
    tc_arena_release();
    CHECK(none_leased());

    room_for(TC_POPUPS_BYTES - 16);
    CHECK_EQ(popup_draw(), -1);
    CHECK(none_leased() && tc_fx_popup_count() == 0);
    room_for(TC_POPUPS_BYTES);
    CHECK_EQ(popup_draw(), 0);
    CHECK(tc_arena_leased_bytes() == TC_POPUPS_BYTES && tc_fx_popup_count() == 2);
    tc_arena_release();
    CHECK(none_leased() && tc_fx_popup_count() == 0);

    int lines, height;
    room_for(TC_TEXTBUF_BYTES - 16);
    CHECK_EQ(textbox_draw(&lines, &height), -1);
    CHECK(lines == -1 && height == -1 && none_leased());
    room_for(TC_TEXTBUF_BYTES);
    CHECK_EQ(textbox_draw(&lines, &height), 0);
    CHECK(lines > 1 && tc_arena_leased_bytes() == TC_TEXTBUF_BYTES);
    tc_arena_release();
    CHECK(none_leased());

    tc_lua_mem_cap = cap;
    CHECK_EQ(grid_draw(&why, 0), 0);
    CHECK(tc_arena_leased(TC_LEASE_PANELS) == NULL && tc_arena_leased(TC_LEASE_RAY_PANELS) == NULL);
    room_for(TC_PANELS_BYTES - 16);
    CHECK_EQ(grid_draw(&why, 1), -1);
    CHECK(strstr(why, "gridview: not enough memory") && tc_arena_leased(TC_LEASE_PANELS) == NULL);
    (void)ray_hash(&why, &refused);
    CHECK(refused && strstr(why, "grid_ray: not enough memory") && tc_arena_leased(TC_LEASE_RAY_PANELS) == NULL);
    room_for(TC_PANELS_BYTES);
    CHECK_EQ(grid_draw(&why, 1), 0);
    CHECK(tc_arena_leased(TC_LEASE_PANELS) != NULL);
    tc_arena_release();
    CHECK(none_leased());
    tc_lua_mem_cap = cap;
    printf("test_ondemand: leases on %s (popups %d B, text buffer %d B): planet %zu + %zu B, terrain %zu B, noise %d B, panels %d B + %d B\n", b->id, TC_POPUPS_BYTES, TC_TEXTBUF_BYTES, tc_lease_size(TC_LEASE_PLANET, b), tc_lease_size(TC_LEASE_PLANET_LIT, b),
           tc_lease_size(TC_LEASE_TERRAIN_LIT, b), TC_NOISE_BYTES, TC_PANELS_BYTES, TC_PANELS_BYTES);
}
#endif

int main(void) {
    const tc_board *big = tc_catalog_find("esp32s3-ls027b7dh01-400x240");
    CHECK_EQ(tc_board_set(big), 0);
    wolf_level(&w);
#ifdef TC_ARENA_HOST
    CHECK(none_leased() && lease_calls == 0);
#endif
    const char *why = "";
    int refused = 0;
    uint32_t pic[6], noise;
    int lines, height;
    CHECK_EQ(planet_draw(&why), 0); pic[0] = picture();
    CHECK_EQ(terrain_draw(&why), 0); pic[1] = picture();
    CHECK_EQ(grid_draw(&why, 1), 0); pic[2] = picture();
    CHECK(tc_gm_grid() != NULL);
    pic[3] = ray_hash(&why, &refused);
    CHECK_EQ(popup_draw(), 0); pic[4] = picture();
    CHECK_EQ(textbox_draw(&lines, &height), 0); pic[5] = picture() ^ (uint32_t)(lines * 65599 + height);
    noise = noise_hash(&refused);
    CHECK(!refused);
    tc_par_set_max(1);
    CHECK_EQ(planet_draw(&why), 0); CHECK_EQ(picture(), pic[0]);
    CHECK_EQ(terrain_draw(&why), 0); CHECK_EQ(picture(), pic[1]);
    tc_par_set_max(TC_PAR_MAX);
    printf("hash planet %08x terrain %08x gridview %08x grid_ray %08x noise %08x popup %08x textbox %08x\n", pic[0], pic[1], pic[2], pic[3], noise, pic[4], pic[5]);
#ifdef TC_ARENA_HOST
    tc_arena_release();
    CHECK(none_leased());
    check_leases(big);
    CHECK_EQ(tc_board_set(tc_catalog_find("esp32c3-st7567-128x64")), 0);
    check_leases(tc_board_now());
    tc_arena_release();
    free(given);
#else
    CHECK(tc_arena_leased(TC_LEASE_PLANET_LIT) == NULL && tc_arena_leased(TC_LEASE_TERRAIN_LIT) == NULL && tc_arena_leased(TC_LEASE_NOISE) == NULL && tc_arena_leased(TC_LEASE_POPUPS) == NULL && tc_arena_leased(TC_LEASE_TEXTBUF) == NULL);
    CHECK(tc_arena_leased(TC_LEASE_PANELS) == NULL && tc_arena_leased(TC_LEASE_RAY_PANELS) == NULL);
#endif
    printf(test_failures ? "test_ondemand: %d FAILED\n" : "test_ondemand: all passed\n", test_failures);
    return test_failures != 0;
}
