/* Audio modem codes: GF(256) with polynomial 0x11D, shortened Reed-Solomon RS(255, 255-P) decoder with fcr = 0, CRC8 and CRC16. */
#ifndef TC_MODEM_FEC_H
#define TC_MODEM_FEC_H
#include <stddef.h>
#include <stdint.h>

/* Freestanding builds have no <string.h>. core/mem.c implements these functions. */
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);

#define TC_RS_PMAX 128
#define TC_RS_NMAX 255

extern uint8_t tc_gf_exp[512];  /* exp[i] = 2^i for i < 510, so exp[log a + log b] needs no modulo. */
extern uint8_t tc_gf_log[256];
void tc_gf_init(void);          /* Idempotent. Every function below calls tc_gf_init when needed. */
uint8_t tc_gf_mul(uint8_t a, uint8_t b);
uint8_t tc_gf_inv(uint8_t a);

/* Corrects cw (n bytes, last p parity) in place if 2*errors + ne <= p. Returns the changed byte count or -1 (cw unchanged). Check a CRC afterwards. */
int tc_rs_decode(uint8_t *cw, int n, int p, const uint8_t *erase, int ne);

uint8_t tc_crc8(const uint8_t *d, uint32_t n);     /* poly 0x07, init 0, no reflection */
uint16_t tc_crc16(const uint8_t *d, uint32_t n);   /* CCITT-FALSE: 0x1021, init 0xFFFF, no reflection */
#endif
