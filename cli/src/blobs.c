/* blob-dir DIR: each file in DIR is a blob with the file's name. The body format is in docs/cart.md, "Blobs". */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"
#include "cart.h"

typedef struct { char name[TC_BLOB_NAME_MAX + 1]; Buf data; } File;
static int by_name(const void *a, const void *b) { return strcmp(((const File *)a)->name, ((const File *)b)->name); }
static void le32(Buf *b, uint32_t v) { uint8_t t[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; buf_put(b, t, 4); }
static int good_name(const char *s) {
    size_t n = strlen(s);
    if (n < 1 || n > TC_BLOB_NAME_MAX) return 0;
    for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '.' || *s == '-')) return 0;
    return 1;
}

static int blobs_body(const char *dir, const char *src, size_t n, Buf *body, char *err, size_t errn) {
    File f[TC_BLOB_MAX]; int count = 0, rc = 1;
    DIR *d = opendir(dir);
    if (!d) { snprintf(err, errn, "cannot read the folder %s", dir); return 1; }
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        char path[1024]; snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (e->d_name[0] == '.') continue;
        if (count == TC_BLOB_MAX) { snprintf(err, errn, "%s has more than %d files", dir, TC_BLOB_MAX); goto done; }
        if (!good_name(e->d_name)) { snprintf(err, errn, "the file name '%s' cannot be a blob name (1 to 255 of letters, digits, _ . -)", e->d_name); goto done; }
        memset(&f[count], 0, sizeof f[count]); snprintf(f[count].name, sizeof f[count].name, "%s", e->d_name);
        if (file_read(path, &f[count].data)) continue;
        if (!f[count].data.n) { snprintf(err, errn, "%s is empty (a blob has at least one byte)", path); count++; goto done; }
        count++;
    }
    if (!count) { snprintf(err, errn, "no files in %s", dir); goto done; }
    qsort(f, (size_t)count, sizeof f[0], by_name);
    size_t head = 6; for (int i = 0; i < count; i++) head += 1 + strlen(f[i].name) + 8;
    body->n = 0;
    uint8_t h[2] = {1, (uint8_t)count}; buf_put(body, h, 2); le32(body, (uint32_t)n);
    size_t at = head + n;
    for (int i = 0; i < count; i++) {
        uint8_t l = (uint8_t)strlen(f[i].name); buf_put(body, &l, 1); buf_put(body, f[i].name, l);
        le32(body, (uint32_t)at); le32(body, (uint32_t)f[i].data.n); at += f[i].data.n;
    }
    buf_put(body, src, n);
    for (int i = 0; i < count; i++) buf_put(body, f[i].data.p, f[i].data.n);
    rc = 0;
done:
    for (int i = 0; i < count; i++) buf_free(&f[i].data);
    closedir(d);
    return rc;
}

int blobs_use(const char *dir, const Buf *src, Buf *body) {
    char err[200] = "";
    if (blobs_body(dir, (const char *)src->p, src->n, body, err, sizeof err) || sim_set_blobs(body->p, body->n, err, sizeof err)) { fprintf(stderr, "tiny9: %s\n", err); return 2; }
    return 0;
}
