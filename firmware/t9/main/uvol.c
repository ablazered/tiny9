/* Record, little endian: "T9U1", u32 len, seq, name[64], header CRC-32, file CRC-32, commit, delete (0xFFFFFFFF until written), pad, file */
#include <stdlib.h>
#include <string.h>
#include "uvol.h"

enum { O_LEN = 4, O_SEQ = 8, O_NAME = 12, O_HCRC = 76, O_DCRC = 80, O_COMMIT = 84, O_DEL = 88, SCAN = 92 };
static const uint32_t ZERO = 0;

static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t at(const t9_uvol *v, uint32_t sector) { return sector * v->fl.sector; }
static uint32_t sectors_for(const t9_uvol *v, uint32_t len) { return (uint32_t)(((uint64_t)UVOL_HDR + len + v->fl.sector - 1) / v->fl.sector); }

static int word(const t9_uvol *v, uint32_t sector, uint32_t off) { return v->fl.write(v->fl.ctx, at(v, sector) + off, &ZERO, 4); }

static void drop(t9_uvol *v, int i) { memmove(&v->f[i], &v->f[i + 1], sizeof v->f[0] * (size_t)(v->n - i - 1)); v->n--; }

int t9_uvol_open(t9_uvol *v, const t9_flash *fl) {
    memset(v, 0, sizeof *v);
    v->fl = *fl;
    v->nsect = fl->size / fl->sector;
    uint8_t h[SCAN];
    for (uint32_t s = 0; s < v->nsect;) {
        if (v->fl.read(v->fl.ctx, at(v, s), h, sizeof h)) return -1;
        const uint32_t len = get32(h + O_LEN), n = memcmp(h, "T9U1", 4) ? 0 : sectors_for(v, len);
        if (!n || n > v->nsect - s || get32(h + O_HCRC) != t9_crc32(0, h, O_HCRC) || !h[O_NAME] || h[O_NAME + UVOL_NAME_MAX]) { s++; continue; }
        const uint32_t seq = get32(h + O_SEQ);
        if (seq >= v->seq) v->seq = seq + 1;
        if (get32(h + O_DEL) != 0xFFFFFFFFu) { s += n; continue; }
        if (get32(h + O_COMMIT) != 0) {                                                         /* A commit word other than 0 means that power was lost during the write. Erase the header sector here and the other sectors on reuse. */
            if (v->fl.erase(v->fl.ctx, at(v, s), v->fl.sector)) return -1;
            s += n;
            continue;
        }
        if (v->n == UVOL_FILES_MAX) return -1;
        {
            t9_uvol_file *f = &v->f[v->n++];
            f->sector = s; f->sectors = n; f->len = len; f->seq = seq;
            memcpy(f->name, h + O_NAME, UVOL_NAME_MAX); f->name[UVOL_NAME_MAX] = 0;
        }
        s += n;
    }
    for (int i = 0; i < v->n; i++)
        for (int j = i + 1; j < v->n; j++)
            if (!strcmp(v->f[i].name, v->f[j].name)) {
                const int old = v->f[i].seq < v->f[j].seq ? i : j;
                if (word(v, v->f[old].sector, O_DEL)) return -1;
                drop(v, old);
                i = -1;
                break;
            }
    return 0;
}

int t9_uvol_find(const t9_uvol *v, const char *name) {
    for (int i = 0; i < v->n; i++) if (!strcmp(v->f[i].name, name)) return i;
    return -1;
}

int32_t t9_uvol_read(const t9_uvol *v, const t9_uvol_file *f, uint32_t off, void *dst, uint32_t n) {
    if (off > f->len || n > f->len - off) return -1;
    return v->fl.read(v->fl.ctx, at(v, f->sector) + UVOL_HDR + off, dst, n) ? -1 : (int32_t)n;
}

static int taken(const t9_uvol *v, uint32_t s) {
    for (int i = 0; i < v->n; i++) if (s >= v->f[i].sector && s < v->f[i].sector + v->f[i].sectors) return 1;
    return 0;
}

static int64_t hole(const t9_uvol *v, uint32_t n, uint32_t *longest) {
    uint32_t run = 0;
    *longest = 0;
    for (uint32_t s = 0; s < v->nsect; s++) {
        run = taken(v, s) ? 0 : run + 1;
        if (run > *longest) *longest = run;
        if (n && run == n) return (int64_t)(s + 1 - n);
    }
    return -1;
}

static int clean(const t9_uvol *v, uint32_t s) {
    uint8_t b[256];
    for (uint32_t o = 0; o < v->fl.sector; o += sizeof b) {
        if (v->fl.read(v->fl.ctx, at(v, s) + o, b, sizeof b)) return -1;
        for (size_t i = 0; i < sizeof b; i++) if (b[i] != 0xFF) return v->fl.erase(v->fl.ctx, at(v, s), v->fl.sector);
    }
    return 0;
}

int t9_uvol_begin(t9_uvol *v, t9_uvol_writer *w, const char *name, uint32_t len, uint32_t *need) {
    const size_t nl = strlen(name);
    if (!nl || nl > UVOL_NAME_MAX || v->n >= UVOL_FILES_MAX - 1) return -2;       /* one entry is kept for the file a commit replaces */
    const uint32_t n = sectors_for(v, len);
    uint32_t longest;
    const int64_t s0 = hole(v, n, &longest);
    if (s0 < 0) { if (need) *need = n * v->fl.sector; return -1; }
    for (uint32_t s = (uint32_t)s0; s < (uint32_t)s0 + n; s++) if (clean(v, s)) return -2;
    uint8_t h[O_DCRC];
    memset(h, 0, sizeof h);
    memcpy(h, "T9U1", 4); put32(h + O_LEN, len); put32(h + O_SEQ, v->seq); memcpy(h + O_NAME, name, nl);
    put32(h + O_HCRC, t9_crc32(0, h, O_HCRC));
    if (v->fl.write(v->fl.ctx, at(v, (uint32_t)s0), h, sizeof h)) return -2;
    memset(w, 0, sizeof *w);
    w->v = v;
    w->f.sector = (uint32_t)s0; w->f.sectors = n; w->f.len = len; w->f.seq = v->seq++;
    memcpy(w->f.name, name, nl + 1);
    return 0;
}

int t9_uvol_write(t9_uvol_writer *w, const void *src, uint32_t n) {
    if (n > w->f.len - w->done) return -1;
    if (n && w->v->fl.write(w->v->fl.ctx, at(w->v, w->f.sector) + UVOL_HDR + w->done, src, n)) return -1;
    w->crc = t9_crc32(w->crc, src, n);
    w->done += n;
    return 0;
}

int32_t t9_uvol_writer_read(const t9_uvol_writer *w, uint32_t off, void *dst, uint32_t n) {
    if (off > w->done || n > w->done - off) return -1;
    return w->v->fl.read(w->v->fl.ctx, at(w->v, w->f.sector) + UVOL_HDR + off, dst, n) ? -1 : (int32_t)n;
}

int t9_uvol_commit(t9_uvol_writer *w) {
    t9_uvol *v = w->v;
    uint8_t c[4];
    put32(c, w->crc);
    if (w->done != w->f.len || v->fl.write(v->fl.ctx, at(v, w->f.sector) + O_DCRC, c, 4) || word(v, w->f.sector, O_COMMIT)) return -1;
    const int old = t9_uvol_find(v, w->f.name);
    if (old >= 0) { word(v, v->f[old].sector, O_DEL); drop(v, old); }     /* A power cut before the old record is marked as deleted leaves both files. The next open keeps the newer file. */
    v->f[v->n++] = w->f;
    return 0;
}

void t9_uvol_abort(t9_uvol_writer *w) { word(w->v, w->f.sector, O_DEL); }

int t9_uvol_delete(t9_uvol *v, const char *name) {
    const int i = t9_uvol_find(v, name);
    if (i < 0 || word(v, v->f[i].sector, O_DEL)) return -1;
    drop(v, i);
    return 0;
}

void t9_uvol_space(const t9_uvol *v, uint32_t *total, uint32_t *free_bytes, uint32_t *largest) {
    uint32_t used = 0, run;
    for (int i = 0; i < v->n; i++) used += v->f[i].sectors;
    hole(v, 0, &run);
    *total = v->nsect * v->fl.sector;
    *free_bytes = (v->nsect - used) * v->fl.sector;
    *largest = run * v->fl.sector > UVOL_HDR ? run * v->fl.sector - UVOL_HDR : 0;
}
