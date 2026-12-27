/* Tests of the NES machine (the fetched library PeakRacing/nes) on hand-made test ROMs. Usage: test_nes TESTROM_DIR */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nes_core.h"
#include "nes_prog.h"
#include "tc.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const char *dir;
static uint8_t rom[NC_ROM_MAX];
static uint32_t rom_len;
static const uint8_t none[10], press_a[5] = { 0, 0, 0, 0, 1 };

static int read_rom(const char *name) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s.nes", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("FAIL: cannot open %s\n", path); failed++; return -1; }
    rom_len = (uint32_t)fread(rom, 1, sizeof rom, f);
    fclose(f);
    return 0;
}
static int load(const char *name) { return read_rom(name) || nc_load(rom, rom_len); }
static void run(int frames, int draw) { for (int i = 0; i < frames; i++) nc_frame(0, draw); }
static void start_cart(void) {
    static uint8_t body[NP_HDR + NC_ROM_MAX];
    memset(body, 0, NP_HDR);
    body[0] = 1; body[4] = (uint8_t)rom_len; body[5] = (uint8_t)(rom_len >> 8); body[6] = (uint8_t)(rom_len >> 16);
    memcpy(body + NP_HDR, rom, rom_len);
    memcpy(np_buffer((int)(NP_HDR + rom_len)), body, NP_HDR + rom_len);
    CHECK(np_start((int)(NP_HDR + rom_len)) == 0, "the program starts: %s", np_error() ? np_error() : "-");
    CHECK(np_notes_open(), "the notices (the machine's license) are shown first");
    np_update(none, press_a);
    CHECK(!np_notes_open(), "A closes the notices");
}

static void test_boards(void) {
    char path[512], line[1024];
    snprintf(path, sizeof path, "%s/expect.txt", dir);
    FILE *f = fopen(path, "r");
    if (!f) { printf("FAIL: cannot open %s\n", path); failed++; return; }
    while (fgets(line, sizeof line, f)) {
        char name[64], *p = line;
        int n, used;
        if (sscanf(p, "%63s %d%n", name, &n, &used) != 2) continue;
        p += used;
        if (load(name)) continue;
        run(20, 1);
        CHECK(nc_ram()[0xF0] == 0x55, "%s: the test program ran to its end (mapper %d)", name, nc_mapper());
        for (int i = 0; i < n; i++) {
            int want, u2;
            sscanf(p, "%d%n", &want, &u2); p += u2;
            CHECK(nc_ram()[i] == want, "%s: result %d is 0x%02X, expected 0x%02X (mapper %d)", name, i, nc_ram()[i], want, nc_mapper());
        }
    }
    fclose(f);
}
static void test_picture(void) {
    if (load("picture")) return;
    run(5, 1);
    const uint8_t *px = nc_pixels();
    CHECK(nc_backdrop() == 0x21, "the backdrop color is palette RAM $3F00: 0x%02X", nc_backdrop());
    CHECK(px[100 * NC_W + 0] == 0x16 + 1 && px[100 * NC_W + 3] == 0x16 + 1, "pixels of color 1: color number + 1 (%d %d)", px[100 * NC_W], px[100 * NC_W + 3]);
    CHECK(px[100 * NC_W + 4] == 0 && px[100 * NC_W + 7] == 0, "pixels of the backdrop color are 0 (%d %d)", px[100 * NC_W + 4], px[100 * NC_W + 7]);
    CHECK(px[239 * NC_W + 252] == 0, "the last row is drawn");
    uint8_t keep[NC_W * NC_H];
    memcpy(keep, px, sizeof keep);
    memset((void *)px, 99, NC_W * NC_H);
    run(3, 0);
    CHECK(px[100 * NC_W] == 99 && px[0] == 99, "a frame with no picture writes no pixel");
    run(1, 1);
    CHECK(!memcmp(px, keep, sizeof keep), "the next drawn frame is the same picture");
    CHECK(nc_ram()[0xF0] == 0x55, "a frame with no picture still runs the CPU");
}
static void test_region(void) {
    if (load("mapper0")) return;
    CHECK(nc_fps() == 60, "an NTSC header runs at 60 (%d)", nc_fps());
    rom[9] |= 1;
    CHECK(nc_load(rom, rom_len) == 0 && nc_fps() == 50, "a PAL header runs at 50 (%d)", nc_fps());
    memset(rom + 8, 0, 8); rom[7] = 8; rom[12] = 1;
    CHECK(nc_load(rom, rom_len) == 0 && nc_fps() == 50, "a NES 2.0 PAL header runs at 50 (%d)", nc_fps());
    rom[12] = 0;
    CHECK(nc_load(rom, rom_len) == 0 && nc_fps() == 60, "a NES 2.0 NTSC header runs at 60 (%d)", nc_fps());
}
/* A frame is 735 samples at 44100 Hz and 367.5 samples at 22050 Hz (the ring rate). Returns the samples pushed in the last 60 of 120 frames. Sets *lowest to the lowest ring fill. */
static long run_sound(const char *rom, int per_frame_x2, int *lowest) {
    static int16_t out[4096];
    long pushed = 0, taken_x2 = 0;
    *lowest = 1 << 30;
    if (load(rom)) return -1;
    nn_sound_reset();
    while (tc_pcm_drain(out, 4096) > 0) { }
    for (int i = 0; i < 120; i++) {
        const int before = tc_pcm_free();
        if (i >= 10 && 1024 - before < *lowest) *lowest = 1024 - before;
        nc_frame(0, 1);
        if (i >= 60) pushed += before - tc_pcm_free();
        taken_x2 += per_frame_x2;
        int want = (int)(taken_x2 >> 1);
        taken_x2 &= 1;
        tc_pcm_drain(out, want);
    }
    return pushed;
}
static void test_sound(void) {
    int low;
    long at_speed = run_sound("mapper0", 735, &low);
    CHECK(at_speed >= 22049 && at_speed <= 22051, "a machine at full speed gives every sample, 22050 in 60 frames (%ld)", at_speed);
    CHECK(low > 0, "the ring is never empty at full speed (%d)", low);
    long slow = run_sound("mapper0", 1192, &low);
    CHECK(slow >= 35700 && slow <= 35800, "a machine at 37 updates a second fills the ring as it is played, 596 a frame (%ld)", slow);
    CHECK(low > 0, "the ring is never empty at 37 updates a second (%d)", low);
    static int16_t out[4096];
    int loud = 0;
    nn_sound_reset();
    while (tc_pcm_drain(out, 4096) > 0) { }
    for (int i = 0; i < 20; i++) {
        nc_frame(0, 1);
        int n = tc_pcm_drain(out, 4096);
        for (int k = 0; k < n; k++) loud |= out[k] > 1 || out[k] < -1;
    }
    CHECK(!loud, "a machine that makes no sound gives silence (no constant level)");
}
static void save_clear(void) { static const uint8_t zero[0xE100]; tc_save_put(0, zero, sizeof zero); }
static void test_save(void) {
    save_clear();
    if (read_rom("battery")) return;
    start_cart();
    for (int i = 0; i < 59; i++) np_update(none, (uint8_t[5]){ 0 });
    uint8_t head[4] = { 0 }, first = 0;
    tc_save_get(0, head, 4);
    CHECK(!memcmp(head, "\0\0\0\0", 4), "nothing is handed to the engine before the first second");
    for (int i = 0; i < 2; i++) np_update(none, (uint8_t[5]){ 0 });
    tc_save_get(0, head, 4);
    tc_save_get(0x100, &first, 1);
    CHECK(!memcmp(head, "NES1", 4) && first == 0x42, "after a second the header and the RAM are in the save area (%.4s, 0x%02X)", head, first);
    CHECK(np_loaded(), "the cart runs");
    start_cart();
    uint32_t n;
    CHECK(nc_sram(&n) && n == NC_SRAM && nc_sram(&n)[0] == 0x42, "the same cartridge gets its RAM back");
    save_clear();
    start_cart();
    CHECK(nc_sram(&n)[0] == 0, "with the save area empty the RAM starts empty");
}
static void test_refusals(void) {
    uint8_t junk[64] = "not a ROM";
    CHECK(nc_load(junk, sizeof junk) == -1 && nc_error(), "a file without the iNES header is refused");
    if (read_rom("mapper2")) return;
    CHECK(nc_load(rom, 100) == -1, "a file shorter than its header says is refused");
    rom[6] = (uint8_t)(rom[6] & 15); rom[7] = 0x10; rom[6] |= 4 << 4;
    CHECK(nc_load(rom, rom_len) == -1 && nc_error() && strstr(nc_error(), "mapper"), "a board the machine does not run is refused with a reason (%s)", nc_error() ? nc_error() : "-");
}
static const uint8_t *ranged_src;
static uint32_t ranged_len, ranged_calls, ranged_biggest;
int tc_data_read(const char *name, int off, uint8_t *dst, int len) {
    if (name[0] || !ranged_src || off < 0) return -1;
    if ((uint32_t)off >= ranged_len) return 0;
    uint32_t n = ranged_len - (uint32_t)off < (uint32_t)len ? ranged_len - (uint32_t)off : (uint32_t)len;
    ranged_calls++;
    if (n > ranged_biggest) ranged_biggest = n;
    memcpy(dst, ranged_src + off, n);
    return (int)n;
}
static uint32_t picture_hash(void) {
    const uint8_t *p = nc_pixels();
    uint32_t h = 2166136261u;
    for (int i = 0; i < NC_W * NC_H; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}
static void test_ranged_cart(void) {
    if (read_rom("picture")) return;
    static uint8_t cart[NP_HDR + NC_ROM_MAX];
    cart[0] = 1; cart[4] = (uint8_t)rom_len; cart[5] = (uint8_t)(rom_len >> 8); cart[6] = (uint8_t)(rom_len >> 16);
    memcpy(cart + NP_HDR, rom, rom_len);
    const uint32_t cart_len = NP_HDR + rom_len;
    start_cart();
    for (int i = 0; i < 30; i++) np_update(none, (uint8_t[5]){ 0 });
    uint32_t handed = picture_hash();
    ranged_src = cart; ranged_len = cart_len; ranged_calls = ranged_biggest = 0;
    int r = np_start((int)cart_len);
    CHECK(r == 0, "a ranged cart starts: %s", np_error() ? np_error() : "-");
    CHECK(ranged_calls == 1 && ranged_biggest == cart_len, "the body is read in pieces of at most 64 KB (%u reads, the largest %u bytes)", ranged_calls, ranged_biggest);
    np_update(none, press_a);
    for (int i = 0; i < 30; i++) np_update(none, (uint8_t[5]){ 0 });
    CHECK(picture_hash() == handed, "the picture of a ranged cart is the picture of a handed one");
    ranged_src = NULL;
    CHECK(np_start((int)cart_len) == -1 && np_error() && strstr(np_error(), "cannot be read"), "a body that cannot be read refuses the cart");
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    dir = argv[1];
    test_boards();
    test_picture();
    test_region();
    test_sound();
    test_save();
    test_refusals();
    test_ranged_cart();
    printf("test_nes: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
