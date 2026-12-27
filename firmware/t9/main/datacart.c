#include <string.h>
#include "datacart.h"
#include "cart.h"

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, v); put16(p + 2, v >> 16); }

size_t t9_datacart_header(uint8_t *out, const char *file, const char *target, uint32_t body_len, uint32_t file_max) {
    const char *dot = strrchr(file, '.');
    size_t name_n = dot ? (size_t)(dot - file) : strlen(file), ext_n = dot ? strlen(dot + 1) : 0, tgt_n = strlen(target);
    if (name_n > TC_CART_NAME_MAX) name_n = TC_CART_NAME_MAX;
    uint8_t *p = out + TC_CART_FIXED_LEN;
    memcpy(out, "TCRT", 4);
    out[4] = TC_CART_FORMAT_VERSION; out[5] = TC_CART_DATA; out[6] = 0; out[7] = 0;
    put16(out + 8, 1);                                            /* min_engine_version */
    put32(out + 12, body_len); put32(out + 16, body_len); put32(out + 20, 0);
    *p++ = (uint8_t)name_n; memcpy(p, file, name_n); p += name_n;
    *p++ = (uint8_t)tgt_n; memcpy(p, target, tgt_n); p += tgt_n;
    *p++ = 0;                                                     /* a data cart has no program id */
    *p++ = TC_CART_TLV_FILE; put16(p, (uint32_t)ext_n); p += 2;
    for (size_t i = 0; i < ext_n; i++) p[i] = (uint8_t)((dot[1 + i] >= 'A' && dot[1 + i] <= 'Z') ? dot[1 + i] + 32 : dot[1 + i]);
    p += ext_n;
    put16(out + 10, (uint32_t)(p - out));
    if ((uint64_t)(p - out) + body_len > file_max) out[6] = TC_CART_FLAG_RANGED;
    return (size_t)(p - out);
}

uint32_t t9_datacart_crc_start(const uint8_t *hdr, size_t hdr_len) { return tc_crc32_update(0, hdr, (uint32_t)hdr_len); }
uint32_t t9_datacart_crc_add(uint32_t crc, const uint8_t *p, size_t n) { return tc_crc32_update(crc, p, (uint32_t)n); }
void t9_datacart_crc_set(uint8_t *hdr, uint32_t crc) { put32(hdr + 20, crc); }
