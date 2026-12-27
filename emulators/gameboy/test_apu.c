/* The expected values are worked out from Pan Docs (gbdev.io/pandocs, "Audio Registers" and "Audio details"), not from reading gb_apu.c. */
#include <stdio.h>
#include <string.h>
#include "gb_apu.h"
#include "gb_sound.h"
#include "tc.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void steps(int n) { while (n--) gb_apu_frame_seq(); }
static gb_chan_t chan(int i) { gb_chan_t c; gb_apu_chan(i, &c); return c; }
/* The frame sequencer restart on power cycle is from Pan Docs, Frame Sequencer. */
static void fresh(void) {
    gb_apu_init();
    gb_apu_wr(0x26, 0); gb_apu_sync(0, 8); gb_apu_wr(0x26, 0x80);
    gb_apu_wr(0x25, 0xFF); gb_apu_wr(0x24, 0x77);
}

static void test_length(void) {
    /* The length counter steps are from Pan Docs, Frame Sequencer. */
    fresh(); gb_apu_wr(0x12, 0xF0); gb_apu_wr(0x11, 0x3E); gb_apu_wr(0x14, 0xC0);
    steps(1); CHECK(chan(0).on, "length 2 after step 0: still on");
    steps(1); CHECK(chan(0).on, "length 2 after step 1 (odd, no length clock): still on");
    steps(1); CHECK(!chan(0).on, "length 2 after step 2: off");
    fresh(); gb_apu_wr(0x21, 0xF0); gb_apu_wr(0x20, 0x3F); gb_apu_wr(0x23, 0xC0);
    CHECK(chan(3).on, "noise on after the trigger");
    steps(1); CHECK(!chan(3).on, "noise length 1: off at step 0");
    fresh(); gb_apu_wr(0x12, 0xF0); gb_apu_wr(0x11, 0x3F); gb_apu_wr(0x14, 0x80);
    steps(8); CHECK(chan(0).on, "length not enabled: 8 steps do not stop the channel");
}

static void test_envelope(void) {
    /* The envelope timing is from Pan Docs, Frame Sequencer and NRx2. */
    fresh(); gb_apu_wr(0x12, 0xF1); gb_apu_wr(0x14, 0x80);
    CHECK(chan(0).vol == 15, "volume 15 at the trigger: %d", chan(0).vol);
    steps(7); CHECK(chan(0).vol == 15, "no envelope tick before step 7: %d", chan(0).vol);
    steps(1); CHECK(chan(0).vol == 14, "the tick at step 7: %d", chan(0).vol);
    steps(8); CHECK(chan(0).vol == 13, "one tick per 8 steps: %d", chan(0).vol);
    fresh(); gb_apu_wr(0x12, 0xF3); gb_apu_wr(0x14, 0x80);
    steps(23); CHECK(chan(0).vol == 15, "period 3: unchanged after 23 steps: %d", chan(0).vol);
    steps(1); CHECK(chan(0).vol == 14, "period 3: 14 at step 24: %d", chan(0).vol);
    fresh(); gb_apu_wr(0x17, 0x09); gb_apu_wr(0x19, 0x80);
    CHECK(chan(1).vol == 0, "start volume 0: %d", chan(1).vol);
    steps(8); CHECK(chan(1).vol == 1, "an up envelope rises by 1 per tick: %d", chan(1).vol);
    steps(8 * 20); CHECK(chan(1).vol == 15, "an up envelope stops at 15: %d", chan(1).vol);
    fresh(); gb_apu_wr(0x12, 0xA0); gb_apu_wr(0x14, 0x80); gb_apu_wr(0x17, 0x30); gb_apu_wr(0x19, 0x80); gb_apu_wr(0x21, 0x80); gb_apu_wr(0x23, 0x80);
    CHECK(chan(0).vol == 10 && chan(1).vol == 3 && chan(3).vol == 8 && chan(3).on, "trigger volumes %d %d %d, noise on %d", chan(0).vol, chan(1).vol, chan(3).vol, chan(3).on);
    gb_apu_wr(0x11, 0x80); gb_apu_wr(0x16, 0xC0);
    CHECK(chan(0).duty == 2 && chan(1).duty == 3, "duty %d %d", chan(0).duty, chan(1).duty);
}

static void test_sweep(void) {
    /* The sweep behavior is from Pan Docs, Frequency Sweep. */
    fresh(); gb_apu_wr(0x10, 0x11); gb_apu_wr(0x12, 0xF0); gb_apu_wr(0x13, 0x00); gb_apu_wr(0x14, 0x81);
    CHECK(chan(0).freq == 0x100 && chan(0).on, "sweep start frequency %03X", chan(0).freq);
    steps(2); CHECK(chan(0).freq == 0x100, "no sweep before step 2: %03X", chan(0).freq);
    steps(1); CHECK(chan(0).freq == 0x180, "sweep at step 2: %03X", chan(0).freq);
    steps(4); CHECK(chan(0).freq == 0x240, "sweep at step 6: %03X", chan(0).freq);
    fresh(); gb_apu_wr(0x10, 0x11); gb_apu_wr(0x12, 0xF0); gb_apu_wr(0x13, 0x00); gb_apu_wr(0x14, 0x84);
    steps(3); CHECK(!chan(0).on, "sweep overflow switches the channel off");
}

static void test_pitch_and_wave(void) {
    gb_chan_t c;
    /* The pulse and wave frequency formulas are from Pan Docs, Audio Registers. */
    static const struct { int x, pulse, wave; } P[] = { { 1750, 440, 220 }, { 0, 64, 32 }, { 2047, 131072, 65536 }, { 1024, 128, 64 } };
    for (unsigned i = 0; i < sizeof P / sizeof P[0]; i++) {
        memset(&c, 0, sizeof c); c.freq = (uint16_t)P[i].x;
        int a = gb_sound_pitch_hz(0, &c), b = gb_sound_pitch_hz(1, &c), w = gb_sound_pitch_hz(2, &c);
        CHECK(a >= P[i].pulse - 1 && a <= P[i].pulse + 1 && b == a, "pulse x=%d: %d Hz, expected %d", P[i].x, a, P[i].pulse);
        CHECK(w >= P[i].wave - 1 && w <= P[i].wave + 1, "wave x=%d: %d Hz, expected %d", P[i].x, w, P[i].wave);
    }
    /* The noise shifts 14 and 15 are unused according to Pan Docs. */
    static const struct { int nr43, hz; } N[] = { { 0x73, 683 }, { 0x00, 524288 }, { 0x10, 262144 }, { 0xD1, 32 } };
    for (unsigned i = 0; i < sizeof N / sizeof N[0]; i++) {
        memset(&c, 0, sizeof c); c.nshift = (uint8_t)(N[i].nr43 >> 4); c.nwidth = (uint8_t)(N[i].nr43 >> 3 & 1); c.ndiv = (uint8_t)(N[i].nr43 & 7);
        int hz = gb_sound_pitch_hz(3, &c);
        CHECK(hz >= N[i].hz - 1 && hz <= N[i].hz + 1, "noise NR43=%02X: %d Hz, expected %d", N[i].nr43, hz, N[i].hz);
    }
    /* The wave output levels are from Pan Docs, NR32. */
    fresh(); gb_apu_wr(0x1A, 0x80); gb_apu_wr(0x1C, 0x20); gb_apu_wr(0x1E, 0x80);
    CHECK(chan(2).on && chan(2).vol == 15, "wave level 100%%: vol %d", chan(2).vol);
    gb_apu_wr(0x1C, 0x40); CHECK(chan(2).vol == 7, "wave level 50%%: vol %d", chan(2).vol);
    gb_apu_wr(0x1C, 0x60); CHECK(chan(2).vol == 3, "wave level 25%%: vol %d", chan(2).vol);
    gb_apu_wr(0x1C, 0x00); CHECK(chan(2).vol == 0, "wave level mute: vol %d", chan(2).vol);
}

static void test_sync(void) {
    fresh(); gb_apu_wr(0x12, 0xF0); gb_apu_wr(0x11, 0x3E); gb_apu_wr(0x14, 0xC0);
    gb_apu_sync(0x1FFF, 8); CHECK(chan(0).on, "no step before 8192 T-states");
    gb_apu_sync(0x2000, 8); CHECK(chan(0).on, "one step passed: length 2 -> 1");
    gb_apu_sync(0x6000, 8); CHECK(!chan(0).on, "two more steps (1 and 2, the length clock): off");
    fresh(); gb_apu_wr(0x12, 0xF1); gb_apu_wr(0x14, 0x80);
    gb_apu_sync(0xE000, 8); gb_apu_sync(0x0000, 8);
    CHECK(chan(0).vol == 14, "the lap of the counter keeps the steps: volume %d", chan(0).vol);
    fresh(); gb_apu_wr(0x12, 0xF1); gb_apu_wr(0x14, 0x80);
    int run = gb_apu_sync(5 * 0x2000, 2);
    CHECK(run == 2, "limit: %d steps run", run);
    run = gb_apu_sync(5 * 0x2000 + 0x2000, 8);
    CHECK(run == 1, "the counter moved on: the 3 skipped steps are not run later: %d", run);
}
static void test_registers(void) {
    fresh();
    gb_apu_wr(0x12, 0xF0); gb_apu_wr(0x14, 0x80);
    CHECK(gb_apu_rd(0x26) & 1, "channel 1 on after the trigger");
    gb_apu_wr(0x12, 0x00);
    CHECK(!(gb_apu_rd(0x26) & 1), "DAC off stops the channel");
    gb_apu_wr(0x14, 0x80);
    CHECK(!(gb_apu_rd(0x26) & 1), "a trigger with the DAC off does not start it");
    CHECK(gb_apu_rd(0x13) == 0xFF && gb_apu_rd(0x10) == 0x80, "write-only bits read as 1");
    gb_apu_wr(0x26, 0);
    CHECK((gb_apu_rd(0x26) & 0x80) == 0, "power off");
}

static void test_sound_layer(void) {
    gb_apu_init();
    tc_audio_reset(); gb_sound_reset();
    gb_apu_wr(0x25, 0xFF); gb_apu_wr(0x24, 0x77); gb_apu_wr(0x12, 0xF0); gb_apu_wr(0x11, 0x80); gb_apu_wr(0x13, 0xD6); gb_apu_wr(0x14, 0x86);
    gb_sound_frame();
    CHECK(gb_sound_starts == 1 && gb_sound_mismatch == 0, "one voice started: %d, mismatch %d", gb_sound_starts, gb_sound_mismatch);
    static int16_t buf[2205]; int peak = 0;
    tc_audio_render(buf, 2205);
    for (int i = 0; i < 2205; i++) peak = buf[i] > peak ? buf[i] : peak;
    CHECK(peak > 500, "the voice sounds: peak %d", peak);
    gb_apu_wr(0x12, 0x00); gb_sound_frame();
    tc_audio_render(buf, 2205); tc_audio_render(buf, 2205);
    peak = 0; for (int i = 0; i < 2205; i++) peak = buf[i] > peak ? buf[i] : peak;
    CHECK(peak == 0, "the voice is stopped when the DAC goes off: peak %d", peak);
    gb_apu_wr(0x21, 0xF0); gb_apu_wr(0x22, 0x33); gb_apu_wr(0x23, 0x80);
    gb_sound_frame();
    tc_audio_render(buf, 2205);
    peak = 0; for (int i = 0; i < 2205; i++) peak = buf[i] > peak ? buf[i] : peak;
    CHECK(gb_sound_starts == 2 && peak > 500, "a noise note starts a voice that sounds: starts %d, peak %d", gb_sound_starts, peak);
}

int main(void) {
    test_length(); test_envelope(); test_sweep(); test_pitch_and_wave(); test_sync(); test_registers(); test_sound_layer();
    printf("test_apu: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
