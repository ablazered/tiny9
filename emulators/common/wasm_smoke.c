/* Smoke test for a wasm module. Usage: wasm_smoke nes.wasm [BODY [KIND]] [--ranged]. With KIND, BODY is a ROM file (KIND 0 is NES). */
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "run.h"

static uint8_t body[(1 << 20) + 8192];
static uint32_t body_len;
int tc_data_read(const char *name, int off, uint8_t *dst, int len) {
    if (name[0] || off < 0) return -1;
    if ((uint32_t)off >= body_len) return 0;
    uint32_t n = body_len - (uint32_t)off < (uint32_t)len ? body_len - (uint32_t)off : (uint32_t)len;
    memcpy(dst, body + off, n);
    return (int)n;
}

int main(int argc, char **argv) {
    int ranged = 0;
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--ranged")) { ranged = 1; memmove(argv + i, argv + i + 1, (size_t)(argc - i) * sizeof *argv); argc--; i--; }
    if (argc < 2) return 2;
    static uint8_t bin[1 << 20];
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    uint32_t n = (uint32_t)fread(bin, 1, sizeof bin, f);
    fclose(f);
    size_t heap0 = mallinfo2().uordblks;
    if (tc_run_wasm(bin, n) != 0) { printf("load failed: %s\n", tc_run_error()); return 1; }
    printf("wasm_smoke: module %u bytes, runtime heap after load %zu bytes\n", n, (size_t)mallinfo2().uordblks - heap0);
    uint32_t bn = 0;
    if (argc > 2) { f = fopen(argv[2], "rb"); if (!f) return 2; bn = (uint32_t)fread(body, 1, sizeof body, f); fclose(f); }
    const int kind = argc > 3 ? atoi(argv[3]) : -1;
    body_len = bn;
    const uint8_t *handed = ranged ? NULL : body;
    if (bn && (kind < 0 ? tc_run_wasm_data(handed, bn) : tc_run_wasm_file(handed, bn, kind)) != 0) { printf("cart refused: %s\n", tc_run_error()); return 1; }
    int peak = 0;
    static int16_t pcm[2048];
    for (uint32_t now = 0, k = 0; k < (bn ? 600u : 30u); k++, now += 17) {
        tc_set_buttons(bn && k > 5 && k % 40 < 3 ? (k % 80 < 40 ? TC_BTN_A : TC_BTN_START) : 0);
        tc_advance(now);
        tc_audio_render(pcm, 367);
        for (int i = 0; i < 367; i++) peak = pcm[i] > peak ? pcm[i] : peak;
    }
    long ink = 0;
    for (int i = 0; i < tc_phys_bytes(); i++) for (int b = 0; b < 8; b++) ink += tc_screen()[i] >> b & 1;
    uint32_t h = 2166136261u;
    for (int i = 0; i < tc_phys_bytes(); i++) h = (h ^ tc_screen()[i]) * 16777619u;
    printf("wasm_smoke: frames=%u ink=%ld sound_peak=%d screen_hash=%08x error=%s\n", tc_frame(), ink, peak, h, tc_run_error() ? tc_run_error() : "none");
    return ink > 50 && !tc_run_error() ? 0 : 1;
}
