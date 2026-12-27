/* Headless test runner, native only. Script buttons are a hex mask (bits 0-7: LEFT RIGHT UP DOWN A B START SELECT), held from the given frame on. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "chip8.h"
#include "cart.h"
#include "tc.h"

extern const tc_program chip8_program;
void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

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

static int probe(int frames) {
    uint32_t hits[16] = { 0 };
    chip8_probe = hits;
    uint32_t seed = 12345;
    for (int f = 0; f < frames; f++) {
        if (f % 6 == 0) {
            seed = seed * 1664525u + 1013904223u;
            uint16_t held = 0;
            for (int k = 0; k < 3; k++) { seed = seed * 1664525u + 1013904223u; held |= (uint16_t)(1u << (seed >> 28)); }
            chip8_set_keys(f % 12 ? held : 0);
        }
        chip8_frame();
    }
    int order[16];
    for (int k = 0; k < 16; k++) order[k] = k;
    for (int a = 0; a < 16; a++) for (int b = a + 1; b < 16; b++) if (hits[order[b]] > hits[order[a]]) { int t = order[a]; order[a] = order[b]; order[b] = t; }
    for (int k = 0; k < 16 && hits[order[k]]; k++) printf("%X:%u ", order[k], hits[order[k]]);
    printf("\n");
    return 0;
}

enum { REACH_PRESS = 40, REACH_RELEASE = 20, REACH_NSTARTS = 3 };
static const int REACH_STARTS[REACH_NSTARTS] = { 30, 200, 600 };
static chip8_m snap;
static uint8_t trace[3][128 * 64 + 1];

static void reach_trial(int key) {
    memcpy(&c8, &snap, sizeof c8);
    tc_srand(77);
    for (int f = 0; f < REACH_PRESS + REACH_RELEASE; f++) {
        chip8_set_keys(key < 16 && f < REACH_PRESS ? (uint16_t)(1u << key) : 0);
        chip8_frame();
        if (f == REACH_PRESS / 2 - 1 || f == REACH_PRESS - 1 || f == REACH_PRESS + REACH_RELEASE - 1) {
            uint8_t *t = trace[(f + 1) / 20 - 1];
            memcpy(t, c8.px, 128 * 64);
            t[128 * 64] = c8.hires;
        }
    }
}

static int reach(void) {
    int changed[16] = { 0 };
    static uint8_t base[3][128 * 64 + 1];
    for (int s = 0; s < REACH_NSTARTS; s++) {
        chip8_reset();
        tc_srand(1);
        for (int f = 0; f < REACH_STARTS[s]; f++) { chip8_set_keys(0); chip8_frame(); }
        memcpy(&snap, &c8, sizeof snap);
        reach_trial(16);
        memcpy(base, trace, sizeof base);
        for (int k = 0; k < 16; k++) {
            reach_trial(k);
            changed[k] += memcmp(base, trace, sizeof base) != 0;
        }
    }
    for (int k = 0; k < 16; k++) if (changed[k]) printf("%X:%d ", k, changed[k]);
    printf("\n");
    return 0;
}

static void dump(const char *prefix, int frame) {
    char name[512];
    snprintf(name, sizeof name, "%s-%d.bin", prefix, frame);
    FILE *f = fopen(name, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", name); exit(2); }
    fwrite(tc_screen(), 1, tc_phys_bytes(), f);
    fclose(f);
}

int main(int argc, char **argv) {
    const char *cart = 0, *rom = 0, *script = "", *dumps = "", *out = "frame";
    int platform = C8_XOCHIP, tps = 0, frames = 60, do_probe = 0, do_reach = 0, poke_addr = -1, poke_val = 0, flags = -1;
    const char *keymap = 0;
    char *colon;
    for (int a = 1; a < argc; a++) {
        const char *o = argv[a], *v = a + 1 < argc ? argv[a + 1] : "";
        if (!strcmp(o, "--cart")) { cart = v; a++; }
        else if (!strcmp(o, "--rom")) { rom = v; a++; }
        else if (!strcmp(o, "--platform")) { platform = atoi(v); a++; }
        else if (!strcmp(o, "--flags")) { flags = atoi(v); a++; }
        else if (!strcmp(o, "--tps")) { tps = atoi(v); a++; }
        else if (!strcmp(o, "--frames")) { frames = atoi(v); a++; }
        else if (!strcmp(o, "--script")) { script = v; a++; }
        else if (!strcmp(o, "--dump-at")) { dumps = v; a++; }
        else if (!strcmp(o, "--out")) { out = v; a++; }
        else if (!strcmp(o, "--poke")) { poke_addr = (int)strtol(v, &colon, 16); poke_val = (int)strtol(colon + 1, 0, 16); a++; }
        else if (!strcmp(o, "--keymap")) { keymap = v; a++; }
        else if (!strcmp(o, "--probe")) do_probe = 1;
        else if (!strcmp(o, "--reach")) do_reach = 1;
        else { fprintf(stderr, "unknown option %s\n", o); return 2; }
    }
    uint32_t len;
    if (cart) {
        uint8_t *buf = slurp(cart, &len);
        tc_cart_info ci;
        int e = tc_cart_parse(buf, len, &ci);
        if (!e) e = tc_cart_body(&ci, chip8_cart_buffer(C8_HDR + C8_ROM_MAX), C8_HDR + C8_ROM_MAX);
        if (e) { fprintf(stderr, "cart: %s\n", tc_cart_err_name(e)); return 2; }
        if (chip8_cart_start(ci.raw_len)) { fprintf(stderr, "bad chip8 header\n"); return 2; }
    } else if (rom) {
        uint8_t *buf = slurp(rom, &len);
        chip8_quirks q = chip8_defaults(platform);
        chip8_load(buf, len, &q);
    } else { fprintf(stderr, "need --cart or --rom\n"); return 2; }
    if (tps) c8.q.tps = (uint16_t)tps;
    if (flags >= 0) c8.q.flags = (uint16_t)flags;
    if (keymap) for (int k = 0; k < C8_NKEYMAP && keymap[k]; k++) c8.q.keys[k] = (uint8_t)strtol((char[]){ keymap[k], 0 }, 0, 16);
    if (poke_addr >= 0) c8.ram[poke_addr] = (uint8_t)poke_val;
    if (do_probe) return probe(frames);
    if (do_reach) return reach();

    tc_run(&chip8_program);
    uint32_t mask = 0;
    int peak = 0;
    const char *sp = script;
    for (int f = 1; f <= frames; f++) {
        while (*sp) {
            char *end;
            long at = strtol(sp, &end, 10);
            if (at > f || *end != ':') break;
            mask = (uint32_t)strtoul(end + 1, &end, 16);
            sp = *end == ',' ? end + 1 : end;
        }
        tc_set_buttons(mask);
        if (tc_advance(f == 1 ? 0 : (uint32_t)(((long)(f - 1) * 1000 + 59) / 60)) != 1) { fprintf(stderr, "frame %d: not exactly one update\n", f); return 1; }
        static int16_t pcm[368];
        tc_audio_render(pcm, 368);
        int pk = tc_audio_peak();
        if (pk > peak) peak = pk;
        for (const char *d = dumps; *d;) {
            char *end;
            long at = strtol(d, &end, 10);
            if (at == f) dump(out, f);
            d = *end == ',' ? end + 1 : end;
            if (end == d && *end) break;
        }
    }
    printf("pc=%04X i=%04X halted=%d dt=%d st=%d hires=%d peak=%d\n", c8.pc, c8.i, c8.halted, c8.dt, c8.st, c8.hires, peak);
    return 0;
}
