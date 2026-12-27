/* Test helper: prints the engine version that the input on stdin needs. The argument KIND is lua, wasm or text (instrument names). */
#include <stdio.h>
#include <string.h>
#include "tinyk.h"

int main(int argc, char **argv) {
    static char buf[65536];
    if (argc != 2) return 2;
    const size_t n = fread(buf, 1, sizeof buf, stdin);
    printf("%d\n", !strcmp(argv[1], "lua") ? engine_need_lua(buf, n) : !strcmp(argv[1], "wasm") ? engine_need_wasm((const uint8_t *)buf, n) : engine_need_text(buf, n));
    return 0;
}
