/* Headless runner: runs a ROM and prints a hash of the last frame and the counts of distinct pictures and audible frames. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ngp.h"

extern uint32_t tlcs_count, tlcs_unknown, tlcs_unknown_at;
static uint8_t rom[NG_ROM_MAX];
static uint32_t rom_len;
int ng_rom_read(uint32_t at, uint8_t *to, int n) { if (at + (uint32_t)n > rom_len) return -1; memcpy(to, rom + at, (size_t)n); return 0; }

static uint32_t hash(void) { uint32_t h = 2166136261u; for (int i = 0; i < NG_W * NG_H; i++) h = (h ^ ng_pixels[i]) * 16777619u; return h; }
static void pgm(const char *name) {
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P5\n%d %d\n255\n", NG_W, NG_H);
    for (int i = 0; i < NG_W * NG_H; i++) fputc((ng_pixels[i] & 127) * 2, f);
    fclose(f);
}
static int button(const char *s) {
    static const char *N[] = { "up", "down", "left", "right", "a", "b", "option" };
    for (int i = 0; i < 7; i++) if (!strcmp(s, N[i])) return 1 << i;
    fprintf(stderr, "unknown button %s\n", s); exit(2);
}
static uint32_t crc(const uint8_t *p, uint32_t n) { uint32_t c = ~0u; for (uint32_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } return ~c; }
static double ms(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
static uint8_t random_pad(int k, int still, uint32_t *seed) {
    static uint8_t held;
    if (k % 12 == 0) { *seed = *seed * 1103515245u + 12345u; const uint32_t r = *seed >> 16; held = (uint8_t)((r & 3 ? 1 << (r >> 2 & 3) : 0) | (r & 0x30 ? 0 : NG_A) | (r & 0xC0 ? 0 : NG_B)); }
    if ((k < 2400 && k % 240 < 6) || still % 240 > 233) return NG_OPTION;
    if ((k < 2400 && k % 240 >= 120 && k % 240 < 126) || (still % 240 > 113 && still % 240 < 120)) return NG_A;
    return held;
}
static int load(void) { if (rom_len <= NG_CHIP) memcpy(ng_rom_buffer(), rom, rom_len); if (ng_load(0, rom_len)) return -1; while (!ng_boot()) {} return 0; }
static int sweep(const char *prefix, int frames, int every, int rnd, uint32_t seed) {
    const uint32_t c = crc(rom, rom_len);
    if (load()) { printf("{\"crc\":\"%08x\",\"loaded\":false,\"error\":\"%s\"}\n", c, ng_error()); return 1; }
    uint32_t seen[256], last = 0; int distinct = 0, audible = 0, stuck = -1, idle = 0, still = 0, longest = 0;
    double sum = 0, worst = 0;
    for (int k = 0; k < frames; k++) {
        const double t = ms();
        tlcs_count = 0;
        ng_frame(rnd ? random_pad(k, still, &seed) : 0, 1);
        const double d = ms() - t;
        sum += d; if (d > worst) worst = d;
        idle = tlcs_count < 4 ? idle + 1 : 0;           /* A count below 4 means that the processor is halted and nothing wakes it. */
        if (idle >= 120 && stuck < 0) stuck = k;
        const int16_t *s; const int sn = ng_sound(&s);
        for (int i = 0; i < sn; i++) if (s[i] > 300 || s[i] < -300) { audible++; break; }
        const uint32_t h = hash();
        still = h == last ? still + 1 : 0; last = h; if (still > longest) longest = still;
        int known = distinct == 256; for (int i = 0; i < distinct; i++) known |= seen[i] == h;
        if (!known) seen[distinct++] = h;
        if (k % every == every - 1) { char p[420]; snprintf(p, sizeof p, "%s-%05d.pgm", prefix, k); pgm(p); }
    }
    int saved = 0;
    for (unsigned i = 0; i < sizeof flash_changed; i++) saved += flash_changed[i];
    printf("{\"crc\":\"%08x\",\"loaded\":true,\"machine\":\"%s\",\"size\":%u,\"frames\":%d,\"pictures\":%d,\"still_max\":%d,\"audible\":%d,\"stuck_at\":%d,\"unknown_ops\":%u,\"unknown_at\":\"%06X\",\"ms_avg\":%.3f,\"ms_max\":%.3f,\"notes\":[\"%d sectors of the cartridge written\"]}\n",
        c, rom[0x23] ? "color" : "mono", rom_len, frames, distinct, longest, audible, stuck, tlcs_unknown, tlcs_unknown_at, sum / frames, worst, saved);
    return 0;
}
int main(int argc, char **argv) {
    const char *path = 0, *prefix = "ngp", *wav = 0, *sweep_to = 0;
    int every = 300, rnd = 0, frames = 600, dump[64], nd = 0, np = 0, audible = 0;
    uint32_t seed = 1;
    struct { int at, len, mask; } press[256];
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--sweep") && i + 1 < argc) sweep_to = argv[++i];
        else if (!strcmp(argv[i], "--every") && i + 1 < argc) every = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--random") && i + 1 < argc) { rnd = 1; seed = (uint32_t)atoi(argv[++i]); }
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "--pgm") && i + 2 < argc) { for (char *t = strtok(argv[++i], ","); t && nd < 64; t = strtok(0, ",")) dump[nd++] = atoi(t); prefix = argv[++i]; }
        else if (!strcmp(argv[i], "--press") && i + 1 < argc) {
            for (char *t = strtok(argv[++i], ","); t && np < 256; t = strtok(0, ",")) { char b[16]; if (sscanf(t, "%d:%d:%15s", &press[np].at, &press[np].len, b) == 3) press[np++].mask = button(b); }
        } else path = argv[i];
    }
    if (!path) return 2;
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return 2; }
    rom_len = (uint32_t)fread(rom, 1, sizeof rom, f);
    fclose(f);
    if (sweep_to) return sweep(sweep_to, frames, every, rnd, seed);
    if (load()) { printf("refused: %s\n", ng_error()); return 1; }
    FILE *w = wav ? fopen(wav, "wb") : 0;
    uint32_t seen[64]; int distinct = 0;
    for (int k = 0; k < frames; k++) {
        int pad = 0;
        for (int i = 0; i < np; i++) if (k >= press[i].at && k < press[i].at + press[i].len) pad |= press[i].mask;
        ng_frame((uint8_t)pad, 1);
        const int16_t *s; const int sn = ng_sound(&s);
        int loud = 0;
        for (int i = 0; i < sn; i++) loud |= s[i] > 500 || s[i] < -500;
        audible += loud;
        if (w) fwrite(s, 2, (size_t)sn, w);
        if (k % 10 == 0) { const uint32_t h = hash(); int known = 0; for (int i = 0; i < distinct; i++) known |= seen[i] == h; if (!known && distinct < 64) seen[distinct++] = h; }
        for (int i = 0; i < nd; i++) if (dump[i] == k) { char p[420]; snprintf(p, sizeof p, "%s-%d.pgm", prefix, k); pgm(p); }
    }
    if (w) fclose(w);
    printf("hash=%08x distinct=%d audible=%d frames=%d\n", hash(), distinct, audible, frames);
    return 0;
}
