#ifndef TC_MODEM_RX_INT_H
#define TC_MODEM_RX_INT_H
#include <stdint.h>
#include "modem_dsp.h"
#include "modem_pkt.h"

#define MRX_SEG_BYTES 2184
#define MRX_CAP 115200                  /* int16 samples at 16 kHz: longest segment (profile A, NP 6: 98720) + 8000 samples of processing delay + slack. */
#define MRX_ROWS (160 * (160 + 200))
#define MRX_NBMAX 204

typedef struct { float re[MRX_NBMAX], im[MRX_NBMAX]; } mrx_cvec;

/* Receiver working memory in one block that lies over the pool and file windows of the arena (arena.h). */
typedef struct mrx_ws {
    int16_t buf[MRX_CAP];
    float xre[TC_FFT_MAX], xim[TC_FFT_MAX];     /* Shared by the chirp search and the symbol demodulator, which never run at the same time. */
    float tre[TC_FFT_MAX], tim[TC_FFT_MAX];     /* FFT of (template F) + j (template A) */
    float ctab[4097];                   /* cos(2 pi k / 8192), k = 0..4096: the twiddles of tc_fft */
    mrx_cvec ha, hb, ys[6], h0, y, d;
    float rate[MRX_NBMAX];
    uint8_t raw[MRX_SEG_BYTES], rel[MRX_SEG_BYTES];
    uint8_t rows[MRX_ROWS];             /* RLNC matrix. After the last packet, holds the cart file that tc_modem_result points to. */
} mrx_ws;

typedef struct { int32_t pos; uint8_t pid; } mrx_cand;

/* Chirp templates are built in the workspace on first use. Call mrx_chirp_forget when the workspace is taken back. */
void mrx_chirp_forget(void);

/* Returns 1 and sets *c, 0 if no chirp is found (the caller may skip to len - 4000), -1 if more samples are needed. With final set, a chirp cut off by the data end counts. */
int mrx_chirp_search(const int16_t *buf, int len, int final, mrx_cand *c);

typedef struct { uint16_t n, cp, sym, k0, nb, win, bsym; } mrx_prof;
const mrx_prof *mrx_profile(int pid);

int32_t mrx_seg_samples(int pid, int ng);

/* pos is the chirp peak. Needs pos + 4000 + 2 sym samples. Returns 0 and sets *h, 1 if the header is invalid for pid, -1 if more samples are needed. */
int mrx_header(int pid, const int16_t *buf, int len, int32_t pos, tc_seg_hdr *h);

/* All samples must be present. raw gets ng * gbytes de-interleaved, de-whitened bytes. rel gets their reliability (0 = unreliable, 255 = sure). */
void mrx_demod(int pid, const int16_t *buf, int32_t pos, int ng, uint8_t *raw, uint8_t *rel);
#endif
