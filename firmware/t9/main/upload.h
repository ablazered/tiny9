#ifndef T9_UPLOAD_H
#define T9_UPLOAD_H
#include <stddef.h>
#include <stdint.h>

enum { T9_UP_PIECE = 4096, T9_UP_NAME_MAX = 63 };

typedef struct {
    int (*recv)(void *c, void *buf, size_t n);                  /* > 0: bytes received, 0: the peer closed, < 0: error or timeout */
    int (*file_open)(void *c, const char *name);
    int (*file_write)(void *c, const void *buf, size_t n);
    int (*file_close)(void *c);                                 /* Returns 0 when the data is on the volume. */
    int (*file_rename)(void *c, const char *from, const char *to);    /* An existing file `to` is replaced. Returns 0 on success. */
    void (*file_remove)(void *c, const char *name);
    uint64_t (*room)(void *c);
    int (*admit)(void *c, const char *name, const uint8_t *first, size_t n);         /* Checks the name and the first bytes of the body. Returns 0 to continue, or a TC_RXR_* reason (nothing is written). */
    int (*finish)(void *c, const char *name, const char *part, int is_cart);         /* The whole body is in file `part`. Returns 0 to install the file, or a TC_RXR_* reason (the part file is removed). */
    void (*progress)(void *c, uint32_t done, uint32_t total);
    uint8_t *buffer;                                            /* Transfer buffer of T9_UP_PIECE bytes. */
    void *ctx;
} t9_up_io;

/* Percent-decodes and checks a query file name (plain ASCII, no path). Returns 0 and fills out (T9_UP_NAME_MAX + 1 bytes), or returns -1. */
int t9_up_name(const char *raw, char *out);
/* File extension in lower case, no dot, at most 8 of [a-z0-9]. Returns 0 and fills ext (9 bytes), or -1 if the name has no such extension. */
int t9_up_ext(const char *name, char *ext);

/* Receives len bytes into name.part and renames it to name. max: size limit. Returns 0, or a TC_RXR_* reason (name unchanged, part removed). */
int t9_up_put(const t9_up_io *io, const char *name, uint64_t len, uint64_t max);
#endif
