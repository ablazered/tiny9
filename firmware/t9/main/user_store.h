#ifndef T9_USER_STORE_H
#define T9_USER_STORE_H
#include <stdint.h>
#include "store.h"

int t9_user_mount(void);                            /* Mounts the user volume and drops a write that a power cut left unfinished. Returns 0, or -1 without a "user" partition. */
int t9_user_mounted(void);
uint32_t t9_user_id(void);                          /* CRC of the user volume's table, 0 without a volume. The value changes with every file write or delete. */
void t9_user_list(tc_store_item_fn item);           /* builtin is 2 for a file that came with the image. */
int32_t t9_user_read(const char *key, uint8_t *buf, uint32_t cap);      /* Reads the cart file, or the data cart built from the file. Returns -1 on error, also when the result is longer than cap. */
int32_t t9_user_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len);
int t9_user_delete(const char *key);
int t9_user_info(uint64_t *total, uint64_t *free_bytes);
int t9_user_program_for_ext(const char *ext, char *target);             /* target receives the id (33 bytes) of the program that opens ext. Returns 0, or -1 when no program opens ext. */
enum { T9_USER_CART, T9_USER_DATA, T9_USER_FILE };
/* key is "u/<name>" or "s/<name>". program is the id of the cart or of the opening program. save_key is "p/<id>". Both ids can be "". */
void t9_user_each(void (*fn)(void *ctx, const char *key, uint32_t size, int kind, const char *program, const char *save_key), void *ctx);
/* Adds a mounted volume (SD card: prefix 's', base "/sd"), listed after the user volume. Programs on the volume also open files. */
void t9_user_add_volume(char prefix, const char *base);
/* Size and bytes of the file as stored (a ROM is read as a ROM, not as a data cart). The read returns n or -1. */
int t9_user_file_size(const char *key, uint32_t *size);
int32_t t9_user_file_read(const char *key, uint32_t off, void *buf, uint32_t n);

/* One file upload at a time. begin returns 0, -1 (no free run is long enough, *need gets the size) or -2. end(1) replaces a same-named file. */
int t9_user_put_begin(const char *name, uint32_t len, uint32_t *need);
int t9_user_put_write(const void *src, uint32_t n);
int32_t t9_user_put_read(uint32_t off, void *dst, uint32_t n);
int t9_user_put_end(int keep);
uint32_t t9_user_put_room(void);
#endif
