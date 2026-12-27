/* Picture size of the default board (LS027B7DH01 400x240) for test buffers. Tests of other boards use tc_phys_bytes(). */
#ifndef TEST_PHYS_H
#define TEST_PHYS_H
enum { T_PHYS_STRIDE = 400 / 8, T_PHYS_BYTES = 400 / 8 * 240 };
#endif
