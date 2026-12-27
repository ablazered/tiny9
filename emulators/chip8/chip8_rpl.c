/* RPL flags (Fx75/Fx85) per ROM. Save: magic, used count, next slot to replace, 0, SLOTS x (ROM CRC32 LE, 16 flags). Unknown ROMs read zeros. */
#include "chip8.h"
#include "plat.h"

enum { MAGIC = 0xC8, SLOTS = 64, HDR = 4, ENT = 20 };

static uint32_t rom_crc;

void c8_rpl_rom(const uint8_t *rom, uint32_t len) {
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < len; i++) {
        c ^= rom[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    rom_crc = ~c;
}

static void header(uint8_t h[HDR]) {
    p_save_get(0, h, HDR);
    if (h[0] != MAGIC || h[1] > SLOTS || h[2] >= SLOTS) { h[0] = MAGIC; h[1] = 0; h[2] = 0; h[3] = 0; }
}

static int find(const uint8_t h[HDR]) {
    for (int e = 0; e < h[1]; e++) {
        uint8_t k[4];
        p_save_get(HDR + e * ENT, k, 4);
        if ((uint32_t)(k[0] | k[1] << 8 | k[2] << 16 | (uint32_t)k[3] << 24) == rom_crc) return e;
    }
    return -1;
}

void c8_rpl_load(void) {
    uint8_t h[HDR];
    header(h);
    int e = find(h);
    if (e >= 0) p_save_get(HDR + e * ENT + 4, c8.rpl, 16);
}

void c8_rpl_store(void) {
    uint8_t h[HDR], ent[ENT];
    header(h);
    int e = find(h);
    if (e < 0) {
        if (h[1] < SLOTS) e = h[1]++;
        else { e = h[2]; h[2] = (uint8_t)((h[2] + 1) % SLOTS); }
    }
    for (int k = 0; k < 4; k++) ent[k] = (uint8_t)(rom_crc >> (8 * k));
    p_copy(ent + 4, c8.rpl, 16);
    p_save_put(HDR + e * ENT, ent, ENT);
    p_save_put(0, h, HDR);
}
