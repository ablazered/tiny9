/* Smoke test for chip8.wasm. Usage: wasm_smoke chip8.wasm [ROM KIND]. KIND values: 0 = ch8, 1 = sc8, 2 = xo8. */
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
    if (argc > 3) {
        static uint8_t rom[70000];
        f = fopen(argv[2], "rb");
        if (!f) return 2;
        const uint32_t rn = (uint32_t)fread(rom, 1, sizeof rom, f);
        fclose(f);
        if (tc_run_wasm_file(rom, rn, 3) == 0) { printf("a file of kind 3 was taken\n"); return 1; }
        if (tc_run_wasm(bin, n) != 0) return 1;
        if (tc_run_wasm_file(rom, rn, atoi(argv[3])) != 0) { printf("file refused: %s\n", tc_run_error()); return 1; }
    }
    for (uint32_t now = 0, k = 0; k < (argc > 3 ? 120u : 30u); k++, now += 17) tc_advance(now);
    long ink = 0;
    for (int i = 0; i < tc_phys_bytes(); i++) for (int b = 0; b < 8; b++) ink += tc_screen()[i] >> b & 1;
    printf("wasm_smoke: frames=%u ink=%ld error=%s\n", tc_frame(), ink, tc_run_error() ? tc_run_error() : "none");
    return ink > 50 && !tc_run_error() ? 0 : 1;
}
