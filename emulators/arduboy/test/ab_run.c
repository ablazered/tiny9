/* Headless runner for Arduboy carts (.t9). Button mask of --script FROM-TO:HEX: 1 LEFT, 2 RIGHT, 4 UP, 8 DOWN, 10 A, 20 B. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cart.h"
#include "run.h"
#include "tc.h"

uint64_t tc_host_entropy(void) { return 0x5EED; }
int tc_host_chip_load(void) { return TC_CHIP_SHOW; }
void tc_host_chip_store(int mode) { (void)mode; }
static uint8_t save_image[TC_SAVE_SIZE];
static int save_writes;
void tc_host_save_load(uint8_t *buf, int len) { memcpy(buf, save_image, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { memcpy(save_image, buf, (size_t)len); save_writes++; }

static uint8_t *slurp(const char *path, uint32_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(2);
    fclose(f);
    *len = (uint32_t)n;
    return b;
}

static uint32_t fnv(const uint8_t *p, size_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }

typedef struct { int from, to; uint32_t mask; } hold;

static int parse_script(const char *s, hold *h, int max) {
    int n = 0;
    while (*s && n < max) {
        char *e;
        h[n].from = (int)strtol(s, &e, 10);
        h[n].to = *e == '-' ? (int)strtol(e + 1, &e, 10) : h[n].from;
        if (*e != ':') { fprintf(stderr, "bad script\n"); exit(2); }
        h[n].mask = (uint32_t)strtol(e + 1, &e, 16);
        n++;
        s = *e == ',' ? e + 1 : e;
    }
    return n;
}

static int wanted(const char *list, int f) {
    for (const char *s = list; *s;) { char *e; long v = strtol(s, &e, 10); if (v == f) return 1; s = *e ? e + 1 : e; }
    return 0;
}

int main(int argc, char **argv) {
    const char *cart = 0, *script = "", *dumps = "", *out = "frame", *savefile = 0;
    int frames = 300;
    for (int a = 1; a < argc; a++) {
        const char *o = argv[a], *v = a + 1 < argc ? argv[a + 1] : "";
        if (!strcmp(o, "--frames")) { frames = atoi(v); a++; }
        else if (!strcmp(o, "--script")) { script = v; a++; }
        else if (!strcmp(o, "--dump")) { dumps = v; a++; }
        else if (!strcmp(o, "--out")) { out = v; a++; }
        else if (!strcmp(o, "--save")) { savefile = v; a++; }
        else if (o[0] != '-' && !cart) cart = o;
        else { fprintf(stderr, "unknown option %s\n", o); return 2; }
    }
    if (!cart) { fprintf(stderr, "usage: ab_run CART [options]\n"); return 2; }
    memset(save_image, 0, sizeof save_image);
    if (savefile) { FILE *f = fopen(savefile, "rb"); if (f) { if (fread(save_image, 1, sizeof save_image, f)) {} fclose(f); } }
    uint32_t len;
    uint8_t *buf = slurp(cart, &len);
    tc_cart_info ci;
    int e = tc_cart_parse(buf, len, &ci);
    static uint8_t body[256 * 1024];
    if (!e) e = ci.raw_len > sizeof body ? TC_CART_NO_ROOM : tc_cart_body(&ci, body, sizeof body);
    if (e || ci.type != TC_CART_WASM) { fprintf(stderr, "cart: %s\n", e ? tc_cart_err_name(e) : "not a WASM cart"); return 2; }
    hold h[64];
    int nh = parse_script(script, h, 64);
    if (tc_run_wasm(body, ci.raw_len) != 0) { printf("load failed: %s\n", tc_run_error() ? tc_run_error() : "?"); return 1; }
    uint32_t seen[4096], nseen = 0, worst = 0, last_hash = 0;
    tc_chip_cost worst_cost = { 0 };
    uint64_t total = 0;
    long ink = 0;
    for (int f = 0; f < frames; f++) {
        uint32_t m = 0;
        for (int i = 0; i < nh; i++) if (f >= h[i].from && f <= h[i].to) m |= h[i].mask;
        tc_set_buttons(m);
        tc_advance((uint32_t)((uint64_t)f * 50 / 3 + 1000));
        tc_chip_cost c = tc_chip_frame_cost();
        total += c.total_us;
        if (c.total_us > worst) { worst = c.total_us; worst_cost = c; }
        uint32_t hs = last_hash = fnv(tc_screen(), (size_t)tc_phys_bytes());
        int known = 0;
        for (uint32_t i = 0; i < nseen; i++) known |= seen[i] == hs;
        if (!known && nseen < 4096) seen[nseen++] = hs;
        if (wanted(dumps, f)) {
            char name[512];
            snprintf(name, sizeof name, "%s-%d.bin", out, f);
            FILE *d = fopen(name, "wb");
            if (!d) { fprintf(stderr, "cannot write %s\n", name); return 2; }
            fwrite(tc_screen(), 1, (size_t)tc_phys_bytes(), d);
            fclose(d);
        }
        if (tc_run_error()) break;
    }
    for (int i = 0; i < tc_phys_bytes(); i++) for (int b = 0; b < 8; b++) ink += tc_screen()[i] >> b & 1;
    tc_save_flush();
    if (savefile) { FILE *f = fopen(savefile, "wb"); if (f) { fwrite(save_image, 1, sizeof save_image, f); fclose(f); } }
    printf("frames=%u error=%s distinct_screens=%u ink=%ld final=%08x worst_us=%u (wasm %u pixels %u present %u audio %u) mean_us=%u save_writes=%d\n",
           tc_frame(), tc_run_error() ? tc_run_error() : "none", nseen, ink, last_hash, worst, worst_cost.wasm_us + worst_cost.hostcall_us, worst_cost.pixel_us,
           worst_cost.present_us, worst_cost.audio_us, (unsigned)(total / (uint64_t)(frames ? frames : 1)), save_writes);
    return tc_run_error() ? 1 : 0;
}
