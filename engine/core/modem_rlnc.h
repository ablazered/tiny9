/* Outer code: incremental Gauss-Jordan over GF(256), no malloc. Packets with idx < K are systematic, packets with idx >= K are repair. */
#ifndef TC_MODEM_RLNC_H
#define TC_MODEM_RLNC_H
#include <stdint.h>
#include "modem_pkt.h"

#define TC_RLNC_KMAX 1024
#define TC_RLNC_SEEN 2048         /* Duplicate packets are skipped for idx below this value. Elimination drops duplicates with a higher idx. */

typedef struct {
    uint8_t *rows;
    uint32_t len;                 /* object length (cart plus 4-byte CRC32) */
    uint16_t sid, k, d, rank;
    uint8_t packed;
    uint8_t have[TC_RLNC_KMAX / 8];
    uint8_t seen[TC_RLNC_SEEN / 8];
} tc_rlnc;

uint32_t tc_rlnc_bytes(uint32_t k, uint32_t d);

/* Starts a decoder from packet `first`. Returns 0, or -1 when K > TC_RLNC_KMAX or cap < tc_rlnc_bytes(K, D). */
int tc_rlnc_init(tc_rlnc *r, const tc_pkt *first, uint8_t *buf, uint32_t cap);

/* Returns 1 if the packet and the decoder have the same sid, K, len and data length, else 0. Check this before tc_rlnc_add. */
int tc_rlnc_matches(const tc_rlnc *r, const tc_pkt *p);

/* data is D bytes. Returns the rank. Duplicate or dependent packets do not raise the rank. */
int tc_rlnc_add(tc_rlnc *r, uint16_t idx, const uint8_t *data);

/* Returns 0 on success (*cart points into the work buffer), 1 if rank < K, -1 on CRC32 mismatch. Overwrites the buffer. */
int tc_rlnc_finish(tc_rlnc *r, const uint8_t **cart, uint32_t *cart_len);
#endif
