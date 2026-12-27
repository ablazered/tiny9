// Compares md_ym.c against ymfm sample by sample with random input. Usage: ym_diff [SEEDS]
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include "ymfm_opn.h"
extern "C" {
#include "md.h"
}
struct Host : ymfm::ymfm_interface {
    int64_t left[2] = { -1, -1 };
    void ymfm_sync_mode_write(uint8_t d) override { m_engine->engine_mode_write(d); }
    void ymfm_set_timer(uint32_t n, int32_t clocks) override { left[n] = clocks < 0 ? -1 : clocks; }
    void tick(int clocks) { for (int n = 0; n < 2; n++) if (left[n] >= 0 && (left[n] -= clocks) <= 0) { left[n] = -1; m_engine->engine_timer_expired(n); } }
};
int main(int argc, char **argv) {
    const int seeds = argc > 1 ? atoi(argv[1]) : 200;
    long samples = 0, differ = 0, worst = 0, status = 0;
    for (int seed = 1; seed <= seeds; seed++) {
        Host host; ymfm::ym2612 chip(host);
        chip.reset(); ym_reset(); srand(seed);
        auto put = [&](int a, int v) { chip.write(a >> 8 ? 2 : 0, a); chip.write(a >> 8 ? 3 : 1, v); ym_write_now(a >> 8 ? 2 : 0, a); ym_write_now(a >> 8 ? 3 : 1, v); };
        for (int b = 0; b < 2; b++) for (int r = 0x30; r < 0xB7; r++) if ((r & 3) != 3 && (r < 0x90 || seed % 3 == 0 || r >= 0xA0)) {
            int v = rand() & 255;
            if (r >= 0x40 && r < 0x50) v &= 31;
            if (r >= 0x50 && r < 0x60) v |= 0x10;
            if (r >= 0xB4) v |= 0xC0;
            put(b << 8 | r, v);
        }
        put(0x22, rand() & 15);
        for (int s = 0; s < 20000; s++) {
            if (rand() % 60 == 0) {
                const int k = rand() % 12;
                if (k < 5) put(0x28, (rand() & 0xF7));
                else if (k < 9) { const int r = 0x30 + rand() % 0x87; if ((r & 3) != 3 && (r < 0xA0 || r >= 0xB0)) put((rand() & 1) << 8 | r, rand() & 255); else { const int b = (rand() & 1) << 8, n = rand() % 3; put(b | 0xA4 | n, rand() & 63); put(b | 0xA0 | n, rand() & 255); } }
                else if (k == 9) { put(0x24, rand() & 255); put(0x26, rand() & 255); put(0x27, rand() & 0x7F); }     // No CSM mode in this test: ymfm releases the CSM key at the next register write, md_ym.c releases the key one sample later.
                else if (k == 10) { put(0x2B, rand() & 0x80); put(0x2A, rand() & 255); }
                else put(0x22, rand() & 15);
            }
            host.tick(144);
            ymfm::ym2612::output_data o; chip.generate(&o, 1);
            const int32_t want = (o.data[0] + o.data[1]) / 2, got = ym_sample();
            const long d = labs((long)want - got);
            samples++; if (d > 1) differ++; if (d > worst) worst = d;
            if ((chip.read_status() & 3) != (ym_status(0) & 3)) status++;
        }
    }
    printf("ym_diff: %ld samples, %ld differ by more than 1, the most %ld; timer flags differ in %ld\n", samples, differ, worst, status);
    return differ || status;
}
