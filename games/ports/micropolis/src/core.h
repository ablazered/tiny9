#pragma once
#include "tc_api.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
extern "C" void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { return __builtin_memcpy(d, s, n); }
extern "C" void *memset(void *d, int c, __SIZE_TYPE__ n) { return __builtin_memset(d, c, n); }
#include "../sim/micropolis.h"
#include "../sim/text.h"
#include "../sim/position.cpp"
#include "../sim/random.cpp"
#include "../sim/allocate.cpp"
#include "../sim/animate.cpp"
#include "../sim/budget.cpp"
#include "../sim/tool.cpp"
#include "../sim/connect.cpp"
#include "../sim/simulate.cpp"
#include "../sim/traffic.cpp"
#include "../sim/power.cpp"
#include "../sim/scan.cpp"
#include "../sim/zone.cpp"
#include "../sim/disasters.cpp"
#include "../sim/evaluate.cpp"
#include "../sim/fileio.cpp"
#include "../sim/generate.cpp"
#include "../sim/graph.cpp"
#include "../sim/initialize.cpp"
#include "../sim/main.cpp"
#include "../sim/message.cpp"
#include "../sim/sprite.cpp"
#include "../sim/stubs.cpp"
#include "../sim/update.cpp"
#include "../sim/utilities.cpp"
#include "../sim/micropolis.cpp"

static u8 file[27120];
static bool unpack(const u8 *from) {                /* Returns false when not finished: call it again to continue. */
    static const u8 *s; static int n, flags, bit; static bool open; static int mine;
    if (!open || mine != workRound) { mine = workRound; s = from; n = 0; bit = 8; open = true; }
    while (n < (int)sizeof file) {
        if (workLeft <= 0) return false;
        if (bit == 8) workLeft -= 5;
        if (bit == 8) { flags = *s++; bit = 0; }
        if (flags >> bit++ & 1) { int v = s[0] << 8 | s[1], from = n - (v >> 4) - 1, len = (v & 15) + 3; s += 2; while (len--) file[n++] = file[from++]; }
        else file[n++] = *s++;
    }
    open = false; return true;
}
