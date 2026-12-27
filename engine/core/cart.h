/* Parses .t9 carts. The caller owns all buffers and keeps the input while info.body is in use. No input/dst overlap. On error dst is undefined. */
#ifndef TC_CART_H
#define TC_CART_H
#include <stdint.h>

#define TC_CART_FORMAT_VERSION 1
#define TC_ENGINE_VERSION 1
#define TC_CART_FIXED_LEN 24
#define TC_CART_NAME_MAX 64
#define TC_CART_ID_MAX 32
#define TC_CART_TLV_VERSION 0x01
#define TC_CART_TLV_HOW 0x04         /* help text records, UTF-8, "\n" allowed */
#define TC_CART_TLV_CONTROLS 0x05
#define TC_CART_HOW_MAX 480
#define TC_CART_CONTROLS_MAX 240
#define TC_CART_TLV_DIFFICULTY 0x07  /* extension record: 2..TC_DIFF_NAMES difficulty names of 1..TC_DIFF_NAME_MAX bytes, separated by one space */
#define TC_CART_DIFF_MAX 64
#define TC_DIFF_NAMES 5
#define TC_DIFF_NAME_MAX 16
#define TC_CART_TLV_MADE_WITH 0x08   /* extension record: what the game was made with, one line of 1..TC_CART_MADE_MAX bytes, strict UTF-8, no control characters */
#define TC_CART_MADE_MAX 48
#define TC_CART_XFLAG_COMPILED 1u    /* xflags bit 0: a WASM program too heavy for an interpreter. A host with a WASM compiler runs the program compiled. */
#define TC_CART_TLV_OPENS 0x09       /* extension record, at most once: file extensions the program opens ("gb gbc"), [a-z0-9], separated by one space */
#define TC_CART_OPENS_MAX 64
#define TC_OPENS_NAMES 8
#define TC_OPENS_NAME_MAX 8
#define TC_CART_TLV_FILE 0x0A        /* extension record, type 3 only, at most once: the body is a user's file as is, with this extension ("gb") */
#define TC_CART_TLV_SHELF 0x06       /* extension record, at most once: launcher shelf name, strict UTF-8, no control characters. Grouping uses the trimmed, case-sensitive name. */
#define TC_CART_SHELF_MAX 32
#define TC_CART_TLV_HINTS 0x0B       /* types 1 and 2, value 1: from _init on, the screen is the display minus tc_hints_zone() rows. The core draws hints and battery in those rows. */
#define TC_CART_TLV_COVER 0x0C       /* cover: u16 w, u16 h, then h rows of (w+7)/8 bytes, 1 = ink, leftmost pixel in the top bit. The length is exact. */
#define TC_COVER_W_MAX 400
#define TC_COVER_H_MAX 240
#define TC_COVER_BYTES_MAX 12000
#define TC_COVER_TLV_MAX (3 + 4 + TC_COVER_BYTES_MAX)
#define TC_CART_TLV_AOT 0x0D         /* type 1, critical: u8 chip, u16 loader ABI, u32 memory bytes, u32 image len, u32 part len, u32 CRC-32 of part as stored */
#define TC_CART_AOT_TLV_LEN 19
#define TC_CART_TLV_CRITICAL 0x40    /* critical extension records: a loader returns TOO_NEW for an unknown record in the range 0x40..0x7F */
#define TC_CART_TLV_CRITICAL_LAST 0x7F
#define TC_CART_TLV_NEEDS 0x02       /* requirements: u16 screen w, h, min Lua heap KB, min code pool KB, 0 = none. Optional byte 1: the screen size is a minimum. */

typedef enum {
    TC_CART_OK = 0,
    TC_CART_BAD_MAGIC,
    TC_CART_TRUNCATED,
    TC_CART_TOO_NEW,
    TC_CART_BAD_FIELD,
    TC_CART_CRC,
    TC_CART_INFLATE,
    TC_CART_NO_ROOM
} tc_cart_err;

typedef enum { TC_CART_WASM = 1, TC_CART_LUA = 2, TC_CART_DATA = 3 } tc_cart_type;

#define TC_CART_FLAG_DEFLATE 1u      /* flags are critical bits: any unknown bit gives TOO_NEW */
#define TC_CART_FLAG_BLOBS 2u        /* type 2 only: the body starts with a named blob table */
#define TC_CART_FLAG_PACKS 32u       /* type 3 only, no DEFLATE: table of named blobs, each deflated alone, read with data(name) by the Lua program with id = target */
#define TC_CART_FLAG_CRITICAL_TLV 16u /* the header has a record the loader must know (needs, hints). Such a record without this bit is BAD_FIELD. */
#define TC_CART_FLAG_RANGED 64u      /* Type 3: data_read reads the body, which is never loaded whole. CRC-32 of header and stored body is checked once, at install. */
#define TC_CART_FLAG_DICT1 4u        /* type 2 only, needs DEFLATE: the stream uses the engine's Lua dictionary v1 as history */

typedef struct {
    uint16_t w, h;                   /* logical screen size the program asks for (set both or neither) */
    uint16_t heap_kb, pool_kb;
    uint8_t min;                     /* 1: w x h is the minimum screen size and the program gets the full device screen */
} tc_cart_needs;

/* Machine code: elf_len raw bytes, stored in blocks as part_len bytes at file offset load_len. part_len == 0: none. */
typedef struct { uint8_t chip; uint16_t abi; uint32_t mem_bytes, elf_len, part_len, crc32; } tc_cart_aot;

typedef struct { const uint8_t *bits; uint16_t w, h; } tc_cart_cover;

/* Text in the buffer given to parse, not NUL-terminated. n = 0: the cart has none. */
typedef struct { const uint8_t *p; uint16_t n; } tc_cart_text;

typedef struct {
    uint8_t type;
    uint8_t flags;
    uint8_t hints;
    uint8_t xflags;                  /* ignorable flags (byte 7): a loader ignores a bit it does not know */
    uint16_t min_engine;
    uint16_t header_len;
    uint32_t body_len;
    uint32_t raw_len;
    uint32_t crc32;                  /* of header (this field zeroed) + decompressed body */
    uint32_t total_len;              /* header_len + body_len + aot.part_len. Later bytes are not part of the cart. */
    uint32_t load_len;               /* bytes a launch reads: header_len + body_len (ranged cart: header_len), without the machine-code part */
    tc_cart_aot aot;
    uint32_t version;
    tc_cart_needs need;
    tc_cart_text how, controls;
    tc_cart_text difficulty;
    tc_cart_text made_with;
    tc_cart_text opens;
    tc_cart_cover cover;
    tc_cart_text file;
    char name[TC_CART_NAME_MAX + 1];
    char target[TC_CART_ID_MAX + 1]; /* type 3: program that opens this cart, otherwise "" */
    char id[TC_CART_ID_MAX + 1];
    char shelf[TC_CART_SHELF_MAX + 1];
    const uint8_t *header;
    const uint8_t *body;             /* header + header_len. NULL after tc_cart_parse_header when the body is not fully present. */
    const uint8_t *part;             /* header + load_len: the machine-code part. NULL when the cart has none or the buffer ends before total_len. */
} tc_cart_info;

int tc_cart_parse_header(const uint8_t *buf, uint32_t len, tc_cart_info *out);
/* Like tc_cart_parse_header, but the whole body must be present (the machine-code part may be missing). Extra bytes are allowed. */
int tc_cart_parse(const uint8_t *buf, uint32_t len, tc_cart_info *out);
/* Unpacks the body to dst (dst_cap >= ci->raw_len), checks CRC32. TC_CART_TRUNCATED without ci->body, TC_CART_BAD_FIELD: ranged block cart. */
int tc_cart_body(const tc_cart_info *ci, uint8_t *dst, uint32_t dst_cap);
/* Reads n bytes of a file from byte off into dst: returns n, or -1. */
typedef int32_t (*tc_cart_read_fn)(void *ctx, uint32_t off, uint8_t *dst, uint32_t n);
/* CRC check in pieces, ci from tc_cart_parse_header. Returns TC_CART_OK, _CRC, _TRUNCATED (rd failed) or _BAD_FIELD (DEFLATE, not ranged). */
int tc_cart_crc_stream(const tc_cart_info *ci, tc_cart_read_fn rd, void *ctx, uint8_t *chunk, uint32_t chunk_len);

/* Block body: u8 log2 block size, count + 1 u32 offsets from body start, blocks. A block shorter than its raw size is raw deflate, else stored. */
#define TC_BLOCK_LOG2_MIN 12
#define TC_BLOCK_LOG2_MAX 16         /* 64 KB: an inflated block needs its raw and stored bytes in the scratch window together, at most 128 KB */
typedef struct { uint32_t off, stored_len, raw_off, raw_len; } tc_block;     /* off: from the start of the body */
/* Checks the block table. buf (>= 4 bytes): work buffer. window (may be NULL): scratch bytes needed. Returns TC_CART_OK, _BAD_FIELD, _TRUNCATED. */
int tc_cart_blocks_check(uint32_t body_off, uint32_t body_len, uint32_t raw_len, tc_cart_read_fn rd, void *ctx, uint8_t *buf, uint32_t buf_len, uint32_t *window);
/* Checks the machine-code part (TLV 0x0D). chunk_len >= 4. TC_CART_OK (also if there is none), _CRC, _BAD_FIELD or _TRUNCATED. */
int tc_cart_aot_check(const tc_cart_info *ci, tc_cart_read_fn rd, void *ctx, uint8_t *chunk, uint32_t chunk_len);
int tc_cart_block_at(uint32_t body_off, uint32_t body_len, uint32_t raw_len, tc_cart_read_fn rd, void *ctx, uint32_t pos, tc_block *out);

/* Blob table of a Lua cart. Names point into the decompressed body. Returns TC_CART_BAD_FIELD on an invalid entry. */
#define TC_BLOB_MAX 255
#define TC_BLOB_NAME_MAX 255
typedef struct { const uint8_t *name; uint8_t name_len; uint32_t off, len; } tc_blob;   /* off: from the start of the raw body */
typedef struct tc_blob_table { uint32_t code_off, code_len; uint32_t count; tc_blob blob[TC_BLOB_MAX]; } tc_blob_table;
int tc_cart_blobs(const uint8_t *raw, uint32_t raw_len, tc_blob_table *out);

/* Packs: u8 version (1), u8 count, count x (u8 name_len, name, u8 method (0 stored, 1 deflate), u32 body off, stored_len, raw_len, crc32), data. */
typedef struct { const uint8_t *name; uint8_t name_len, method; uint32_t off, stored_len, raw_len, crc32; } tc_pack;
int tc_cart_packs(const uint8_t *body, uint32_t len, uint32_t *count);
/* Like tc_cart_packs with only avail of len bytes present. The table must lie within them. table_len (may be NULL): table size in bytes. */
#define TC_PACK_TABLE_MAX 4096
int tc_cart_packs_in(const uint8_t *body, uint32_t avail, uint32_t len, uint32_t *count, uint32_t *table_len);
int tc_cart_pack_next(const uint8_t *body, uint32_t len, uint32_t *pos, tc_pack *out);
int tc_cart_pack_read(const uint8_t *body, uint32_t len, const tc_pack *p, uint8_t *dst, uint32_t cap);

static inline int tc_cart_difficulty_shape(const uint8_t *p, uint32_t n) {
    if (n == 0 || n > TC_CART_DIFF_MAX) return 0;
    int names = 0;
    uint32_t len = 0;
    for (uint32_t i = 0; i <= n; i++) {
        if (i < n && p[i] != ' ') { len++; continue; }
        if (len == 0 || len > TC_DIFF_NAME_MAX) return 0;
        names++;
        len = 0;
    }
    return names >= 2 && names <= TC_DIFF_NAMES;
}
/* Returns the number of names in a valid `opens` record, else 0. */
static inline uint32_t tc_cart_opens_shape(const uint8_t *p, uint32_t n) {
    if (n == 0 || n > TC_CART_OPENS_MAX) return 0;
    uint32_t names = 0, len = 0;
    for (uint32_t i = 0; i <= n; i++) {
        if (i < n && p[i] != ' ') { if (!((p[i] >= 'a' && p[i] <= 'z') || (p[i] >= '0' && p[i] <= '9'))) return 0; len++; continue; }
        if (len == 0 || len > TC_OPENS_NAME_MAX) return 0;
        names++;
        len = 0;
    }
    return names <= TC_OPENS_NAMES ? names : 0;
}
/* Returns the index of ext (lowercase, no dot) in the `opens` list of the cart, or -1. */
static inline int tc_cart_opens(const tc_cart_info *ci, const char *ext) {
    uint32_t n = 0, i = 0;
    int at = 0;
    while (ext[n]) n++;
    while (i < ci->opens.n) {
        uint32_t j = i;
        while (j < ci->opens.n && ci->opens.p[j] != ' ') j++;
        if (j - i == n && n) { uint32_t k = 0; while (k < n && ci->opens.p[i + k] == (uint8_t)ext[k]) k++; if (k == n) return at; }
        i = j + 1;
        at++;
    }
    return -1;
}
/* Checks the shape of a difficulty record and requires strict UTF-8 without control characters. */
int tc_cart_difficulty_ok(const uint8_t *p, uint32_t n);

const char *tc_cart_err_name(int err);

/* zlib-style CRC-32. Start with crc = 0 and pass the pieces in order. */
uint32_t tc_crc32_update(uint32_t crc, const uint8_t *p, uint32_t n);

/* Preset dictionary of TC_CART_FLAG_DICT1, from third_party/lua-dict. The CRC-32 identifies the dictionary. */
extern const uint8_t tc_dict_v1[];
extern const uint32_t tc_dict_v1_len, tc_dict_v1_crc32;

typedef struct { uint32_t out_len, in_used; } tc_inflate_res;
/* Raw inflate. Returns 0, TC_CART_INFLATE or TC_CART_NO_ROOM. res->in_used: number of src bytes consumed. dst is undefined on error. */
int tc_inflate(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap, tc_inflate_res *res);
/* tc_inflate with a preset dictionary (dict_len <= 32768). Back references can reach into dict as if dict preceded dst[0]. dict is not copied. */
int tc_inflate_dict(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap,
                    const uint8_t *dict, uint32_t dict_len, tc_inflate_res *res);
#endif
