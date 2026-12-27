/* Hibernation: the engine state saved as one snapshot. DIFF regions store only the pages changed since launch. A relaunch must give the same pages. */
#ifndef TC_HIB_H
#define TC_HIB_H
#include <stdint.h>

enum { TC_HIB_PAGE = 256, TC_HIB_KEY = 16, TC_HIB_USER_MAX = 256, TC_HIB_REGIONS_MAX = 8 };
enum { TC_HIB_WHOLE, TC_HIB_DIFF };
enum { TC_HIB_LZ4, TC_HIB_DEFLATE };
typedef struct { uint8_t *base; uint32_t len; uint32_t mode; } tc_hib_region;

typedef struct {
    int (*read)(void *ctx, uint32_t off, void *dst, uint32_t n);
    int (*erase)(void *ctx, uint32_t off, uint32_t n);
    int (*write)(void *ctx, uint32_t off, const void *src, uint32_t n);     /* 0 = ok. Each call writes a 4096-byte aligned block. */
    void (*progress)(void *ctx, uint32_t done, uint32_t total);             /* May be NULL. done is in bytes. */
    void *ctx;
    uint32_t limit;                                                         /* Maximum snapshot size in the store (header and body), 0 = no limit. A larger snapshot is refused before anything is erased. */
} tc_hib_io;

typedef enum { TC_HIB_OK = 0, TC_HIB_IO = -1, TC_HIB_NONE = -2, TC_HIB_KEY_MISMATCH = -3, TC_HIB_LAYOUT = -4, TC_HIB_BASELINE = -5, TC_HIB_CRC = -6, TC_HIB_TOO_BIG = -7 } tc_hib_result;
typedef struct { uint32_t bytes, pages_saved, pages_total, raw_bytes; int codec; } tc_hib_stats;   /* bytes: size in the store, or the size needed with TC_HIB_TOO_BIG. raw_bytes: size of the saved pages before compression. */

/* DIFF baseline: one hash per page, in region order. tab holds tc_hib_pages() entries. Take the baseline after a launch. */
uint32_t tc_hib_pages(const tc_hib_region *r, int n);
void tc_hib_baseline(const tc_hib_region *r, int n, uint32_t *tab);

/* The header is written last, so a power cut leaves no valid snapshot. user: host data for tc_hib_load, max TC_HIB_USER_MAX bytes. */
int tc_hib_save(const tc_hib_io *io, const tc_hib_region *r, int n, const uint32_t *baseline, const uint8_t key[TC_HIB_KEY], const void *user, uint32_t user_len, tc_hib_stats *st);
/* baseline_now: DIFF table taken after the new launch. Nothing changes unless the snapshot is complete and matches key, layout and baseline. */
int tc_hib_load(const tc_hib_io *io, const tc_hib_region *r, int n, const uint32_t *baseline_now, const uint8_t key[TC_HIB_KEY], void *user, uint32_t *user_len);
/* Reads the user bytes, so the host can launch the right cart before a restore. Returns TC_HIB_OK, TC_HIB_NONE or TC_HIB_KEY_MISMATCH. */
int tc_hib_peek(const tc_hib_io *io, const uint8_t key[TC_HIB_KEY], void *user, uint32_t *user_len);
uint32_t tc_hib_size(const tc_hib_io *io);
int tc_hib_invalidate(const tc_hib_io *io);

int tc_host_can_hibernate(void);          /* Weak host hook, default 0. 1 = the host can write a snapshot and sleep, and the system menu has a "Turn off" line. */
void tc_hibernate_refused(void);          /* The host calls this when the snapshot does not fit the store. The program continues and the core shows a message. */
void tc_hibernate_request(void);
int tc_hibernate_requested(void);         /* Returns 1 once per request, at a frame boundary with the menu closed. */
void tc_host_launched(void);              /* Weak host hook, called after a cart launch, with program memory in its launch state. The host takes the DIFF baseline here. */
const char *tc_launched_key(void);
int tc_relaunch(const char *key);         /* Launches a store cart (0 or -1). The host calls this before a restore. */
#endif
