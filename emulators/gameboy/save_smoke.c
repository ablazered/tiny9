/* Test that a ROM's cartridge RAM reaches the program's save area. Usage: save_smoke PROGRAM.wasm BODY */
#include <stdio.h>
#include "tc.h"
#include "run.h"

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    static uint8_t bin[1 << 20], body[(1 << 20) + 8192];
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    uint32_t n = (uint32_t)fread(bin, 1, sizeof bin, f);
    fclose(f);
    f = fopen(argv[2], "rb");
    if (!f) return 2;
    uint32_t bn = (uint32_t)fread(body, 1, sizeof body, f);
    fclose(f);
    if (tc_run_wasm(bin, n) || tc_run_wasm_data(body, bn)) { printf("save_smoke: refused: %s\n", tc_run_error()); return 1; }
    for (uint32_t now = 0, k = 0; k < 100; k++, now += 17) { tc_set_buttons(k == 3 ? TC_BTN_A : 0); tc_advance(now); }   /* Button A at frame 3 closes the notices page. The cartridge RAM transfer happens at machine frame 60. */
    uint8_t head[4], ram;
    tc_save_get(0, head, 4);
    tc_save_get(0x100 + 0x8000, &ram, 1);
    int ok = head[0] == 'G' && head[1] == 'B' && head[2] == 'S' && head[3] == '1' && ram == 0x42;
    printf("save_smoke: header %c%c%c%c first ram byte=%02x %s\n", head[0], head[1], head[2], head[3], ram, ok ? "ok" : "WRONG");
    return ok ? 0 : 1;
}
