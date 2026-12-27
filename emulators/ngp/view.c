/* Headless 1-bit board view. Usage: view ROM WxH MODE FRAME[,FRAME...] PREFIX [PRESS]. MODE: 0 tones, 1 threshold, 2 Bayer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "board.h"
#include "pic.h"
#include "ngp_prog.h"

static uint8_t screen[480 / 8 * 320];
static void pbm(const char *prefix, int frame) {
    char name[300];
    snprintf(name, sizeof name, "%s-%d.pbm", prefix, frame);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P4\n%d %d\n", tc_phys_w(), tc_phys_h());
    fwrite(screen, 1, (size_t)tc_phys_bytes(), f);
    fclose(f);
}
int main(int argc, char **argv) {
    if (argc < 6) return 2;
    int w, h, dump[64], nd = 0, np = 0, last = 0, peak = 0;
    struct { int at, len, button; } press[256];
    if (sscanf(argv[2], "%dx%d", &w, &h) != 2) return 2;
    const tc_board *b = 0;
    for (int i = 0; i < TC_CATALOG_COUNT; i++) if (tc_catalog[i].w == w && tc_catalog[i].h == h) { b = &tc_catalog[i]; break; }
    if (!b || tc_board_set(b)) { fprintf(stderr, "no board with a %s display\n", argv[2]); return 2; }
    for (char *t = strtok(argv[4], ","); t && nd < 64; t = strtok(0, ",")) { dump[nd++] = atoi(t); if (atoi(t) > last) last = atoi(t); }
    static const char *N[] = { "left", "right", "up", "down", "a", "b", "x", "y", "option", "select" };       /* the console's buttons in the order of np_update */
    if (argc > 6) for (char *t = strtok(argv[6], ","); t && np < 256; t = strtok(0, ",")) {
        char s[16];
        if (sscanf(t, "%d:%d:%15s", &press[np].at, &press[np].len, s) == 3) for (int i = 0; i < 10; i++) if (!strcmp(s, N[i])) press[np++].button = i;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    static uint8_t rom[NG_ROM_MAX];
    const int n = (int)fread(rom, 1, NG_ROM_MAX, f);
    fclose(f);
    np_file();
    memcpy(np_buffer(n), rom, (size_t)n);
    if (np_start(n)) { printf("refused: %s\n", np_error()); return 1; }
    for (int i = 0; i < atoi(argv[3]); i++) tc_pic_mode_step(1);
    for (int k = 0; k <= last; k++) {
        uint8_t held[10] = { 0 }, nav[5] = { 0 };
        for (int i = 0; i < np; i++) if (k >= press[i].at && k < press[i].at + press[i].len) held[press[i].button] = 1;
        np_update(held, nav);
        np_draw();
        int16_t pcm[368];
        tc_audio_render(pcm, 367 + k % 2);
        for (int i = 0; i < 367; i++) if (pcm[i] > peak) peak = pcm[i];
        for (int i = 0; i < nd; i++) if (dump[i] == k) { tc_present(screen); pbm(argv[5], k); }
    }
    tc_present(screen);
    uint32_t hash = 2166136261u;
    for (int i = 0; i < tc_phys_bytes(); i++) hash = (hash ^ screen[i]) * 16777619u;
    printf("screen=%08x size=%dx%d fps=%d peak=%d underruns=%u\n", hash, w, h, tc_fps(), peak, tc_pcm_underruns());
    return 0;
}
