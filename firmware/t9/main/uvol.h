/* Files on raw flash without compaction. Clearing words changes the state of a record. uvol.py uses the same layout. */
#ifndef T9_UVOL_H
#define T9_UVOL_H
#include <stdint.h>
#include "slots.h"

enum { UVOL_NAME_MAX = 63, UVOL_FILES_MAX = 192, UVOL_HDR = 128 };
typedef struct { uint32_t sector, sectors, len, seq; char name[UVOL_NAME_MAX + 1]; } t9_uvol_file;
typedef struct {
    t9_flash fl;
    uint32_t nsect, seq;
    int n;
    t9_uvol_file f[UVOL_FILES_MAX];
} t9_uvol;
typedef struct { t9_uvol *v; t9_uvol_file f; uint32_t done, crc; } t9_uvol_writer;

/* Reads all records, erases half-written records and deletes the older of two same-named files. 0, or -1 (flash error, too many files). */
int t9_uvol_open(t9_uvol *v, const t9_flash *fl);
int t9_uvol_find(const t9_uvol *v, const char *name);                             /* Returns the index of the file in v->f, or -1. */
int32_t t9_uvol_read(const t9_uvol *v, const t9_uvol_file *f, uint32_t off, void *dst, uint32_t n);
/* Starts a file of len bytes. 0, -1 if no free gap is long enough (*need = bytes needed), or -2 (name too long, too many files, flash error). */
int t9_uvol_begin(t9_uvol *v, t9_uvol_writer *w, const char *name, uint32_t len, uint32_t *need);
int t9_uvol_write(t9_uvol_writer *w, const void *src, uint32_t n);
int32_t t9_uvol_writer_read(const t9_uvol_writer *w, uint32_t off, void *dst, uint32_t n);
/* Call after writing all len bytes. Commits, then deletes the old file of that name. 0, or -1 (too few bytes, flash error: not committed). */
int t9_uvol_commit(t9_uvol_writer *w);
void t9_uvol_abort(t9_uvol_writer *w);
int t9_uvol_delete(t9_uvol *v, const char *name);
void t9_uvol_space(const t9_uvol *v, uint32_t *total, uint32_t *free_bytes, uint32_t *largest);   /* Sizes in bytes: the partition, all free sectors, the largest file that fits (longest free gap minus UVOL_HDR). */
#endif
