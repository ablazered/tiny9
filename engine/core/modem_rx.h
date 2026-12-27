/* Streaming audio modem receiver. Not reentrant. The result does not depend on the chunk size. A live receiver keeps its workspace in the arena. */
#ifndef TC_MODEM_RX_H
#define TC_MODEM_RX_H
#include <stdint.h>

enum { TC_MODEM_SEARCH = 0, TC_MODEM_SEGMENT = 1, TC_MODEM_DONE = 2 };

typedef struct {
    uint8_t state, profile, done;       /* profile of the latest segment header: 0 F, 1 A, 255 none yet */
    uint16_t segs_ok, segs_bad;
    uint16_t rank, k;                   /* independent packets / needed (0, 0 before the first packet) */
    uint32_t pk_ok, pk_bad;
    uint32_t samples;                   /* 16 kHz samples consumed */
} tc_modem_st;

int tc_modem_reset(void);                               /* Starts a new reception and returns 0. Returns -1 when the arena is not available (a program holds the pool). */
void tc_modem_release(void);                            /* Ends the reception and frees the memory. The status then reads as after a reset. */
int tc_modem_live(void);                                /* 1 from a successful reset until the release or until a cart launch takes the memory. After that, push and flush do nothing. */
void tc_modem_push16(const int16_t *s, int n);
void tc_modem_push48(const int16_t *s, int n);
void tc_modem_flush(void);
void tc_modem_status(tc_modem_st *st);
int tc_modem_result(const uint8_t **p, uint32_t *len);  /* Returns 0 and the cart when done, else -1. */

/* Test hook, called per demodulated segment. pos: chirp position in 16 kHz samples from reset. mask bit i: packet i accepted. */
void tc_modem_trace(void (*f)(uint32_t pos, int pc, int np, int segno, uint32_t mask));
#endif
