/* 1-bit screen viewer. Args: ROM WxH MODE (0 tones, 1 threshold, 2 Bayer) FRAME,... PREFIX [AT:LEN:BUTTON,...]. Writes PREFIX-FRAME.pbm. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "board.h"
#include "pic.h"
#include "md_prog.h"

static uint8_t screen[480 / 8 * 320], rom[MD_ROM_MAX + 1024];
static int rom_len;
int tc_data_read(const char *name, int off, uint8_t *dst, int len) { (void)name; if (off >= rom_len) return 0; if (len > rom_len - off) len = rom_len - off; memcpy(dst, rom + off, (size_t)len); return len; }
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
    static const char *N[] = { "left", "right", "up", "down", "c", "b", "x", "a", "start", "select" };       /* Button order must match mp_update. */
    if (argc > 6) for (char *t = strtok(argv[6], ","); t && np < 256; t = strtok(0, ",")) {
        char s[16];
        if (sscanf(t, "%d:%d:%15s", &press[np].at, &press[np].len, s) == 3) for (int i = 0; i < 10; i++) if (!strcmp(s, N[i])) press[np++].button = i;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    rom_len = (int)fread(rom, 1, sizeof rom, f);
    fclose(f);
    const char *e = strrchr(argv[1], '.');
    mp_file(e && !strcmp(e, ".smd") ? 3 : 0);
    if (mp_start(rom_len)) { printf("refused: %s\n", mp_error()); return 1; }
    { uint8_t held[10] = { 0 }, nav[5] = { 0, 0, 0, 0, 1 }; mp_update(held, nav); }       /* Input for the license screen. */
    for (int i = 0; i < atoi(argv[3]); i++) tc_pic_mode_step(1);
    for (int k = 0; k <= last; k++) {
        uint8_t held[10] = { 0 }, nav[5] = { 0 };
        for (int i = 0; i < np; i++) if (k >= press[i].at && k < press[i].at + press[i].len) held[press[i].button] = 1;
        mp_update(held, nav);
        mp_draw();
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
