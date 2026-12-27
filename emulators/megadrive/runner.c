#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "md.h"

static uint8_t rom[MD_ROM_MAX + 1024];
static uint32_t rom_len, rom_at;                        /* rom_at: size of the copier header in bytes. Reads skip the header. */
static int smd;                                         /* A dump in the format of the Super Magic Drive. */
static int read_rom(uint32_t at, uint8_t *d, uint32_t n) { if (at >= rom_len) return 0; if (n > rom_len - at) n = rom_len - at; memcpy(d, rom + rom_at + at, n); return (int)n; }
static uint32_t hash(void) { uint32_t h = 2166136261u; for (int l = 0; l < mv_height(); l++) for (int x = 0; x < mv_width(); x++) h = (h ^ mv_tones[mv_pixels[l * MD_W + x]]) * 16777619u; return h; }
static void pgm(const char *prefix, int frame) {
    char name[420];
    snprintf(name, sizeof name, frame < 0 ? "%s.pgm" : "%s-%d.pgm", prefix, frame);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P5\n%d %d\n255\n", mv_width(), mv_height());
    for (int l = 0; l < mv_height(); l++) for (int x = 0; x < mv_width(); x++) fputc(mv_tones[mv_pixels[l * MD_W + x]] * 2, f);
    fclose(f);
}
static int button(const char *s) {
    static const char *N[] = { "up", "down", "left", "right", "b", "c", "a", "start" };
    for (int i = 0; i < 8; i++) if (!strcmp(s, N[i])) return 1 << i;
    fprintf(stderr, "unknown button %s\n", s); exit(2);
}
static uint32_t crc(const uint8_t *p, uint32_t n) { uint32_t c = ~0u; for (uint32_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } return ~c; }
static double ms(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
static int random_pad(int k, int still, uint32_t *seed) {
    static int held;
    if (k % 12 == 0) { *seed = *seed * 1103515245u + 12345u; const uint32_t r = *seed >> 16; held = (r & 3 ? 1 << (r >> 2 & 3) : 0) | (r & 0x30 ? 0 : MD_B) | (r & 0xC0 ? 0 : MD_C) | (r & 0x300 ? 0 : MD_A); }
    if ((k < 2400 && k % 240 < 6) || still % 120 > 113) return MD_START;
    if (k < 2400 && k % 240 >= 120 && k % 240 < 126) return MD_A;
    return held;
}
static int sweep(const char *prefix, int frames, int every, int rnd, uint32_t seed) {
    const uint32_t n = rom_len;
    if (md_load(read_rom, n, smd, 0)) { printf("{\"crc\":\"%08x\",\"loaded\":false,\"error\":\"%s\"}\n", crc(rom, n), md_error()); return 1; }
    if (!md_is_rom()) { printf("{\"crc\":\"%08x\",\"loaded\":false,\"error\":\"not a Mega Drive ROM\"}\n", crc(rom, n)); return 1; }
    uint32_t len, seen[256], last = 0; int distinct = 0, audible = 0, stuck = -1, still = 0, longest = 0;
    double sum = 0, worst = 0;
    for (int k = 0; k < frames; k++) {
        const double t = ms();
        md_frame(rnd ? random_pad(k, still, &seed) : 0, 1);
        const double d = ms() - t;
        sum += d; if (d > worst) worst = d;
        const int16_t *s; const int sn = md_sound(&s);
        for (int i = 0; i < sn; i++) if (s[i] > 300 || s[i] < -300) { audible++; break; }
        const uint32_t h = hash();
        still = h == last ? still + 1 : 0; last = h; if (still > longest) longest = still;
        int known = distinct == 256; for (int i = 0; i < distinct; i++) known |= seen[i] == h;
        if (!known) seen[distinct++] = h;
        if (md_stuck() >= 120 && stuck < 0) stuck = k;
        if (k % every == every - 1) { char p[400]; snprintf(p, sizeof p, "%s-%05d", prefix, k); pgm(p, -1); }
    }
    char note[100] = "";
    if (md_count.strange) snprintf(note, sizeof note, "\"%u accesses to nothing, the first at %06X\"", md_count.strange, md_count.strange_at);
    printf("{\"crc\":\"%08x\",\"loaded\":true,\"machine\":\"%s\",\"size\":%u,\"frames\":%d,\"pictures\":%d,\"still_max\":%d,\"audible\":%d,\"stuck_at\":%d,\"unknown_ops\":%u,\"unknown_at\":\"%04X\",\"ms_avg\":%.3f,\"ms_max\":%.3f,\"battery\":%s,\"notes\":[%s]}\n",
        crc(rom, n), md_pal() ? "md pal" : "md", n, frames, distinct, longest, audible, stuck, md_count.unknown_ops, md_count.unknown_at, sum / frames, worst, (md_sram(&len), len) ? "true" : "false", note);
    return 0;
}
int main(int argc, char **argv) {
    const char *path = 0, *prefix = "md", *wav = 0;
    const char *sweep_to = 0; int every = 300, rnd = 0; uint32_t seed = 1;
    int frames = 600, dump[64], nd = 0, np = 0, audible = 0;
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
    if (rom_len % 0x4000 == 512) { rom_at = 512; rom_len -= 512; smd = rom[8] == 0xAA && rom[9] == 0xBB; }
    if (sweep_to) return sweep(sweep_to, frames, every, rnd, seed);
    if (md_load(read_rom, rom_len, smd, 0)) { printf("refused: %s\n", md_error()); return 1; }
    FILE *w = wav ? fopen(wav, "wb") : 0;                 /* raw 16-bit mono, 22050 Hz */
    uint32_t seen[64]; int distinct = 0;
    for (int k = 0; k < frames; k++) {
        int pad = 0;
        for (int i = 0; i < np; i++) if (k >= press[i].at && k < press[i].at + press[i].len) pad |= press[i].mask;
        md_frame(pad, 1);
        const int16_t *s; const int sn = md_sound(&s);
        int loud = 0;
        for (int i = 0; i < sn; i++) loud |= s[i] > 500 || s[i] < -500;
        audible += loud;
        if (w) fwrite(s, 2, (size_t)sn, w);
        if (k % 10 == 0) { const uint32_t h = hash(); int known = 0; for (int i = 0; i < distinct; i++) known |= seen[i] == h; if (!known && distinct < 64) seen[distinct++] = h; }
        for (int i = 0; i < nd; i++) if (dump[i] == k) pgm(prefix, k);
    }
    if (w) fclose(w);
    printf("hash=%08x distinct=%d audible=%d pal=%d frames=%d\n", hash(), distinct, audible, md_pal(), frames);
    return 0;
}
