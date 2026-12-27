#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sega.h"

extern uint32_t sg_unknown, sg_unknown_at, sg_stuck;

static void put(int c) { putchar(c == 13 ? 10 : c); }
static int raw;
static uint32_t hash(void) { uint32_t h = 2166136261u; for (int y = 0; y < vdp_height(); y++) for (int x = 0; x < SG_W; x++) h = (h ^ (uint32_t)sg_tone(x, y)) * 16777619u; return h; }
static void pgm(const char *prefix, int frame) {
    char name[420];
    snprintf(name, sizeof name, frame < 0 ? "%s.pgm" : "%s-%d.pgm", prefix, frame);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    const int gg = sg_machine() == SG_GG, x0 = gg ? 48 : 0, y0 = gg ? 24 : 0, w = gg ? 160 : SG_W, h = gg ? 144 : vdp_height();
    fprintf(f, "P5\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const int v = sg_tone(x0 + x, y0 + y); fputc(raw ? v : (v & 127) * 2, f); }
    fclose(f);
}
static int button(const char *s) {
    static const char *N[] = { "up", "down", "left", "right", "1", "2", "pause" };
    for (int i = 0; i < 7; i++) if (!strcmp(s, N[i])) return 1 << i;
    fprintf(stderr, "unknown button %s\n", s); exit(2);
}
static uint32_t crc(const uint8_t *p, uint32_t n) { uint32_t c = ~0u; for (uint32_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } return ~c; }
static double ms(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
static int random_pad(int k, int still, uint32_t *seed) {
    static int held;
    if (k % 12 == 0) { *seed = *seed * 1103515245u + 12345u; const uint32_t r = *seed >> 16; held = (r & 3 ? 1 << (r >> 2 & 3) : 0) | (r & 0x30 ? 0 : SG_B1) | (r & 0xC0 ? 0 : SG_B2); }
    if ((k < 2400 && k % 240 < 6) || still % 120 > 113) return SG_PAUSE;
    if (k < 2400 && k % 240 >= 120 && k % 240 < 126) return SG_B1;
    return held;
}
static int sweep(const uint8_t *rom, uint32_t n, int kind, int pal, const char *prefix, int frames, int every, int rnd, uint32_t seed) {
    if (sg_load(rom, n, kind, pal)) { printf("{\"crc\":\"%08x\",\"loaded\":false,\"error\":\"%s\"}\n", crc(rom, n), sg_error()); return 1; }
    uint32_t seen[256], last = 0; int distinct = 0, audible = 0, stuck = -1, still = 0, longest = 0;
    double sum = 0, worst = 0;
    for (int k = 0; k < frames; k++) {
        const double t = ms();
        sg_frame(rnd ? random_pad(k, still, &seed) : 0, 1);
        const double d = ms() - t;
        sum += d; if (d > worst) worst = d;
        const int16_t *s; const int sn = sg_sound(&s);
        for (int i = 0; i < sn; i++) if (s[i] > 300 || s[i] < -300) { audible++; break; }
        const uint32_t h = hash();
        still = h == last ? still + 1 : 0; last = h; if (still > longest) longest = still;
        int known = distinct == 256; for (int i = 0; i < distinct; i++) known |= seen[i] == h;
        if (!known) seen[distinct++] = h;
        if (sg_stuck >= 120 && stuck < 0) stuck = k;
        if (k % every == every - 1) { char p[400]; snprintf(p, sizeof p, "%s-%05d", prefix, k); pgm(p, -1); }
    }
    printf("{\"crc\":\"%08x\",\"loaded\":true,\"machine\":\"%s\",\"size\":%u,\"frames\":%d,\"pictures\":%d,\"still_max\":%d,\"audible\":%d,\"stuck_at\":%d,\"unknown_ops\":%u,\"unknown_at\":\"%04X\",\"ms_avg\":%.3f,\"ms_max\":%.3f,\"battery\":%s}\n",
        crc(rom, n), kind == SG_GG ? "gg" : kind == SG_1000 ? "sg" : "sms", n, frames, distinct, longest, audible, stuck, sg_unknown, sg_unknown_at, sum / frames, worst, (sg_sram(&n), n) ? "true" : "false");
    return 0;
}
int main(int argc, char **argv) {
    const char *path = 0, *prefix = "sega", *wav = 0;
    const char *sweep_to = 0; int every = 300, rnd = 0; uint32_t seed = 1;
    int frames = 600, dump[64], nd = 0, kind = -1, pal = 0, np = 0, audible = 0;
    struct { int at, len, mask; } press[256];
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--machine") && i + 1 < argc) { i++; kind = !strcmp(argv[i], "gg") ? SG_GG : !strcmp(argv[i], "sg") ? SG_1000 : SG_SMS; }
        else if (!strcmp(argv[i], "--sweep") && i + 1 < argc) sweep_to = argv[++i];
        else if (!strcmp(argv[i], "--every") && i + 1 < argc) every = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--random") && i + 1 < argc) { rnd = 1; seed = (uint32_t)atoi(argv[++i]); }
        else if (!strcmp(argv[i], "--raw")) raw = 1;
        else if (!strcmp(argv[i], "--pal")) pal = 1;
        else if (!strcmp(argv[i], "--text")) sg_debug_putc = put;
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "--pgm") && i + 2 < argc) { for (char *t = strtok(argv[++i], ","); t && nd < 64; t = strtok(0, ",")) dump[nd++] = atoi(t); prefix = argv[++i]; }
        else if (!strcmp(argv[i], "--press") && i + 1 < argc) {
            for (char *t = strtok(argv[++i], ","); t && np < 256; t = strtok(0, ",")) { char b[16]; if (sscanf(t, "%d:%d:%15s", &press[np].at, &press[np].len, b) == 3) press[np++].mask = button(b); }
        } else path = argv[i];
    }
    if (!path) return 2;
    if (kind < 0) { const char *e = strrchr(path, '.'); kind = e && !strcmp(e, ".gg") ? SG_GG : e && !strcmp(e, ".sg") ? SG_1000 : SG_SMS; }
    static uint8_t rom[SG_ROM_MAX + 1024];
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return 2; }
    const uint32_t n = (uint32_t)fread(rom, 1, sizeof rom, f);
    fclose(f);
    if (sweep_to) return sweep(rom, n, kind, pal, sweep_to, frames, every, rnd, seed);
    if (sg_load(rom, n, kind, pal)) { printf("refused: %s\n", sg_error()); return 1; }
    FILE *w = wav ? fopen(wav, "wb") : 0;                 /* raw 16-bit mono, 22050 Hz */
    uint32_t seen[64]; int distinct = 0;
    for (int k = 0; k < frames; k++) {
        int pad = 0;
        for (int i = 0; i < np; i++) if (k >= press[i].at && k < press[i].at + press[i].len) pad |= press[i].mask;
        sg_frame(pad, 1);
        const int16_t *s; const int sn = sg_sound(&s);
        int loud = 0;
        for (int i = 0; i < sn; i++) loud |= s[i] > 500 || s[i] < -500;
        audible += loud;
        if (w) fwrite(s, 2, (size_t)sn, w);
        if (k % 10 == 0) { const uint32_t h = hash(); int known = 0; for (int i = 0; i < distinct; i++) known |= seen[i] == h; if (!known && distinct < 64) seen[distinct++] = h; }
        for (int i = 0; i < nd; i++) if (dump[i] == k) pgm(prefix, k);
    }
    if (w) fclose(w);
    printf("hash=%08x distinct=%d audible=%d machine=%d frames=%d\n", hash(), distinct, audible, sg_machine(), frames);
    return 0;
}
