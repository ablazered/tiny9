/* Cartridge storage: the core validates carts and the host stores the bytes (docs/cart.md "Storage"). */
#ifndef TC_STORE_H
#define TC_STORE_H
#include <stdint.h>
#include "cart.h"
#include "arena.h"

#define TC_STORE_KEY_MAX 100             /* User keys: "p/<id>", "d/<target>/<name>". */
#define TC_STORE_HDR_MAX 1280            /* longest header the store takes, not counting the cover record (TC_CART_TLV_COVER) */
#define TC_STORE_LIST_HDR_MAX (TC_STORE_HDR_MAX + TC_COVER_TLV_MAX)   /* Longest header_len of any cart, as passed to the tc_host_store_list callback. */

/* Key of a data cart's saves and settings: "<target>/<name>". A long name is cut and ends in "~" + CRC-32. out holds TC_SAVE_ID_MAX + 1 bytes. */
void tc_store_data_key(const char *target, const char *name, char *out);

/* Key of the shared instruments cart in the read-only layer. Hosts do not list this cart. */
#define TC_STORE_INSTRUMENTS "instruments"

/* Keys "h/<id>/<version>" are version entries of a user program. The host may list (builtin = 0), read and delete them. */
/* Cart layers. BUILTIN is read-only. WITH_IMAGE carts come with the device image: shown as built-in, user carts for versions and delete. */
enum { TC_STORE_USER = 0, TC_STORE_BUILTIN = 1, TC_STORE_WITH_IMAGE = 2 };
typedef void (*tc_store_item_fn)(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len);
void tc_host_store_list(tc_store_item_fn item);
/* Returns the file length, or -1 when the key is missing or the file is longer than cap. */
int32_t tc_host_store_read(const char *key, uint8_t *buf, uint32_t cap);
/* Returns len, or -1 (no key, range outside file). The weak default reads the whole file into the scratch window. buf may lie in that window. */
int32_t tc_host_store_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len);
/* Writes to the user layer and returns 0 on success. The write is atomic: a failure leaves the previous content of the key untouched. */
int tc_host_store_put(const char *key, const uint8_t *buf, uint32_t len);
/* Atomic like tc_host_store_put. The bytes come from rd, read in order from 0 in pieces of any size. Weak default: -1 (not supported). */
int tc_host_store_put_from(const char *key, uint32_t len, tc_cart_read_fn rd, void *ctx);
int tc_host_store_delete(const char *key);       /* User layer only. Returns 0 on success. */
uint32_t tc_host_store_free(void);

enum { TC_ST_BUILTIN, TC_ST_CART, TC_ST_DATA, TC_ST_FILE, TC_ST_SAVES, TC_ST_SNAPSHOT };       /* TC_ST_DATA: a data cart, which is a file that a program opens. TC_ST_FILE: a file that no program opens. */
typedef struct { const char *name; uint32_t total, used; } tc_storage_volume;
typedef struct { const char *key, *name, *program, *saves; uint32_t bytes; uint8_t kind, deletable; } tc_storage_item;     /* key: for tc_host_storage_delete. program: cart id, or the target program of a data cart. saves: key of the item's saves, "" if none. */
/* Returns the item count (0 with no storage manager: weak default). Item and volume pointers are valid until the next scan. */
int tc_host_storage_scan(void);
int tc_host_storage_volumes(void);
void tc_host_storage_item(int i, tc_storage_item *out);
void tc_host_storage_volume(int v, tc_storage_volume *out);
/* with_saves also deletes the item's saves. Returns 0 or -1. The weak default deletes nothing and returns -1. */
int tc_host_storage_delete(const char *key, int with_saves);

/* Results >= 0: stored or already there. Negative: refused, nothing written. */
enum {
    TC_INSTALL_NEW = 0, TC_INSTALL_REPLACED = 1, TC_INSTALL_SAME = 2,
    TC_INSTALL_BAD_CART = -1,        /* Parse, CRC or inflate error, or header_len > TC_STORE_HDR_MAX. */
    TC_INSTALL_TOO_NEW = -2,
    TC_INSTALL_RESERVED = -3,        /* program id "launcher" */
    TC_INSTALL_TOO_BIG = -4,         /* The file exceeds the board's file_max, or the unpacked body exceeds its pool (body_max with blobs). See board.h. */
    TC_INSTALL_NO_SPACE = -5,        /* Over the store allowance or tc_host_store_free(), or no heap for a new catalog row. The replaced copy counts as free. */
    TC_INSTALL_OLDER = -7,
    TC_INSTALL_CONFLICT = -8,        /* The same version with different content. */
    TC_INSTALL_PUT_FAILED = -9
};
/* Writes the cart to the user layer, safe while a program runs. A larger content version (TLV 0x01, 0 if absent) replaces the installed cart. */
int tc_cart_install(const uint8_t *buf, uint32_t len);
/* Installs a ranged data cart kept by the host. header holds at least the whole cart header. Returns TC_INSTALL_BAD_CART for other carts. */
int tc_cart_install_ranged(const uint8_t *header, uint32_t header_len, uint32_t file_len, tc_cart_read_fn rd, void *ctx);
const char *tc_store_message(void);

typedef struct {
    char key[TC_STORE_KEY_MAX + 1];  /* Store key. User keys contain '/', built-in keys do not (web host). */
    char name[TC_CART_NAME_MAX + 1], target[TC_CART_ID_MAX + 1], id[TC_CART_ID_MAX + 1], shelf[TC_CART_SHELF_MAX + 1];
    uint8_t type, builtin;           /* Layer of the shown version: TC_STORE_USER, TC_STORE_BUILTIN or TC_STORE_WITH_IMAGE. */
    uint8_t has_builtin;
    uint32_t version, crc32, file_len;
    uint32_t raw_len;                /* raw_len: unpacked body size. load_len: the bytes a launch reads (tc_cart_info.load_len). */
    uint32_t load_len;
    uint8_t flags, hints;            /* hints: the program declares the hint zone (TC_CART_TLV_HINTS), which takes rows of the screen it needs */
    tc_cart_needs need;
    uint32_t user_len;
} tc_store_entry;
int tc_store_scan(void);                         /* Rebuilds the catalog and returns the entry count. A cart is left out when the heap cannot hold its row. */
const tc_store_entry *tc_store_entry_at(int i);  /* Valid until the next scan. NULL when i is out of range. */
void tc_store_release(void);                    /* Frees the catalog rows. The catalog is empty until the next scan. tc_cart_launch calls this function on TC_ARENA_HOST builds. */
/* Reads the part of a cart that a launch needs into buf. Returns its length, or -1 if the key is missing or that part is longer than cap. */
int32_t tc_store_read_loaded(const char *key, uint8_t *buf, uint32_t cap);
/* Returns NULL when absent. The data is valid until the next install or lookup. key may be NULL. *key is valid until the next scan. */
const uint8_t *tc_store_program(const char *id, uint32_t *len, const char **key);
/* Returns 0 if the board can run the cart, else a TC_LAUNCH_NO_* code with the reason text in why, for the launcher. */
enum { TC_WHY_BYTES = 192 };
int tc_cart_fits(const tc_cart_info *ci, char *why, unsigned why_len);
int tc_store_fits(const tc_store_entry *e, char *why, unsigned why_len);
uint32_t tc_store_room(void);                    /* Free bytes of the board's store allowance. The host may have less (tc_host_store_free). */

/* Asks the player for a file of any kind. The weak default of tc_host_can_pick_file returns 0 (no file dialog), which hides the launcher row. */
int tc_host_can_pick_file(void);
void tc_host_pick_file(void);

/* For a non-cart file, the host keeps the bytes and calls tc_file_offer between frames. tc_file_open(NULL) drops the file: 0, or -1 if none. */
enum { TC_FILE_NAME_MAX = 64 };
void tc_file_offer(const char *name, uint32_t size);
const char *tc_file_name(void);
int tc_file_size(void);
int tc_file_open(const char *program_id);
void tc_host_file_open(const char *program_id);

/* Removes a user-layer cart by key. Returns TC_DELETE_* or the number of data carts left without their program. Those carts stay stored. */
enum { TC_DELETE_NOT_FOUND = -1, TC_DELETE_BUILTIN = -2, TC_DELETE_FAILED = -3 };
int tc_store_delete(const char *key);
#endif
