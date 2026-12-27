#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audio_conv.h"
#include "es8311.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static int16_t signal_at(long i) { return (int16_t)(((i * 7919) % 20001) - 10000); }

static long run_stream(uint32_t in_hz, uint32_t out_hz, long n_total, int chunk, int16_t *out) {
    t9_resamp r;
    t9_resamp_init(&r, in_hz, out_hz);
    long consumed = 0, made = 0;
    static int16_t in[4096];
    while (made < n_total) {
        const int n = n_total - made < chunk ? (int)(n_total - made) : chunk;
        const int need = t9_resamp_need(&r, n);
        CHECK(need >= 0 && need <= 4096);
        for (int i = 0; i < need; i++) in[i] = signal_at(consumed + i);
        t9_resamp_run(&r, in, out + made, n);
        consumed += need;
        made += n;
    }
    return consumed;
}

static void test_resampler(void) {
    static int16_t a[50000], b[50000];
    run_stream(22050, 44100, 2000, 192, a);
    CHECK(a[0] == 0);
    for (int k = 1; k < 1000; k++) {
        const int16_t x = signal_at(k - 1), y = signal_at(k);
        CHECK(a[2 * k] == x);
        CHECK(abs(a[2 * k + 1] - (x + y) / 2) <= 1);
    }
    const uint32_t outs[] = { 44100, 48000, 32000, 22050, 8000 };
    for (unsigned o = 0; o < sizeof outs / sizeof outs[0]; o++) {
        run_stream(22050, outs[o], 30000, 192, a);
        run_stream(22050, outs[o], 30000, 1, b);
        CHECK(!memcmp(a, b, 30000 * sizeof a[0]));
        run_stream(22050, outs[o], 30000, 97, b);
        CHECK(!memcmp(a, b, 30000 * sizeof a[0]));
    }
    for (unsigned o = 0; o < sizeof outs / sizeof outs[0]; o++) {
        const long used = run_stream(22050, outs[o], 1L * outs[o], 192, a);
        const long want = 22050;
        CHECK(labs(used - want) <= 2);
    }
    t9_resamp m;
    t9_resamp_init(&m, 44100, 48000);
    long total = 0;
    for (int i = 0; i < 1000; i++) { const int n = t9_resamp_need(&m, 192); CHECK(n == 176 || n == 177 || n == 178); int16_t in[200] = { 0 }, out[192]; t9_resamp_run(&m, in, out, 192); total += n; }
    CHECK(labs(total - 1000L * 192 * 44100 / 48000) <= 2);
    t9_resamp s;
    t9_resamp_init(&s, 22050, 48000);
    int16_t hi[256], o2[256];
    for (int i = 0; i < 256; i++) hi[i] = i < 100 ? -32768 : 32767;
    t9_resamp_run(&s, hi, o2, 100);
    for (int i = 1; i < 100; i++) CHECK(o2[i] == -32768 || o2[i] > -32768);
    t9_resamp_init(&s, 22050, 44100);
    int16_t step[10] = { -32768, 32767, -32768, 32767, -32768, 32767, -32768, 32767, -32768, 32767 }, so[20];
    t9_resamp_run(&s, step, so, 20);
    CHECK(so[3] >= -1 && so[3] <= 0);
}

static int dma_underruns(int rate, int w_us, int stall_us, int period_us, int seconds) {
    const long T = 1000000L * t9_dma_frames(rate) / rate;
    long queued = T9_DMA_DESC, play_end = T, now = 0, next_stall = period_us;
    int under = 0;
    long fill_done = -1;
    for (long end = 1000000L * seconds; now < end; ) {
        if (fill_done < 0 && queued < T9_DMA_DESC) {
            fill_done = now + w_us;
            if (now >= next_stall) { fill_done += stall_us; next_stall += period_us; }
        }
        long t = play_end;
        if (fill_done >= 0 && fill_done < t) t = fill_done;
        now = t;
        if (fill_done == now) { queued++; fill_done = -1; }
        if (play_end == now) { if (queued > 1) queued--; else { under++; } play_end += T; }
    }
    return under;
}

static void test_dma(void) {
    const int rates[] = { 22050, 32000, 44100, 48000 };
    for (unsigned i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        const int r = rates[i], f = t9_dma_frames(r);
        CHECK(f % 8 == 0 && f >= 64 && f <= 1023);
        CHECK(t9_dma_latency_us(r) <= 20000);
        CHECK(t9_dma_latency_us(r) >= 14000);
        CHECK(dma_underruns(r, 500, 0, 16667, 5) == 0);
        CHECK(dma_underruns(r, 800, 4000, 16667, 5) == 0);
        CHECK(dma_underruns(r, 800, 8000, 16667, 5) == 0);
        CHECK(dma_underruns(r, 800, 20000, 100000, 5) > 0);
    }
}

static void test_mic_and_amp(void) {
    const int32_t fr[6] = { 0x12340000, (int32_t)0xFEDC0000, 0x00010000, -0x00020000, 0x7FFF0000, (int32_t)0x80000000 };
    int16_t o[3];
    t9_mic_pick(fr, 3, 0, o);
    CHECK(o[0] == 0x1234 && o[1] == 1 && o[2] == 0x7FFF);
    t9_mic_pick(fr, 3, 1, o);
    CHECK(o[0] == (int16_t)0xFEDC && o[1] == -2 && o[2] == -32768);
    const int32_t inmp[2] = { 0x7A5B3C00, 0 };
    t9_mic_pick(inmp, 1, 0, o);
    CHECK(o[0] == 0x7A5B);

    t9_amp a = { 0, 0 };
    const int rate = 44100, f = t9_dma_frames(rate);
    CHECK(t9_amp_step(&a, 0, f, rate) == 0);
    CHECK(t9_amp_step(&a, 1, f, rate) == 1);
    int n = 0;
    while (t9_amp_step(&a, 0, f, rate)) n++;
    const long ms_quiet = (long)(n + 1) * f * 1000 / rate;        /* n + 1 counts the buffer that switches the amplifier off as part of the quiet time. */
    CHECK(ms_quiet >= T9_AMP_IDLE_MS && ms_quiet < T9_AMP_IDLE_MS + 1000L * f / rate + 1);
    CHECK(t9_amp_step(&a, 1, f, rate) == 1);
    for (int i = 0; i < 100; i++) CHECK(t9_amp_step(&a, i % 50 == 49, f, rate) == 1);
}

static struct { uint8_t reg[256]; uint8_t log_reg[512], log_val[512]; int n; int fail_at; int writes_seen; int delays; int delay_at; } chip;

static int fake_write(void *ctx, const uint8_t *d, size_t n) {
    (void)ctx;
    if (n != 2) return -1;
    if (chip.fail_at >= 0 && chip.writes_seen++ >= chip.fail_at) return -1;
    chip.reg[d[0]] = d[1];
    if (chip.n < 512) { chip.log_reg[chip.n] = d[0]; chip.log_val[chip.n++] = d[1]; }
    return 0;
}
static int fake_read(void *ctx, const uint8_t *w, size_t wn, uint8_t *r, size_t rn) {
    (void)ctx;
    if (wn != 1 || rn != 1) return -1;
    if (chip.fail_at >= 0 && chip.writes_seen >= chip.fail_at) return -1;
    *r = chip.reg[w[0]];
    return 0;
}
static void fake_delay(int ms) { if (ms >= 20) chip.delays++; chip.delay_at = chip.n; }
static void chip_reset(int fail_at) { memset(&chip, 0, sizeof chip); chip.fail_at = fail_at; chip.reg[0x06] = 0x03; }      /* Register 0x06 (BCLK divider) is 0x03 at power-on (datasheet). */

static int reg_last(int reg) { for (int i = chip.n - 1; i >= 0; i--) if (chip.log_reg[i] == reg) return chip.log_val[i]; return -1; }

static void test_es8311(void) {
    const t9_i2c bus = { NULL, fake_write, fake_read };
    chip_reset(-1);
    CHECK(t9_es8311_open(&bus, 48000, fake_delay) == 0);
    CHECK(chip.log_reg[0] == 0x00 && chip.log_val[0] == 0x1F);
    CHECK(chip.delays == 1 && chip.delay_at == 1);
    CHECK(chip.reg[0x00] == 0x80);
    CHECK(chip.reg[0x01] == 0x3F);
    CHECK(chip.reg[0x02] == 0x00 && chip.reg[0x03] == 0x10 && chip.reg[0x04] == 0x10 && chip.reg[0x05] == 0x00);
    CHECK((chip.reg[0x06] & 0x1F) == 0x03 && !(chip.reg[0x06] & 0x20));
    CHECK(chip.reg[0x07] == 0x00 && chip.reg[0x08] == 0xFF);
    CHECK(chip.reg[0x09] == 0x10 && chip.reg[0x0A] == 0x10);
    CHECK(chip.reg[0x0D] == 0x01 && chip.reg[0x0E] == 0x02 && chip.reg[0x12] == 0x00 && chip.reg[0x14] == 0x1A);
    CHECK(chip.reg[0x32] == 0xBF);
    CHECK((chip.reg[0x31] & 0x60) == 0);
    CHECK(chip.reg[0x44] == 0x58);
    CHECK(t9_es8311_mute(&bus, 1) == 0 && (chip.reg[0x31] & 0x60) == 0x60);
    CHECK(t9_es8311_mute(&bus, 0) == 0 && (chip.reg[0x31] & 0x60) == 0);
    CHECK(t9_es8311_close(&bus) == 0 && chip.reg[0x32] == 0x00 && reg_last(0x0D) == 0xFC);

    chip_reset(-1);
    CHECK(t9_es8311_open(&bus, 16000, fake_delay) == 0 && chip.reg[0x03] == 0x20 && chip.reg[0x04] == 0x20);
    chip_reset(-1);
    CHECK(t9_es8311_open(&bus, 22050, fake_delay) == 0 && chip.reg[0x03] == 0x10 && chip.reg[0x04] == 0x10);
    chip_reset(-1);
    CHECK(t9_es8311_open(&bus, 96000, fake_delay) != 0 && chip.n == 0);
    CHECK(t9_es8311_open(&bus, 4000, fake_delay) != 0 && chip.n == 0);

    chip_reset(-1);
    t9_es8311_open(&bus, 44100, fake_delay);
    const int total = chip.n;
    CHECK(total > 40);
    for (int k = 0; k < total; k++) { chip_reset(k); CHECK(t9_es8311_open(&bus, 44100, fake_delay) != 0); }
}

int main(void) {
    test_resampler();
    test_dma();
    test_mic_and_amp();
    test_es8311();
    if (failures) { printf("test_audio: %d failures\n", failures); return 1; }
    printf("test_audio: ok\n");
    return 0;
}
