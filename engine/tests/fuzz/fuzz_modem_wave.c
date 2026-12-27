/* Fuzzes the audio receiver. Input: a flag byte (bit 0: 48 kHz, bits 1..3: chunk size), then int16 samples. */
#include <string.h>
#include "modem_rx.h"
#include "cart.h"
#include "fuzz.h"

void fuzz_one(const uint8_t *data, size_t len) {
    static const int piece[8] = { 4000, 8000, 1, 333, 7777, 768, 16000, 48000 };
    if (len < 3) return;
    const int flags = data[0], n = (int)((len - 1) / 2);
    int16_t *x = fuzz_alloc((size_t)n * 2, 2);
    memcpy(x, data + 1, (size_t)n * 2);
    FUZZ_CHECK(tc_modem_reset() == 0);
    for (int at = 0; at < n;) {
        int k = piece[flags >> 1 & 7];
        if (k == 1 && at > 500) k = 999;
        if (k > n - at) k = n - at;
        if (flags & 1) tc_modem_push48(x + at, k); else tc_modem_push16(x + at, k);
        at += k;
    }
    tc_modem_flush();
    tc_modem_st st;
    const uint8_t *p;
    uint32_t got;
    tc_modem_status(&st);
    FUZZ_CHECK(st.rank <= st.k);
    FUZZ_CHECK((tc_modem_result(&p, &got) == 0) == (st.done != 0));
    if (st.done) { tc_cart_info ci; uint8_t *c = fuzz_copy(p, got); tc_cart_parse(c, got, &ci); fuzz_free(c); }
    tc_modem_release();
    fuzz_free(x);
}
