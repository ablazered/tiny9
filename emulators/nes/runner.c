/* Headless NES runner: --rom FILE [--frames N] [--press FRAME:LEN:BUTTON,...] [--pgm N PREFIX]. BUTTON: right left up down a b select start */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nes_core.h"

static int audible;
void nn_sound(const uint8_t *u8, int n) { for (int i = 0; i < n; i++) if (u8[i]) { audible++; return; } }
void nn_sound_reset(void) { }
static uint8_t *slurp(const char *path, long *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)*n + 1);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) exit(2);
    fclose(f);
    return b;
}
static uint32_t hash(void) { uint32_t h = 2166136261u; const uint8_t *p = nc_pixels(); for (int i = 0; i < NC_W * NC_H; i++) h = (h ^ p[i]) * 16777619u; return h; }
static void pgm(const char *prefix, int frame) {
    char name[300];
    snprintf(name, sizeof name, "%s-%d.pgm", prefix, frame);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P5\n%d %d\n65\n", NC_W, NC_H);
    fwrite(nc_pixels(), 1, NC_W * NC_H, f);
    fclose(f);
}
static int button(const char *s) {
    static const char *N[] = { "right", "left", "up", "down", "a", "b", "select", "start" };
    for (int i = 0; i < 8; i++) if (!strcmp(s, N[i])) return 1 << i;
    return 0;
}
int main(int argc, char **argv) {
    const char *rom = 0, *prefix = "nes";
    int frames = 600, dump = -1;
    struct { int at, len, mask; } press[64];
    int np = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--rom") && i + 1 < argc) rom = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--pgm") && i + 2 < argc) { dump = atoi(argv[++i]); prefix = argv[++i]; }
        else if (!strcmp(argv[i], "--press") && i + 1 < argc) {
            char *s = argv[++i];
            for (char *t = strtok(s, ","); t && np < 64; t = strtok(0, ",")) {
                char b[16];
                if (sscanf(t, "%d:%d:%15s", &press[np].at, &press[np].len, b) == 3) { press[np].mask = button(b); np++; }
            }
        }
    }
    if (!rom) return 2;
    long n;
    uint8_t *data = slurp(rom, &n);
    if (nc_load(data, (uint32_t)n)) { printf("refused: %s\n", nc_error()); return 1; }
    uint32_t seen[64]; int distinct = 0;
    for (int f = 0; f < frames; f++) {
        uint8_t pad = 0;
        for (int k = 0; k < np; k++) if (f >= press[k].at && f < press[k].at + press[k].len) pad |= (uint8_t)press[k].mask;
        nc_frame(pad, 1);
        if (f % 10 == 0) {
            uint32_t h = hash();
            int known = 0;
            for (int k = 0; k < distinct && k < 64; k++) known |= seen[k] == h;
            if (!known && distinct < 64) seen[distinct++] = h;
        }
        if (f == dump) pgm(prefix, f);
    }
    printf("hash=%08x distinct=%d audible=%d mapper=%d fps=%d frames=%d\n", hash(), distinct, audible, nc_mapper(), nc_fps(), frames);
    return 0;
}
