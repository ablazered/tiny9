/* Module reading that follows the loaders of ibxm (third_party/ibxm/ibxm.c, BSD-3, Martin Cameron). */
#include "mus_mod.h"

static const char *err = "";
const char *mm_error(void) { return err; }

static unsigned rd8(const mm_module *m, uint32_t o) { return o < m->len ? m->b[o] : 0; }
static unsigned rd16(const mm_module *m, uint32_t o) { return rd8(m, o) | rd8(m, o + 1) << 8; }
static unsigned rd16be(const mm_module *m, uint32_t o) { return rd8(m, o) << 8 | rd8(m, o + 1); }
static uint32_t rd32(const mm_module *m, uint32_t o) { return rd16(m, o) | (uint32_t)rd16(m, o + 2) << 16; }
static int same(const mm_module *m, uint32_t o, const char *s) { for (; *s; s++, o++) if (rd8(m, o) != (uint8_t)*s) return 0; return 1; }
static void zero(void *d, unsigned n) { uint8_t *p = d; while (n--) *p++ = 0; }

static void ascii(const mm_module *m, uint32_t o, int n, char *out) {
    int i, end = 0;
    for (i = 0; i < n && i < MM_NAME; i++) {
        unsigned c = rd8(m, o + (uint32_t)i);
        out[i] = c >= 32 && c < 127 ? (char)c : ' ';
        if (out[i] != ' ') end = i + 1;
    }
    out[end] = 0;
}
static void copy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap - 1) { d[i] = s[i]; i++; } d[i] = 0; }

static int open_xm(mm_module *m) {
    if (rd16(m, 58) != 0x0104) { err = "XM format version must be 0x0104"; return -1; }
    ascii(m, 17, 20, m->title);
    ascii(m, 38, 20, m->tracker);
    uint32_t off = 60 + rd32(m, 60);
    m->seq_len = (int)rd16(m, 64);
    m->channels = (int)rd16(m, 68);
    m->patterns = (int)rd16(m, 70);
    m->instruments = (int)rd16(m, 72);
    m->speed = (int)rd16(m, 76);
    m->tempo = (int)rd16(m, 78);
    if (m->seq_len > MM_SEQ_MAX || m->patterns > MM_PAT_MAX) { err = "more than 256 orders or patterns"; return -1; }
    for (int i = 0; i < m->seq_len; i++) { unsigned e = rd8(m, 80 + (uint32_t)i); m->seq[i] = (uint8_t)(e < (unsigned)m->patterns ? e : 0); }
    for (int p = 0; p < m->patterns; p++) {
        if (rd8(m, off + 4)) { err = "unknown XM pattern packing"; return -1; }
        unsigned rows = rd16(m, off + 5), bytes = rd16(m, off + 7);
        if (rows > MM_ROWS_MAX) { err = "more than 256 rows in a pattern"; return -1; }
        m->pat_rows[p] = (uint16_t)(rows < 1 ? 1 : rows);
        off += rd32(m, off);
        m->pat_off[p] = off;
        m->pat_bytes[p] = (uint16_t)bytes;
        off += bytes;
    }
    for (int i = 1; i <= m->instruments && i <= MM_INS_MAX; i++) {
        ascii(m, off + 4, 22, m->ins_name[i]);
        unsigned ns = rd16(m, off + 27);
        off += rd32(m, off);
        uint32_t head = off, data = 0;
        off += ns * 40;
        for (unsigned s = 0; s < ns; s++) {
            if (s == 0) m->ins_vol[i] = (uint8_t)rd8(m, head + 12);
            data += rd32(m, head + s * 40);
        }
        off += data;
    }
    return 0;
}

static int open_s3m(mm_module *m) {
    ascii(m, 0, 28, m->title);
    copy(m->tracker, "Scream Tracker 3", sizeof m->tracker);
    m->seq_len = (int)rd16(m, 32);
    m->instruments = (int)rd16(m, 34);
    m->patterns = (int)rd16(m, 36);
    m->speed = (int)rd8(m, 49);
    m->tempo = (int)rd8(m, 50);
    if (m->seq_len > MM_SEQ_MAX || m->patterns > MM_PAT_MAX) { err = "more than 256 orders or patterns"; return -1; }
    for (int i = 0; i < 32; i++) m->s3m_map[i] = (uint8_t)(rd8(m, 64 + (uint32_t)i) < 16 ? m->channels++ : 255);
    for (int i = 0; i < m->seq_len; i++) m->seq[i] = (uint8_t)rd8(m, 96 + (uint32_t)i);
    while (m->seq_len > 0 && m->seq[m->seq_len - 1] >= m->patterns) m->seq_len--;   /* End markers (254, 255) are dropped at the end of the sequence only */
    uint32_t para = 96 + (uint32_t)rd16(m, 32);
    for (int i = 1; i <= m->instruments; i++, para += 2) {
        uint32_t io = rd16(m, para) << 4;
        if (i > MM_INS_MAX) continue;
        ascii(m, io + 48, 28, m->ins_name[i]);
        if (rd8(m, io) == 1 && rd16(m, io + 76) == 0x4353) m->ins_vol[i] = (uint8_t)rd8(m, io + 28);
    }
    for (int p = 0; p < m->patterns; p++, para += 2) { m->pat_off[p] = (rd16(m, para) << 4) + 2; m->pat_rows[p] = 64; }
    return 0;
}

static int open_mod(mm_module *m) {
    ascii(m, 0, 20, m->title);
    m->seq_len = (int)(rd8(m, 950) & 0x7F);
    for (int i = 0; i < 128; i++) { m->seq[i] = (uint8_t)(rd8(m, 952 + (uint32_t)i) & 0x7F); if (m->seq[i] >= m->patterns) m->patterns = m->seq[i] + 1; }
    switch (rd16be(m, 1082)) {
    case 0x4b2e: case 0x4b21: case 0x5434: m->channels = 4; break;
    case 0x484e: m->channels = (int)rd8(m, 1080) - 48; break;
    case 0x4348: m->channels = ((int)rd8(m, 1080) - 48) * 10 + (int)rd8(m, 1081) - 48; break;
    default: err = "MOD format not recognized"; return -1;
    }
    ascii(m, 1080, 4, m->tracker);
    m->speed = 6; m->tempo = 125; m->instruments = 31;
    for (int i = 1; i <= 31; i++) {
        ascii(m, (uint32_t)i * 30 - 10, 22, m->ins_name[i]);
        unsigned v = rd8(m, (uint32_t)i * 30 + 15) & 0x7F;
        m->ins_vol[i] = (uint8_t)(v > 64 ? 64 : v);
    }
    for (int p = 0; p < m->patterns; p++) { m->pat_off[p] = 1084 + (uint32_t)p * (uint32_t)m->channels * 256; m->pat_rows[p] = 64; }
    return 0;
}

int mm_open(mm_module *m, const uint8_t *b, uint32_t len) {
    zero(m, sizeof *m);
    m->b = b; m->len = len;
    int r;
    if (same(m, 0, "Extended Module:")) { m->format = MM_XM; r = open_xm(m); }
    else if (same(m, 44, "SCRM")) { m->format = MM_S3M; r = open_s3m(m); }
    else { m->format = MM_MOD; r = open_mod(m); }
    if (r) return r;
    if (m->channels < 1 || m->patterns < 1 || m->seq_len < 1) { err = "invalid module file"; return -1; }
    if (m->channels > MM_CH_MAX) { err = "more than 32 channels"; return -1; }
    return 0;
}

/* MOD periods to keys: ibxm's key = round(-12 log2(4 period / 29021)). */
static uint32_t mod_edge[122];   /* mod_edge[k]: 4 * period * 65536 at key k - 1/2 */
static void mod_edges(void) {
    if (mod_edge[0]) return;
    double t = 29021.0 * 65536.0 * 1.0293022366434921;
    for (int k = 0; k < 122; k++) { mod_edge[k] = (uint32_t)t; t *= 0.94387431268169353; }
}
static int mod_key(unsigned period4) {
    if (period4 < 112 || period4 > 6848) return 0;
    mod_edges();
    uint32_t p = period4 << 16;
    int k = 0;
    while (k < 121 && p < mod_edge[k + 1]) k++;
    return k;
}

static int pattern_mod(const mm_module *m, int p, mm_cell *out) {
    uint32_t o = m->pat_off[p];
    for (int i = 0; i < 64 * m->channels; i++, o += 4) {
        mm_cell *c = &out[i];
        unsigned b0 = rd8(m, o), b2 = rd8(m, o + 2), fx = b2 & 0x0F, param = rd8(m, o + 3);
        c->key = (uint8_t)mod_key(((b0 & 0xF) << 8 | rd8(m, o + 1)) * 4);
        c->ins = (uint8_t)((b2 & 0xF0) >> 4 | (b0 & 0x10));
        c->vol = 0;
        if (param == 0 && (fx < 3 || fx == 0xA)) fx = 0;
        if (param == 0 && (fx == 5 || fx == 6)) fx -= 2;
        if (fx == 8) { if (m->channels == 4) fx = param = 0; else param = param > 128 ? 255 : (param * 255) >> 7; }
        c->fx = (uint8_t)fx; c->param = (uint8_t)param;
    }
    return 64;
}

static int pattern_xm(const mm_module *m, int p, mm_cell *out) {
    int rows = m->pat_rows[p], n = rows * m->channels;
    uint32_t o = m->pat_off[p];
    zero(out, (unsigned)n * sizeof *out);
    if (!m->pat_bytes[p]) return rows;
    for (int i = 0; i < n; i++) {
        unsigned flags = rd8(m, o), fxc, fxp;
        if (!(flags & 0x80)) flags = 0x1F; else o++;
        mm_cell *c = &out[i];
        c->key = (uint8_t)(flags & 1 ? rd8(m, o++) : 0);
        c->ins = (uint8_t)(flags & 2 ? rd8(m, o++) : 0);
        c->vol = (uint8_t)(flags & 4 ? rd8(m, o++) : 0);
        fxc = flags & 8 ? rd8(m, o++) : 0;
        fxp = flags & 16 ? rd8(m, o++) : 0;
        if (fxc >= 0x40) fxc = fxp = 0;
        c->fx = (uint8_t)fxc; c->param = (uint8_t)fxp;
    }
    return rows;
}

static int pattern_s3m(const mm_module *m, int p, mm_cell *out) {
    uint32_t o = m->pat_off[p];
    zero(out, 64u * (unsigned)m->channels * sizeof *out);
    for (int row = 0; row < 64 && o < m->len;) {
        unsigned t = rd8(m, o++), key = 0, ins = 0, vol = 0, fx = 0, param = 0;
        if (!t) { row++; continue; }
        if (t & 0x20) {
            key = rd8(m, o++); ins = rd8(m, o++);
            if (key < 0xFE) key = (key >> 4) * 12 + (key & 0xF) + 1; else if (key == 0xFF) key = 0;
        }
        if (t & 0x40) { vol = (rd8(m, o++) & 0x7F) + 0x10; if (vol > 0x50) vol = 0; }
        if (t & 0x80) { fx = rd8(m, o++); param = rd8(m, o++); if (fx < 1 || fx >= 0x40) fx = param = 0; else fx += 0x80; }
        unsigned ch = m->s3m_map[t & 0x1F];
        if (ch != 255) { mm_cell *c = &out[row * m->channels + (int)ch]; c->key = (uint8_t)key; c->ins = (uint8_t)ins; c->vol = (uint8_t)vol; c->fx = (uint8_t)fx; c->param = (uint8_t)param; }
    }
    return 64;
}

int mm_pattern(const mm_module *m, int p, mm_cell *out) {
    if (p < 0 || p >= m->patterns) { zero(out, 64u * (unsigned)m->channels * sizeof *out); return 64; }
    return m->format == MM_XM ? pattern_xm(m, p, out) : m->format == MM_S3M ? pattern_s3m(m, p, out) : pattern_mod(m, p, out);
}

static const char HEX[] = "0123456789ABCDEF", B36[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
void mm_text_key(int key, char *o) {
    static const char N[] = "C-C#D-D#E-F-F#G-G#A-A#B-";
    if (key == MM_KEY_OFF) { o[0] = o[1] = o[2] = '='; return; }
    if (key == MM_KEY_CUT) { o[0] = o[1] = o[2] = '^'; return; }
    if (key < 1 || key > 120) { o[0] = o[1] = o[2] = '.'; return; }
    int k = key - 1;
    o[0] = N[k % 12 * 2]; o[1] = N[k % 12 * 2 + 1]; o[2] = (char)('0' + k / 12);
}
void mm_text_ins(int ins, char *o) {
    if (!ins) { o[0] = o[1] = '.'; return; }
    o[0] = ins >= 100 ? HEX[ins / 16] : (char)('0' + ins / 10); o[1] = ins >= 100 ? HEX[ins % 16] : (char)('0' + ins % 10);
}
void mm_text_vol(int vol, char *o) {
    static const char FX[] = "-+dusvp<>m";    /* XM volume column 0x60..0xF0: slide down, up, fine down, fine up, vibrato speed, vibrato, panning, pan slide left, right, tone porta */
    if (vol >= 0x10 && vol <= 0x50) { o[0] = HEX[(vol - 0x10) >> 4]; o[1] = HEX[(vol - 0x10) & 15]; return; }
    if (vol >= 0x60) { o[0] = FX[(vol >> 4) - 6]; o[1] = HEX[vol & 15]; return; }
    o[0] = o[1] = '.';
}
void mm_text_fx(const mm_module *m, int fx, int param, char *o) {
    if (!fx && !param) { o[0] = o[1] = o[2] = '.'; return; }
    o[0] = m->format == MM_S3M ? (fx >= 0x81 && fx <= 0x9A ? (char)('A' + fx - 0x81) : '?') : B36[fx < 36 ? fx : 35];
    o[1] = HEX[param >> 4]; o[2] = HEX[param & 15];
}
