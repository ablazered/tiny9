#include "modem_rx.h"
#include "modem_rx_int.h"
#include "modem_fec.h"
#include "modem_rlnc.h"
#include "arena.h"

#define CAP MRX_CAP
#define TRY 8000

#define buf (tc_mem.rx.buf)
#define rows (tc_mem.rx.rows)
#define raw (tc_mem.rx.raw)
#define rel (tc_mem.rx.rel)
static tc_rlnc rl;
static const uint8_t *cart;
static uint32_t cart_len;
static void (*trace)(uint32_t, int, int, int, uint32_t);

static struct {
    int32_t have, scan, pos, seg_len;   /* pos is the chirp peak of the current segment. */
    uint32_t base, total;
    uint8_t stage, pid, ng, done, have_rl;
    tc_seg_hdr hdr;
    tc_modem_st st;
} s;
enum { SEARCH, HEADER, BODY };
static uint8_t live;

static void clear(void) {
    memset(&s, 0, sizeof s);
    s.st.profile = 255;
    cart = 0;
    cart_len = 0;
}

/* Called when a cart launch makes the arena reclaim its memory. */
static void lost(void) {
    live = 0;
    clear();
    tc_dsp_forget();
    mrx_chirp_forget();
}

int tc_modem_reset(void) {
    if (!live && tc_arena_lend(lost)) return -1;
    live = 1;
    tc_dsp_init();
    tc_dec_reset();
    tc_gf_init();
    clear();
    return 0;
}

void tc_modem_release(void) {
    tc_arena_return();
    lost();
}

int tc_modem_live(void) { return live; }

void tc_modem_trace(void (*f)(uint32_t, int, int, int, uint32_t)) { trace = f; }

static void drop(int32_t n) {
    if (n <= 0) return;
    if (n > s.have) n = s.have;
    memmove(buf, buf + n, (size_t)(s.have - n) * sizeof buf[0]);
    s.have -= n; s.scan -= n; s.pos -= n; s.base += (uint32_t)n;
    if (s.scan < 0) s.scan = 0;
}

static void segment(void) {
    int pc = s.hdr.pc, np = s.hdr.np, pl = tc_pkt_len(pc);
    uint32_t mask = 0;
    mrx_demod(s.pid, buf, s.pos, s.ng, raw, rel);
    for (int i = 0; i < np; i++) {
        tc_pkt pk;
        if (tc_pkt_decode(raw + i * pl, pc, rel + i * pl, &pk) < 0) { s.st.pk_bad++; continue; }
        if (!s.have_rl) {
            if (tc_rlnc_init(&rl, &pk, rows, MRX_ROWS) < 0) { s.st.pk_bad++; continue; }
            s.have_rl = 1;
        } else if (!tc_rlnc_matches(&rl, &pk)) { s.st.pk_bad++; continue; }
        s.st.pk_ok++;
        mask |= 1u << i;
        if (tc_rlnc_add(&rl, pk.idx, pk.data) < rl.k) continue;
        if (tc_rlnc_finish(&rl, &cart, &cart_len) == 0) { s.done = 1; break; }
        s.have_rl = 0;                      /* A wrong packet passed its CRC-16, so the object fails its CRC-32. Decoding restarts with the following packets. */
    }
    if (trace) trace(s.base + (uint32_t)s.pos, pc, np, s.hdr.segno, mask);
    if (s.done) return;
    if (mask) s.st.segs_ok++; else s.st.segs_bad++;
}

static void skip_chirp(void) { s.scan = s.pos + TC_CHIRP_N; s.stage = SEARCH; }

static void process(int final) {
    while (!s.done) {
        if (s.stage == SEARCH) {
            mrx_cand c;
            int r = mrx_chirp_search(buf + s.scan, s.have - s.scan, final, &c);
            if (r < 0) return;
            if (r == 0) {
                if (s.have - TC_CHIRP_N > s.scan) s.scan = s.have - TC_CHIRP_N;
                drop(s.scan);
                return;
            }
            s.pos = s.scan + c.pos; s.pid = c.pid; s.stage = HEADER;
        }
        if (s.stage == HEADER) {
            int r = mrx_header(s.pid, buf, s.have, s.pos, &s.hdr);
            if (r < 0 && !final) return;
            if (r != 0) { if (r > 0) s.st.segs_bad++; skip_chirp(); continue; }
            s.st.profile = s.pid;
            s.ng = (uint8_t)tc_seg_groups(s.pid, s.hdr.pc, s.hdr.np);
            s.seg_len = mrx_seg_samples(s.pid, s.ng);
            if (s.ng * 6 * mrx_profile(s.pid)->bsym > MRX_SEG_BYTES || s.pos + s.seg_len + TRY > CAP) {
                s.st.segs_bad++; skip_chirp(); continue;
            }
            s.stage = BODY;
        }
        if (s.have < s.pos + s.seg_len) {
            if (!final) return;
            skip_chirp(); continue;
        }
        segment();
        s.scan = s.pos + s.seg_len - TC_CHIRP_N / 2;
        s.stage = SEARCH;
        drop(s.scan);
    }
}

void tc_modem_push16(const int16_t *in, int n) {
    while (live && n > 0 && !s.done) {
        int take = TRY - (int)(s.total % TRY);
        if (take > n) take = n;
        if (take > CAP - s.have) take = CAP - s.have;
        if (take <= 0) {                                   /* Unreachable because every stage keeps free space in the buffer. The fallback restarts the search. */
            s.stage = SEARCH; s.scan = s.have - TC_CHIRP_N; drop(s.scan);
            continue;
        }
        memcpy(buf + s.have, in, (size_t)take * sizeof buf[0]);
        s.have += take; s.total += (uint32_t)take; in += take; n -= take;
        if (s.total % TRY == 0) process(0);
    }
}

void tc_modem_push48(const int16_t *in, int n) {
    int16_t out[256];
    while (n > 0) {
        int c = n < 768 ? n : 768;
        tc_modem_push16(out, tc_dec_run(in, c, out));
        in += c; n -= c;
    }
}

/* The 61-tap decimator holds back the last 30 input samples. Silence flushes them. Without the flush, the last packets are cut off. */
void tc_modem_flush(void) {
    if (!live || s.done) return;
    const int16_t silence[30] = {0};
    int16_t out[10];
    tc_modem_push16(out, tc_dec_run(silence, 30, out));
    process(1);
}

void tc_modem_status(tc_modem_st *st) {
    *st = s.st;
    st->state = s.done ? TC_MODEM_DONE : s.stage == SEARCH ? TC_MODEM_SEARCH : TC_MODEM_SEGMENT;
    st->done = s.done;
    st->samples = s.total;
    st->rank = s.have_rl ? rl.rank : 0;
    st->k = s.have_rl ? rl.k : 0;
}

int tc_modem_result(const uint8_t **p, uint32_t *len) {
    if (!s.done) return -1;
    *p = cart; *len = cart_len;
    return 0;
}
