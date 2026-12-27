/* Crash-safe records on raw flash. The header is written last. Space for a second copy of the largest record is reserved. */
#ifndef T9_SLOTS_H
#define T9_SLOTS_H
#include <stddef.h>
#include <stdint.h>

#define T9_KEY_MAX 63
#define T9_SLOT_TAILS 16         /* Longest record with 4 KB sectors: about 68 KB. */
#define T9_SLOT_HDR 128
#define T9_SLOTS_FULL (-2)

typedef struct {
    int (*read)(void *ctx, uint32_t off, void *dst, size_t n);
    int (*erase)(void *ctx, uint32_t off, size_t n);                    /* Whole sectors. 0 ok. */
    int (*write)(void *ctx, uint32_t off, const void *src, size_t n);   /* Programs bits to 0 (flash), so the sectors must be erased first. 0 ok. */
    void *ctx;
    uint32_t size, sector;
} t9_flash;

/* FREE: erase before use. BLANK: free and erased. OLD: has a newer copy. TAIL: further sector of a record. */
enum { T9_SEC_FREE, T9_SEC_BLANK, T9_SEC_HEAD, T9_SEC_OLD, T9_SEC_TAIL };
typedef struct { uint32_t seq, len, khash; uint16_t head; uint8_t state, n; } t9_sector;     /* HEAD, OLD: sequence number, payload bytes, CRC-32 of the key, sector count of the record. TAIL: head is the head sector of the record. */
typedef struct { t9_flash fl; t9_sector *sec; uint32_t nsec, seq, next; } t9_slots;          /* next: start of the search for free sectors. Writes rotate through the region for even wear. */

/* tab: nt caller-owned entries, one per sector. Only the first nt sectors are used. Returns 0, or -1 for a region under two sectors. */
int t9_slots_open(t9_slots *s, const t9_flash *fl, t9_sector *tab, uint32_t nt);
/* Copies min(len, cap) bytes of the newest valid record of key. Returns the record length, or -1 if there is no record. */
int32_t t9_slots_read(t9_slots *s, const char *key, void *dst, uint32_t cap);
/* 0: ok. T9_SLOTS_FULL: no room. -1: too long or flash error. Failure keeps the old record. A record not longer than the old one always fits. */
int t9_slots_write(t9_slots *s, const char *key, const void *src, uint32_t len);
/* Deletes every copy of key, the newest last. Needs no free sector. Returns 0 (also if there is no copy), or -1 on a flash error. */
int t9_slots_delete(t9_slots *s, const char *key);
/* Calls fn for the newest record of each key, with the flash bytes used by the record (whole sectors). */
void t9_slots_each(t9_slots *s, void (*fn)(void *ctx, const char *key, uint32_t bytes), void *ctx);
/* Erases one stale sector, which may hold the older copy of a key. Returns 1 while more may remain, or 0 when every free sector is erased. */
int t9_slots_trim_step(t9_slots *s);
uint32_t t9_crc32(uint32_t crc, const void *p, size_t n);
#endif
