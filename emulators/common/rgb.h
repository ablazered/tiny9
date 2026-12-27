#ifndef RGB_H
#define RGB_H
#include <stdint.h>
static inline uint16_t rgb565(uint32_t r, uint32_t g, uint32_t b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
static inline uint16_t rgb_mean(uint16_t a, uint16_t b) { return (uint16_t)((a & b) + (((a ^ b) & 0xF7DE) >> 1)); }
#endif
