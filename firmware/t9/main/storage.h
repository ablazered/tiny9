#ifndef T9_STORAGE_H
#define T9_STORAGE_H
#include <stdint.h>

enum { T9_ST_BUILTIN, T9_ST_CART, T9_ST_DATA, T9_ST_FILE, T9_ST_SAVES, T9_ST_SNAPSHOT, T9_ST_KINDS };
enum { T9_ST_ITEMS_MAX = 224 };      /* Room for every user volume file, image cart and save. The item array takes about 60 KB of PSRAM. */
typedef struct {
    char key[64];                      /* Key taken by the delete calls: "u/<file>", a save "p/<id>", or "<key>" for a cart of the image (not deletable). */
    char name[64];
    char program[64];                  /* Cart id. For data carts and saves: the id of the program that opens the item, "" when there is none. */
    char saves[64];
    uint8_t kind, deletable;
    uint32_t bytes;
} t9_storage_item;
typedef struct { uint64_t user_total, user_free, carts_total, carts_used, saves_total, saves_used; } t9_storage_totals;

/* Fills items (at most T9_ST_ITEMS_MAX), sorted by size, largest first. Returns the count. */
int t9_storage_scan(t9_storage_item *items, t9_storage_totals *totals);
/* Deletes a user file or a save by key. with_saves also empties the file's saves. Returns 0, or -1 if not deletable or on failure. */
int t9_storage_delete(const char *key, int with_saves);
/* Size and content of an image cart or a volume file (not a save or snapshot), for downloads. The read returns n, or -1. */
int t9_storage_size(const char *key, uint32_t *size);
int32_t t9_storage_read(const char *key, uint32_t off, void *buf, uint32_t n);
#endif
