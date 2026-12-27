/* Smoke test of zxspectrum.wasm in wasm3. Usage: wasm_smoke zxspectrum.wasm [FILE KIND] (KIND: 0 tap, 1 z80, 2 sna). FILE needs the ROM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "run.h"

void tc_host_save_load(uint8_t *buf, int len) { memset(buf, 0, (size_t)len); }
void tc_host_save_store(const uint8_t *buf, int len) { (void)buf; (void)len; }

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    static uint8_t bin[1 << 20];
    uint32_t n = (uint32_t)fread(bin, 1, sizeof bin, f);
    fclose(f);
    if (tc_run_wasm(bin, n) != 0) { printf("load failed: %s\n", tc_run_error()); return 1; }
    uint32_t now = 0;
    long ink = 0, before = 0;
    if (argc > 3) {
        static uint8_t file[120000];
        f = fopen(argv[2], "rb");
        if (!f) return 2;
        const uint32_t fn = (uint32_t)fread(file, 1, sizeof file, f);
        fclose(f);
        if (tc_run_wasm_file(file, fn, 3) == 0) { printf("a file of kind 3 was taken\n"); return 1; }
        if (tc_run_wasm(bin, n) != 0) return 1;
        if (tc_run_wasm_file(file, fn, atoi(argv[3])) != 0) { printf("file refused: %s\n", tc_run_error()); return 1; }
        for (int k = 0; k < 10; k++, now += 17) tc_advance(now);
        tc_set_buttons(TC_BTN_A);
        for (int k = 0; k < 3; k++, now += 17) tc_advance(now);
        tc_set_buttons(0);
        for (int k = 0; k < 200; k++, now += 17) tc_advance(now);
        for (int i = 0; i < tc_phys_bytes(); i++) before += tc_screen()[i] * (long)(i % 251 + 1);
        for (int k = 0; k < 1300; k++, now += 17) tc_advance(now);
    } else for (int k = 0; k < 30; k++, now += 17) tc_advance(now);
    long after = 0;
    for (int i = 0; i < tc_phys_bytes(); i++) { after += tc_screen()[i] * (long)(i % 251 + 1); for (int b = 0; b < 8; b++) ink += tc_screen()[i] >> b & 1; }
    printf("wasm_smoke: frames=%u ink=%ld error=%s\n", tc_frame(), ink, tc_run_error() ? tc_run_error() : "none");
    if (argc > 3 && after == before) { printf("the picture did not change while the file loaded\n"); return 1; }
    return ink > 50 && !tc_run_error() ? 0 : 1;
}
