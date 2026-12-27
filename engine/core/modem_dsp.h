/* float32 DSP of the audio modem receiver, without libm. The twiddle table is in the receiver workspace. */
#ifndef TC_MODEM_DSP_H
#define TC_MODEM_DSP_H
#include <stdint.h>

#define TC_FFT_MAX 8192
#define TC_CHIRP_N 4000                 /* chirp length in samples (0.25 s at 16 kHz) */

void tc_dsp_init(void);                 /* Call before tc_fft. Repeated calls are harmless. */
void tc_dsp_forget(void);               /* Call after the table memory is reclaimed. The next tc_dsp_init fills the table again. */
void tc_dsp_sincos(float cycles, float *s, float *c);   /* sin and cos of 2*pi*cycles, any finite value */
float tc_dsp_sqrt(float x);             /* 0 for x <= 0 and for NaN */
float tc_dsp_atan2(float y, float x);

/* In-place forward DFT, n a power of two, 2..TC_FFT_MAX. tc_fft(im, re, n) is the unnormalized inverse, with the real part in re. */
void tc_fft(float *re, float *im, int n);

/* Chirp template of profile pid (0 = F: 500..7000 Hz, 1 = A: 500..3400 Hz), TC_CHIRP_N samples. */
void tc_chirp(int pid, float *out);

/* 48 to 16 kHz FIR decimator (the 61-tap Kaiser(5) FIR of scipy.signal.resample_poly(x, 1, 3)), output m centered on input 3m. tc_dec_run writes up to n / 3 + 1 samples to out and returns the count. */
void tc_dec_reset(void);
int tc_dec_run(const int16_t *in, int n, int16_t *out);
#endif
