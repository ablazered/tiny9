/* Integer interface to noise and raycast. Tests check that the native and wasm32 builds give identical results. */
#include <stdint.h>
#include <string.h>
#include "algo.h"

#ifdef __wasm__
#define EXPORT(name) __attribute__((export_name(name)))
#else
#define EXPORT(name)
#endif

static float as_float(uint32_t bits) { float f; memcpy(&f, &bits, 4); return f; }
static uint32_t as_bits(float f) { uint32_t b; memcpy(&b, &f, 4); return b; }

EXPORT("det_noise") uint32_t det_noise(uint32_t seed, int32_t octaves, int32_t falloff_q16, int32_t x, int32_t y, int32_t z) {
    tc_noise_reset();
    tc_noise_seed(seed);
    tc_noise_detail(octaves, falloff_q16);
    uint32_t n = 0;
    tc_noise_q16(x < 0 ? -x : x, y < 0 ? -y : y, z < 0 ? -z : z, &n);
    return n;
}

static float dist_out, u_out;

EXPORT("det_ray") uint32_t det_ray(uint32_t seed, uint32_t xbits, uint32_t ybits, uint32_t dxbits, uint32_t dybits, uint32_t maxbits) {
    uint8_t cells[256];
    uint32_t z = seed;
    for (int i = 0; i < 256; i++) { z = z * 1664525u + 1013904223u; cells[i] = (z >> 24) < 38; }
    float x = as_float(xbits), y = as_float(ybits);
    if (x >= 0 && x < 16 && y >= 0 && y < 16) cells[(int)y * 16 + (int)x] = 0;
    tc_view v = {cells, 256, TC_AK_U8};
    tc_ray_hit h;
    if (!tc_raycast(&v, 16, x, y, as_float(dxbits), as_float(dybits), as_float(maxbits), &h)) return 0;
    dist_out = h.dist;
    u_out = h.u;
    return 1u | (uint32_t)h.side << 1 | (uint32_t)h.cx << 8 | (uint32_t)h.cy << 16;
}

EXPORT("det_ray_float") uint32_t det_ray_float(int32_t which) { return as_bits(which ? u_out : dist_out); }
