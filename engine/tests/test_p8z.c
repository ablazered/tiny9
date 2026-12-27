/* Tests core/p8_lua.inc, the deflated chunks and bytecode of the Lua prelude. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cart.h"
#include "p8_lua.inc"

static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static char *slurp(const char *name, size_t *n) {
    char path[64];
    snprintf(path, sizeof path, "core/%s.lua", name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); exit(2); }
    char *b = malloc(1 << 16);
    *n = fread(b, 1, 1 << 16, f);
    fclose(f);
    return b;
}

static char *unz(const uint8_t *z, size_t *n) {
    char *out = malloc(1 << 16);
    *n = 0;
    for (;; ) {
        uint32_t stored = z[0] | (uint32_t)z[1] << 8, raw = z[2] | (uint32_t)z[3] << 8;
        if (!stored) break;
        tc_inflate_res r;
        CHECK(raw <= P8_Z_CHUNK);
        CHECK(tc_inflate_dict(z + 4, stored, (uint8_t *)out + *n, raw, tc_dict_v1, tc_dict_v1_len, &r) == 0);
        CHECK(r.out_len == raw && r.in_used == stored);
        *n += raw;
        z += 4 + stored;
    }
    return out;
}

int main(void) {
    size_t sn, tn;
    char *src = slurp("p8", &sn), *txt = unz(p8_prelude_z, &tn);
    CHECK(tn == sn && memcmp(txt, src, sn) == 0);
    static const char *const names[] = {"sound", "system", "compat", "fx"};
    CHECK(sizeof p8_parts / sizeof p8_parts[0] == 4);
    for (unsigned i = 0; i < 4; i++) CHECK(strcmp(p8_parts[i].name, names[i]) == 0 && p8_parts[i].len > 1000 && memcmp(p8_parts[i].code, "\x1bLua", 4) == 0);
    free(src); free(txt);
    if (fails) return 1;
    puts("test_p8z: all passed");
    return 0;
}
