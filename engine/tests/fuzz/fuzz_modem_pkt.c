/* Fuzzer for the audio receiver state machine and packets. Input: byte n, a script of n * 8 bytes, then the object bytes. */
#include <string.h>
#include "modem_rx.h"
#include "modem_rx_int.h"
#include "modem_fec.h"
#include "arena.h"
#include "cart.h"
#include "tc.h"
#include "fuzz.h"

static const uint8_t *in, *end, *obj;
static uint32_t obj_len;
static int over;
static const int16_t *samples;
static uint32_t have;
static tc_seg_hdr now_hdr;
static uint16_t run;

static uint8_t next(void) { if (in < end) return *in++; over = 1; return 0; }
static uint32_t next16(void) { uint32_t a = next(); return a | (uint32_t)next() << 8; }

int __wrap_mrx_chirp_search(const int16_t *buf, int len, int final, mrx_cand *c);
int __wrap_mrx_chirp_search(const int16_t *buf, int len, int final, mrx_cand *c) {
    (void)final;
    FUZZ_CHECK(len >= 0 && len <= MRX_CAP);
    if (buf >= samples) FUZZ_CHECK((uint32_t)(buf - samples) + (uint32_t)len <= MRX_CAP);
    if (len <= TC_CHIRP_N || over) return 0;
    uint32_t v = next16();
    if (v % 16 == 15) return final ? 0 : -1;
    c->pid = v & 1;
    c->pos = (int32_t)((v >> 1) * 7u % (uint32_t)(len - TC_CHIRP_N + 1));
    return 1;
}

int __wrap_mrx_header(int pid, const int16_t *buf, int len, int32_t pos, tc_seg_hdr *h);
int __wrap_mrx_header(int pid, const int16_t *buf, int len, int32_t pos, tc_seg_hdr *h) {
    FUZZ_CHECK(buf == samples && pos >= 0 && len <= MRX_CAP);
    if (len < pos + TC_CHIRP_N + 2 * mrx_profile(pid)->sym) return -1;
    uint8_t w[3] = { (uint8_t)((next() & 0x7e) | pid << 7), next(), 0 };
    w[2] = tc_crc8(w, 2);
    if (w[1] == 0xEE) w[2] ^= 1;
    if (tc_seg_hdr_parse(w, h) < 0 || h->profile != pid) return 1;
    now_hdr = *h;
    return 0;
}

static void seal(uint8_t *cw, int pc) {
    const int m = TC_PKT_HDR + tc_pkt_dl(pc), n = tc_pkt_len(pc), p = tc_pkt_parity(pc);
    uint8_t er[TC_RS_PMAX];
    uint16_t c = tc_crc16(cw, (uint32_t)m);
    cw[m] = (uint8_t)c; cw[m + 1] = (uint8_t)(c >> 8);
    for (int i = 0; i < p; i++) { cw[n - p + i] = 0; er[i] = (uint8_t)(n - p + i); }
    FUZZ_CHECK(tc_rs_decode(cw, n, p, er, p) >= 0);
}

void __wrap_mrx_demod(int pid, const int16_t *buf, int32_t pos, int ng, uint8_t *raw, uint8_t *rel);
void __wrap_mrx_demod(int pid, const int16_t *buf, int32_t pos, int ng, uint8_t *raw, uint8_t *rel) {
    const int bytes = ng * 6 * mrx_profile(pid)->bsym, pc = now_hdr.pc, pl = tc_pkt_len(pc), dl = tc_pkt_dl(pc);
    FUZZ_CHECK(buf == samples && pos >= 0 && ng >= 1 && bytes <= MRX_SEG_BYTES);
    FUZZ_CHECK((uint32_t)(pos + mrx_seg_samples(pid, ng)) <= have);
    FUZZ_CHECK(now_hdr.np * pl <= bytes);
    memset(raw, 0, (size_t)bytes);
    memset(rel, 200, (size_t)bytes);
    for (int i = 0; i < now_hdr.np; i++) {
        uint8_t *cw = raw + i * pl, kind = next();
        const uint32_t k = (obj_len + (uint32_t)dl - 1) / (uint32_t)dl;
        if (over) return;
        if ((kind & 3) == 3) { for (int b = 0; b < pl; b++) cw[b] = (uint8_t)(kind * (b + 1)); continue; }
        uint32_t f[4] = { 0x1234, k, run++, obj_len };
        if (kind & 4) f[2] = run = (uint16_t)next16();
        if (kind & 8) { int at = next() & 3; f[at] = next16(); if (at == 3 && (kind & 1)) f[1] = (f[3] + (uint32_t)dl - 1) / (uint32_t)dl; }
        cw[0] = (uint8_t)f[0]; cw[1] = (uint8_t)(f[0] >> 8); cw[2] = (uint8_t)f[1]; cw[3] = (uint8_t)(f[1] >> 8); cw[4] = (uint8_t)f[2]; cw[5] = (uint8_t)(f[2] >> 8);
        cw[6] = (uint8_t)f[3]; cw[7] = (uint8_t)(f[3] >> 8); cw[8] = (uint8_t)(f[3] >> 16);
        if (f[2] < k) { uint32_t at = f[2] * (uint32_t)dl, m = obj_len - at < (uint32_t)dl ? obj_len - at : (uint32_t)dl; memcpy(cw + TC_PKT_HDR, obj + at, m); }
        else {
            tc_pcg g;
            tc_pcg_seed(&g, (uint64_t)(uint16_t)f[0] << 16 | (uint16_t)f[2], 54u);
            for (uint32_t j = 0; j < k; j++) {
                const uint8_t co = (uint8_t)tc_pcg_next(&g);
                const uint32_t at = j * (uint32_t)dl, m = obj_len - at < (uint32_t)dl ? obj_len - at : (uint32_t)dl;
                for (uint32_t b = 0; b < m; b++) cw[TC_PKT_HDR + b] ^= tc_gf_mul(co, obj[at + b]);
            }
        }
        seal(cw, pc);
        if (kind & 16) for (int e = next() & 63; e > 0; e--) { int at = next() % pl; cw[at] ^= (uint8_t)(e * 37 + 1); if (kind & 32) rel[i * pl + at] = 0; }
    }
}

void fuzz_one(const uint8_t *data, size_t len) {
    static const int16_t quiet[8000];
    static uint8_t object[70000];
    if (len < 1) return;
    in = data + 1;
    end = in + ((size_t)data[0] * 8 < len - 1 ? (size_t)data[0] * 8 : len - 1);
    over = 0;
    obj_len = (uint32_t)(data + len - end);
    if (obj_len > sizeof object - 4) obj_len = sizeof object - 4;
    memcpy(object, end, obj_len);
    uint32_t c = tc_crc32_update(0, object, obj_len);
    for (int i = 0; i < 4; i++) object[obj_len + (uint32_t)i] = (uint8_t)(c >> 8 * i);
    obj = object;
    obj_len += 4;
    have = 0;
    run = 0;
    FUZZ_CHECK(tc_modem_reset() == 0);
    samples = tc_mem.rx.buf;
    for (int i = 0; i < 400 && !over; i++) {
        have = have + 8000 > MRX_CAP ? MRX_CAP : have + 8000;
        tc_modem_push16(quiet, 8000);
    }
    tc_modem_flush();
    tc_modem_st st;
    const uint8_t *p;
    uint32_t got;
    tc_modem_status(&st);
    FUZZ_CHECK(st.done ? st.rank == st.k : !st.k || st.rank < st.k);
    FUZZ_CHECK((tc_modem_result(&p, &got) == 0) == (st.done != 0));
    if (st.done) {
        FUZZ_CHECK(p == tc_mem.rx.rows && got <= MRX_ROWS);
        uint8_t *cart = fuzz_copy(p, got);
        tc_cart_info ci;
        tc_cart_parse(cart, got, &ci);
        fuzz_free(cart);
    }
    tc_modem_release();
}
