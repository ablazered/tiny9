/* QR Code encoder. Written from ISO/IEC 18004 and the layout described in Project Nayuki's QR Code generator (MIT, https://www.nayuki.io/page/qr-code-generator-library), whose Reed-Solomon divisor, zigzag placement and penalty score algorithm this follows. No code is copied. */

enum { QR_MAX_SIDE = 29 };
static const struct { uint8_t data, ec; } qr_ver[3] = { { 16, 10 }, { 28, 16 }, { 44, 26 } };      /* data and error correction codewords of versions 1..3 at level M */

static uint8_t qr_mul(uint8_t a, uint8_t b) {          /* multiplication in GF(256) with the polynomial 0x11D */
    uint8_t r = 0;
    for (; b; b >>= 1) { if (b & 1) r ^= a; a = (uint8_t)((a << 1) ^ ((a & 0x80) ? 0x1D : 0)); }
    return r;
}

static void qr_ecc(const uint8_t *data, int n, int ec, uint8_t *out) {
    uint8_t div[26] = { 0 };
    div[ec - 1] = 1;
    for (int i = 0, root = 1; i < ec; i++, root = qr_mul((uint8_t)root, 2))
        for (int j = 0; j < ec; j++) { div[j] = qr_mul(div[j], (uint8_t)root); if (j + 1 < ec) div[j] ^= div[j + 1]; }
    memset(out, 0, (size_t)ec);
    for (int i = 0; i < n; i++) {
        uint8_t f = data[i] ^ out[0];
        for (int j = 0; j + 1 < ec; j++) out[j] = out[j + 1];
        out[ec - 1] = 0;
        for (int j = 0; j < ec; j++) out[j] ^= qr_mul(div[j], f);
    }
}

static int qr_is_function(int side, int x, int y) {
    if ((x < 9 && y < 9) || (x >= side - 8 && y < 9) || (x < 9 && y >= side - 8) || x == 6 || y == 6) return 1;
    return side > 21 && x >= side - 9 && x <= side - 5 && y >= side - 9 && y <= side - 5;
}

static int qr_mask_bit(int m, int x, int y) {
    switch (m) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

static void qr_format(uint8_t *mod, int side, int mask) {      /* Format information. Level M is 00, so the 5 data bits equal the mask number. */
    int rem = mask;
    for (int i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    int bits = ((mask << 10) | rem) ^ 0x5412;
#define QB(i) (uint8_t)((bits >> (i)) & 1)
    for (int i = 0; i <= 5; i++) mod[i * side + 8] = QB(i);
    mod[7 * side + 8] = QB(6);
    mod[8 * side + 8] = QB(7);
    mod[8 * side + 7] = QB(8);
    for (int i = 9; i < 15; i++) mod[8 * side + 14 - i] = QB(i);
    for (int i = 0; i < 8; i++) mod[8 * side + side - 1 - i] = QB(i);
    for (int i = 8; i < 15; i++) mod[(side - 15 + i) * side + 8] = QB(i);
    mod[(side - 8) * side + 8] = 1;
#undef QB
}

static int qr_penalty(const uint8_t *mod, int side) {
    int score = 0, dark = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int a = 0; a < side; a++) {
            int run = 1;
            for (int b = 0; b < side; b++) {
                const uint8_t v = pass ? mod[b * side + a] : mod[a * side + b];
                if (b && v == (pass ? mod[(b - 1) * side + a] : mod[a * side + b - 1])) { run++; if (run == 5) score += 3; else if (run > 5) score++; }
                else run = 1;
                if (!pass) dark += v;
                if (b + 11 <= side) {
                    static const uint8_t p1[11] = { 1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0 }, p2[11] = { 0, 0, 0, 0, 1, 0, 1, 1, 1, 0, 1 };
                    int m1 = 1, m2 = 1;
                    for (int k = 0; k < 11; k++) { const uint8_t w = pass ? mod[(b + k) * side + a] : mod[a * side + b + k]; m1 &= w == p1[k]; m2 &= w == p2[k]; }
                    score += 40 * (m1 + m2);
                }
            }
        }
    for (int y = 0; y + 1 < side; y++)
        for (int x = 0; x + 1 < side; x++) {
            const uint8_t v = mod[y * side + x];
            if (v == mod[y * side + x + 1] && v == mod[(y + 1) * side + x] && v == mod[(y + 1) * side + x + 1]) score += 3;
        }
    const int total = side * side;
    return score + ((dark * 20 - total * 10 < 0 ? total * 10 - dark * 20 : dark * 20 - total * 10) + total - 1) / total * 10 - 10;
}

/* Writes one byte per module (1 = dark), row by row. Returns the side (21, 25 or 29), or 0 if the text is too long or cap < side squared. */
int tc_qr_encode(const char *text, uint8_t *modules, int cap) {
    int n = 0;
    while (text[n]) n++;
    int v = 0;
    while (v < 3 && n > qr_ver[v].data - 2) v++;
    if (v == 3) return 0;
    const int side = 21 + 4 * v;
    if (cap < side * side) return 0;
    const int nd = qr_ver[v].data, ne = qr_ver[v].ec;
    uint8_t cw[70] = { 0 };
    int bit = 0;
#define QPUT(val, len) for (int k_ = (len) - 1; k_ >= 0; k_--, bit++) cw[bit >> 3] |= (uint8_t)((((val) >> k_) & 1) << (7 - (bit & 7)))
    QPUT(4, 4);
    QPUT(n, 8);
    for (int i = 0; i < n; i++) QPUT((uint8_t)text[i], 8);
#undef QPUT
    for (int pad = 0xEC, i = (bit + 7) / 8; i < nd; i++, pad ^= 0xEC ^ 0x11) cw[i] = (uint8_t)pad;      /* The zero bits after the data are the terminator. */
    qr_ecc(cw, nd, ne, cw + nd);
    uint8_t *m = modules;
    memset(m, 0, (size_t)side * (size_t)side);
    for (int c = 0; c < 3; c++) {
        const int ox = c == 1 ? side - 7 : 0, oy = c == 2 ? side - 7 : 0;
        for (int y = 0; y < 7; y++)
            for (int x = 0; x < 7; x++) { const int d = (x < 3 ? 3 - x : x - 3) > (y < 3 ? 3 - y : y - 3) ? (x < 3 ? 3 - x : x - 3) : (y < 3 ? 3 - y : y - 3); m[(oy + y) * side + ox + x] = d != 2; }
    }
    for (int i = 8; i < side - 8; i++) { m[6 * side + i] = (uint8_t)(i % 2 == 0); m[i * side + 6] = (uint8_t)(i % 2 == 0); }
    if (side > 21)
        for (int y = -2; y <= 2; y++)
            for (int x = -2; x <= 2; x++) m[(side - 7 + y) * side + side - 7 + x] = (uint8_t)((x < 0 ? -x : x) > (y < 0 ? -y : y) ? (x < 0 ? -x : x) != 1 : (y < 0 ? -y : y) != 1);
    for (int i = 0, right = side - 1; right >= 1; right -= 2) {      /* Column 6 is the vertical timing line and is skipped. */
        if (right == 6) right = 5;
        for (int vert = 0; vert < side; vert++)
            for (int j = 0; j < 2; j++) {
                const int x = right - j, y = ((right + 1) & 2) == 0 ? side - 1 - vert : vert;
                if (!qr_is_function(side, x, y) && i < (nd + ne) * 8) { m[y * side + x] = (uint8_t)((cw[i >> 3] >> (7 - (i & 7))) & 1); i++; }
            }
    }
    int best = 0, best_score = 1 << 30;
    for (int mask = 0; mask < 8; mask++) {
        for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) if (!qr_is_function(side, x, y)) m[y * side + x] ^= (uint8_t)qr_mask_bit(mask, x, y);
        qr_format(m, side, mask);
        const int s = qr_penalty(m, side);
        if (s < best_score) { best_score = s; best = mask; }
        for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) if (!qr_is_function(side, x, y)) m[y * side + x] ^= (uint8_t)qr_mask_bit(mask, x, y);
    }
    for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) if (!qr_is_function(side, x, y)) m[y * side + x] ^= (uint8_t)qr_mask_bit(best, x, y);
    qr_format(m, side, best);
    return side;
}
