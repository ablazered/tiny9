/* 48K snapshots: .sna (27-byte header and 48 KB) and .z80 versions 1, 2 and 3 (compressed pages) */
#include "zx.h"

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
int zx_load_sna(const uint8_t *p, uint32_t len) {
    if (len != 27 + 49152 && len != 27 + 49152 + 1) return -1;
    cpu.i = p[0];
    cpu.x.w[2] = le16(p + 1); cpu.x.w[1] = le16(p + 3); cpu.x.w[0] = le16(p + 5);
    cpu.x.b[7] = p[7]; cpu.x.b[6] = p[8];
    cpu.Z_HL = le16(p + 9); cpu.Z_DE = le16(p + 11); cpu.Z_BC = le16(p + 13);
    cpu.iy = le16(p + 15); cpu.ix = le16(p + 17);
    cpu.iff2 = cpu.iff1 = p[19] >> 2 & 1;
    cpu.r = p[20]; cpu.Z_F = p[21]; cpu.Z_A = p[22]; cpu.sp = le16(p + 23); cpu.im = p[25] & 3; zx.border = p[26] & 7;
    for (int i = 0; i < 49152; i++) zx.mem[0x4000 + i] = p[27 + i];
    cpu.pc = le16(zx.mem + cpu.sp); cpu.sp += 2;
    zx.scr_dirty = 1;
    return 0;
}
static int unpack(const uint8_t *p, uint32_t n, uint8_t *dst, uint32_t size, int compressed) {
    uint32_t o = 0;
    if (!compressed) { if (n < size) return -1; for (; o < size; o++) dst[o] = p[o]; return 0; }
    for (uint32_t i = 0; i < n && o < size;) {
        if (i + 3 < n && p[i] == 0xED && p[i + 1] == 0xED) {
            uint32_t c = p[i + 2];
            for (; c && o < size; c--) dst[o++] = p[i + 3];
            i += 4;
        } else dst[o++] = p[i++];
    }
    return o == size ? 0 : -1;
}
int zx_load_z80(const uint8_t *p, uint32_t len) {
    if (len < 30) return -1;
    uint8_t flags = p[12] == 255 ? 1 : p[12];
    cpu.Z_A = p[0]; cpu.Z_F = p[1]; cpu.Z_BC = le16(p + 2); cpu.Z_HL = le16(p + 4);
    cpu.pc = le16(p + 6); cpu.sp = le16(p + 8); cpu.i = p[10]; cpu.r = (uint8_t)((p[11] & 0x7F) | (flags & 1) << 7);
    zx.border = flags >> 1 & 7;
    cpu.Z_DE = le16(p + 13); cpu.x.w[0] = le16(p + 15); cpu.x.w[1] = le16(p + 17); cpu.x.w[2] = le16(p + 19);
    cpu.x.b[6] = p[21]; cpu.x.b[7] = p[22]; cpu.iy = le16(p + 23); cpu.ix = le16(p + 25);
    cpu.iff1 = p[27] != 0; cpu.iff2 = p[28] != 0; cpu.im = p[29] & 3;
    zx.scr_dirty = 1;
    if (cpu.pc != 0) return unpack(p + 30, len - 30, zx.mem + 0x4000, 49152, flags >> 5 & 1);
    if (len < 32) return -1;
    uint32_t ext = le16(p + 30), pos = 32 + ext;
    if ((ext != 23 && ext != 54 && ext != 55) || p[34] > 1) return -1;   /* Versions 2 and 3. Hardware modes 0 and 1 are 48K (mode 1 has Interface 1). */
    cpu.pc = le16(p + 32);
    while (pos + 3 <= len) {
        uint32_t bl = le16(p + pos), page = p[pos + 2];
        const uint8_t *d = p + pos + 3;
        pos += 3 + (bl == 0xFFFF ? 16384 : bl);
        if (pos > len) return -1;
        uint32_t dst = page == 8 ? 0x4000 : page == 4 ? 0x8000 : page == 5 ? 0xC000 : 0;
        if (!dst) continue;
        if (unpack(d, bl == 0xFFFF ? 16384 : bl, zx.mem + dst, 16384, bl != 0xFFFF)) return -1;
    }
    return 0;
}
