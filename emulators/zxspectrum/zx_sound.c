/* The ZX beeper is reduced to one square tone per 1/60 s slice, based on the mean rate of EAR changes. A single change (click) is not played. */
#include "zx.h"

int zx_beeper_hz(void) {
    if (zx.edges < 3) return 0;
    uint32_t first = zx.edge_t[0], span = 0, prev = first;
    for (int i = 1; i < zx.edges; i++) {
        uint32_t t = zx.edge_t[i];
        span += t >= prev ? t - prev : t + ZX_FRAME_T - prev;
        prev = t;
    }
    if (!span) return 0;
    int hz = (int)((3500000u / 2) * (uint32_t)(zx.edges - 1) / span);
    return hz >= 30 && hz <= 12000 ? hz : 0;
}
