#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../main/uvol.h"

enum { SECTOR = 4096, NSECT = 24, SIZE = SECTOR * NSECT };
static uint8_t mem[SIZE];
static long budget = -1;                 /* Bytes to program or sectors to erase before the power fails. -1 means no limit. */
static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int f_read(void *c, uint32_t off, void *d, size_t n) { (void)c; if (off + n > SIZE) return -1; memcpy(d, mem + off, n); return 0; }
static int f_erase(void *c, uint32_t off, size_t n) {
    (void)c;
    for (uint32_t s = off; s < off + n; s += SECTOR) {
        if (budget == 0) { memset(mem + s, 0xA5, SECTOR); return -1; }
        if (budget > 0) budget--;
        memset(mem + s, 0xFF, SECTOR);
    }
    return 0;
}
static int f_write(void *c, uint32_t off, const void *src, size_t n) {
    (void)c;
    for (size_t i = 0; i < n; i++) {
        if (budget == 0) return -1;
        if (budget > 0) budget--;
        mem[off + i] &= ((const uint8_t *)src)[i];
    }
    return 0;
}
static const t9_flash FL = { f_read, f_erase, f_write, NULL, SIZE, SECTOR };
static t9_uvol vol;

static void data(uint8_t *b, uint32_t len, int tag) { for (uint32_t i = 0; i < len; i++) b[i] = (uint8_t)(tag * 31 + i * 7 + (i >> 8)); }
static int put(t9_uvol *v, const char *name, uint32_t len, int tag) {
    static uint8_t b[SIZE];
    data(b, len, tag);
    t9_uvol_writer w;
    int r = t9_uvol_begin(v, &w, name, len, NULL);
    if (r) return r;
    for (uint32_t o = 0; o < len; o += 1000) if (t9_uvol_write(&w, b + o, len - o < 1000 ? len - o : 1000)) return -3;
    return t9_uvol_commit(&w) ? -4 : 0;
}
static int holds(const t9_uvol *v, const char *name, uint32_t len, int tag) {
    static uint8_t got[SIZE], want[SIZE];
    const int i = t9_uvol_find(v, name);
    if (i < 0 || v->f[i].len != len || t9_uvol_read(v, &v->f[i], 0, got, len) != (int32_t)len) return 0;
    data(want, len, tag);
    return !memcmp(got, want, len);
}

static void test_basics(void) {
    memset(mem, 0xFF, sizeof mem);
    CHECK(t9_uvol_open(&vol, &FL) == 0 && vol.n == 0);
    CHECK(put(&vol, "a.t9", 5000, 1) == 0 && put(&vol, "b.gb", 100, 2) == 0 && put(&vol, "c.t9", 3 * SECTOR, 3) == 0);
    CHECK(vol.f[0].sector == 0 && vol.f[0].sectors == 2 && vol.f[1].sector == 2 && vol.f[2].sector == 3 && vol.f[2].sectors == 4);
    CHECK(t9_uvol_open(&vol, &FL) == 0 && vol.n == 3 && holds(&vol, "a.t9", 5000, 1) && holds(&vol, "b.gb", 100, 2) && holds(&vol, "c.t9", 3 * SECTOR, 3));
    uint8_t b[16];
    CHECK(t9_uvol_read(&vol, &vol.f[0], 4990, b, 10) == 10 && t9_uvol_read(&vol, &vol.f[0], 4991, b, 10) == -1);
    CHECK(t9_uvol_delete(&vol, "b.gb") == 0 && t9_uvol_delete(&vol, "b.gb") == -1 && t9_uvol_find(&vol, "b.gb") < 0);
    CHECK(put(&vol, "d", 10, 4) == 0 && vol.f[vol.n - 1].sector == 2);
    CHECK(put(&vol, "e", SECTOR, 5) == 0 && vol.f[vol.n - 1].sector == 7);
    CHECK(put(&vol, "a.t9", 100, 6) == 0 && holds(&vol, "a.t9", 100, 6) && vol.f[vol.n - 1].sector == 9);
    CHECK(t9_uvol_open(&vol, &FL) == 0 && vol.n == 4 && holds(&vol, "a.t9", 100, 6) && holds(&vol, "d", 10, 4) && holds(&vol, "e", SECTOR, 5) && holds(&vol, "c.t9", 3 * SECTOR, 3));
    CHECK(put(&vol, "f", 2 * SECTOR - 200, 7) == 0 && vol.f[vol.n - 1].sector == 0);
    uint32_t total, freeb, largest, need = 0;
    t9_uvol_space(&vol, &total, &freeb, &largest);
    CHECK(total == SIZE && freeb == (uint32_t)(NSECT - 10) * SECTOR && largest == (uint32_t)(NSECT - 10) * SECTOR - UVOL_HDR);
    t9_uvol_writer w;
    CHECK(t9_uvol_begin(&vol, &w, "big", (NSECT - 10) * SECTOR, &need) == -1 && need == (uint32_t)(NSECT - 9) * SECTOR && t9_uvol_find(&vol, "big") < 0);
    CHECK(put(&vol, "full", largest, 8) == 0 && holds(&vol, "full", largest, 8));
    t9_uvol_space(&vol, &total, &freeb, &largest);
    CHECK(freeb == 0 && largest == 0 && t9_uvol_begin(&vol, &w, "x", 0, &need) == -1 && need == SECTOR);
    CHECK(t9_uvol_delete(&vol, "full") == 0 && t9_uvol_begin(&vol, &w, "w", 10, NULL) == 0);
    CHECK(t9_uvol_write(&w, "0123456", 7) == 0 && t9_uvol_writer_read(&w, 2, b, 5) == 5 && !memcmp(b, "23456", 5) && t9_uvol_writer_read(&w, 2, b, 6) == -1);
    CHECK(t9_uvol_write(&w, "0123", 4) == -1 && t9_uvol_commit(&w) == -1);
    t9_uvol_abort(&w);
    CHECK(t9_uvol_open(&vol, &FL) == 0 && t9_uvol_find(&vol, "w") < 0 && vol.n == 5);
    CHECK(t9_uvol_begin(&vol, &w, "", 1, NULL) == -2 && t9_uvol_begin(&vol, &w, "0123456789012345678901234567890123456789012345678901234567890123", 1, NULL) == -2);
    memset(mem, 0xFF, sizeof mem); memset(mem + 5 * SECTOR, 0x00, 300);
    CHECK(t9_uvol_open(&vol, &FL) == 0 && vol.n == 0);
    for (int i = 0; i < 6; i++) { char n[8]; snprintf(n, sizeof n, "g%d", i); CHECK(put(&vol, n, 100, i) == 0); }
    CHECK(t9_uvol_open(&vol, &FL) == 0 && vol.n == 6 && holds(&vol, "g5", 100, 5));
}

static void test_power_cut(void) {
    const char *names[] = { "y", "z" };
    for (int k = 0; k < 2; k++) {
        long done = 0;
        for (long cut = 0;; cut++) {
            memset(mem, 0xFF, sizeof mem);
            budget = -1;
            CHECK(t9_uvol_open(&vol, &FL) == 0 && put(&vol, "x", 6000, 1) == 0 && put(&vol, "y", 900, 2) == 0 && t9_uvol_delete(&vol, "x") == 0);
            budget = cut;
            const int r = put(&vol, names[k], 5000, 3);
            budget = -1;
            t9_uvol v2;
            CHECK(t9_uvol_open(&v2, &FL) == 0);
            const int old_y = holds(&v2, "y", 900, 2), new_file = holds(&v2, names[k], 5000, 3);
            if (k == 0) CHECK(old_y != new_file && v2.n == 1);
            else CHECK(old_y && (v2.n == 1 || (new_file && v2.n == 2)));
            if (r == 0) CHECK(new_file);
            CHECK(t9_uvol_find(&v2, "x") < 0);
            CHECK(put(&v2, "after", 7000, 4) == 0 && t9_uvol_open(&v2, &FL) == 0 && holds(&v2, "after", 7000, 4));
            if (r == 0) { if (++done > 2) break; }
        }
    }
}

static void test_python_image(const char *path) {
    FILE *f = fopen(path, "rb");
    CHECK(f && fread(mem, 1, SIZE, f) == SIZE);
    if (f) fclose(f);
    CHECK(t9_uvol_open(&vol, &FL) == 0 && vol.n == 3 && !strcmp(vol.f[0].name, ".image") && vol.f[1].sector == 1 && vol.f[2].sector == 3);
    const int i = t9_uvol_find(&vol, "a.t9");
    uint8_t b[5000];
    CHECK(i >= 0 && vol.f[i].len == 5000 && t9_uvol_read(&vol, &vol.f[i], 0, b, 5000) == 5000);
    int ok = 1;
    for (int k = 0; k < 5000; k++) ok &= b[k] == (uint8_t)(k * 7);
    CHECK(ok);
    CHECK(put(&vol, "c", 10, 1) == 0 && vol.f[vol.n - 1].sector == 4);
}

int main(int argc, char **argv) {
    if (argc > 1) { test_python_image(argv[1]); printf(fails ? "test_uvol image: %d FAILED\n" : "test_uvol image: all passed\n", fails); return fails != 0; }
    test_basics();
    test_power_cut();
    printf(fails ? "test_uvol: %d FAILED\n" : "test_uvol: all passed\n", fails);
    return fails != 0;
}
