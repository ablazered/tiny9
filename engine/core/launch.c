#include <stdio.h>
#include <string.h>
#include "run.h"
#include "store.h"
#include "lua_p8.h"
#include "help.h"
#include "aot.h"
#include "hib.h"
#include "expand.h"

static int bad_cart(const char *what, int err) {
    char msg[96];
    snprintf(msg, sizeof msg, "%s: %s", what, tc_cart_err_name(err));
    tc_run_abort("cart", msg);
    return err == TC_CART_NO_ROOM ? TC_LAUNCH_NO_ROOM : TC_LAUNCH_BAD_CART;
}

static int refuse(int code, const char *fmt, const char *arg) {
    char msg[96];
    snprintf(msg, sizeof msg, fmt, arg);
    tc_run_abort("cart", msg);
    return code;
}

/* Unpacks the body into the pool at *used (8-byte aligned) and advances *used. Set program if it keeps pointers into the pool while running. Taking the pool ends a reception that borrowed it. */
#include "lang_launch.inc"
#define LT(reason) tc_lang_reason(tc_lang(), reason)

static int unpack(const tc_cart_info *ci, uint32_t *used, uint8_t **out, int program) {
    uint8_t *pool = tc_arena_pool(program);
    uint32_t at = (*used + 7u) & ~7u;
    uint32_t cap = tc_board_now()->pool;
    if (at > cap) return TC_CART_NO_ROOM;
    int e = tc_cart_body(ci, pool + at, cap - at);
    *out = pool + at;
    *used = at + ci->raw_len;
    return e;
}

/* The unpacked body size is not checked here: unpacking returns TC_CART_NO_ROOM for a body that does not fit the pool. */
static int fits_needs(const tc_cart_info *ci, char *why, unsigned why_len) {
    const tc_board *b = tc_board_now();
    const tc_cart_needs *n = &ci->need;
    if ((ci->type == TC_CART_WASM || ci->type == TC_CART_DATA) && !b->wasm) {
        snprintf(why, why_len, "%s", LT(REASON_WASM));
        return TC_LAUNCH_NO_RUNTIME;
    }
    const int zone = ci->hints && b->h > TC_HINTS_ZONE_H ? TC_HINTS_ZONE_H : 0;
    if (n->min && (b->w < n->w || b->h - zone < n->h)) {
        snprintf(why, why_len, LT(REASON_SCREEN_MIN), (unsigned)n->w, (unsigned)n->h, (unsigned)b->w, (unsigned)(b->h - zone));
        return TC_LAUNCH_NO_SCREEN;
    }
    if (n->w && !n->min && !tc_fit_scale(b->w, b->h - zone, n->w, n->h)) {
        if (zone && tc_fit_scale(b->w, b->h, n->w, n->h))
            snprintf(why, why_len, LT(REASON_SCREEN_HINTS), (unsigned)n->w, (unsigned)n->h, (unsigned)zone, (unsigned)b->w, (unsigned)b->h);
        else snprintf(why, why_len, LT(REASON_SCREEN), (unsigned)n->w, (unsigned)n->h, (unsigned)b->w, (unsigned)b->h);
        return TC_LAUNCH_NO_SCREEN;
    }
    if ((uint32_t)n->heap_kb * 1024u > b->heap) {
        snprintf(why, why_len, LT(REASON_MEMORY), (unsigned)n->heap_kb, (unsigned)(b->heap / 1024u));
        return TC_LAUNCH_NO_MEMORY;
    }
    if ((uint32_t)n->pool_kb * 1024u > b->pool) {
        snprintf(why, why_len, LT(REASON_CODE), (unsigned)n->pool_kb, (unsigned)(b->pool / 1024u));
        return TC_LAUNCH_NO_MEMORY;
    }
    return 0;
}

int tc_cart_fits(const tc_cart_info *ci, char *why, unsigned why_len) {
    int r = fits_needs(ci, why, why_len);
    if (r) return r;
    const tc_board *b = tc_board_now();
    uint32_t big = ((ci->flags & TC_CART_FLAG_BLOBS) || ci->type == TC_CART_DATA) ? b->body_max : b->pool;
    int fits_here;
    if (ci->flags & TC_CART_FLAG_RANGED) { big = b->store; fits_here = ci->total_len <= big; }       /* A ranged body is never loaded, so only the store allowance limits its size. */
    else fits_here = ci->raw_len <= big && ci->load_len <= b->file_max;
    if (fits_here) return 0;
    snprintf(why, why_len, LT(REASON_BIG), (unsigned)((ci->raw_len + 1023u) / 1024u), (unsigned)(big / 1024u));
    return TC_LAUNCH_NO_ROOM;
}

int tc_store_fits(const tc_store_entry *e, char *why, unsigned why_len) {
    tc_cart_info ci = { .type = e->type, .flags = e->flags, .raw_len = e->raw_len, .total_len = e->file_len, .load_len = e->load_len, .hints = e->hints, .need = e->need };
    return tc_cart_fits(&ci, why, why_len);
}

static int fits(const tc_cart_info *ci) {
    char why[TC_WHY_BYTES];
    int r = fits_needs(ci, why, sizeof why);
    if (r) tc_run_abort("", why);
    return r;
}

/* Returns 1 for a WASM cart with machine code for the host's chip (aot.h). Installing such a cart needs the user's consent. */
__attribute__((weak)) int tc_host_aot_chip(void) { return 0; }
int tc_cart_system_code(const uint8_t *cart, uint32_t len) {
    int chip = tc_host_aot_chip();
    tc_cart_info ci;
    return chip && !tc_cart_parse_header(cart, len, &ci) && ci.aot.part_len && ci.aot.chip == chip && ci.aot.abi == TC_AOT_ABI;
}

/* body is NULL for a WASM program's machine code (aot.h), which the host puts in the pool. Returns 1 when the host does not run the code. */
static int start_program(const tc_cart_info *ci, const uint8_t *body) {
    tc_run_wasm_traits((ci->opens.n > 0 ? TC_WASM_OPENS : 0) | (ci->xflags & TC_CART_XFLAG_COMPILED || ci->aot.part_len ? TC_WASM_HEAVY : 0));
    tc_run_start_screen(ci->need.min ? 0 : ci->need.w, ci->need.min ? 0 : ci->need.h);
    int r = ci->type == TC_CART_WASM ? tc_run_wasm(body, body ? ci->raw_len : 0) : tc_run_lua((const char *)body, ci->raw_len);
    tc_run_start_screen(0, 0);
    return r == 1 ? 1 : r ? TC_LAUNCH_START_FAILED : 0;
}

/* key: store key of the cart file, for reading the machine-code part when the file in memory ends before that part. */
static int start_cart(const tc_cart_info *ci, const char *key, const char *what) {
    int r = 1;
    if (ci->type == TC_CART_WASM && tc_host_aot_chip()) {
        tc_aot_stage(ci, key);
        tc_store_release();                              /* The key is invalid after this call. Releasing the catalog rows frees heap for the program's memory block. */
        if (tc_aot_staged()) r = start_program(ci, NULL);
        tc_aot_stage(NULL, NULL);
    }
    if (r != 1) return r;
    uint32_t used = 0;
    uint8_t *body;
    int e = unpack(ci, &used, &body, 1);
    return e ? bad_cart(what, e) : start_program(ci, body);
}

static int launch_data(const tc_cart_info *data) {
    uint32_t plen = 0;
    const char *pkey = NULL;
    const uint8_t *pfile = tc_store_program(data->target, &plen, &pkey);
    if (!pfile) return refuse(TC_LAUNCH_NO_PROGRAM, "program '%s' is not installed", data->target);
    tc_cart_info prog;
    int e = tc_cart_parse(pfile, plen, &prog);
    if (e) return bad_cart("program cart", e);
    if (prog.type != TC_CART_WASM) return refuse(TC_LAUNCH_NOT_A_PROGRAM, "'%s' is not a WASM program cart", data->target);
    if ((e = fits(&prog))) return e;
    int ranged = (data->flags & TC_CART_FLAG_RANGED) != 0;     /* A ranged body is not loaded into the data window. The program reads the body with data_read(""). */
    uint8_t *dbody = ranged ? NULL : tc_arena_data();
    if (!ranged && (e = tc_cart_body(data, dbody, tc_board_now()->body_max))) return bad_cart("data cart", e);
    tc_help_stage(data->how.n || data->controls.n || data->difficulty.n ? data : &prog);
    tc_help_stage_hints(prog.hints);
    int kind = -1;
    if (data->file.n) {
        char ext[TC_OPENS_NAME_MAX + 1];
        memcpy(ext, data->file.p, data->file.n); ext[data->file.n] = 0;
        if (!prog.opens.n) return refuse(TC_LAUNCH_DATA_REFUSED, "the program opens no user's files%s", "");
        if ((kind = tc_cart_opens(&prog, ext)) < 0) kind = 0;     /* The chosen program gets a file with any extension. For an unlisted extension the program gets kind 0 and may refuse the file. */
    }
    char id[TC_SAVE_ID_MAX + 1];
    tc_store_data_key(data->target, data->name, id);
    tc_set_program_id(id);
    tc_expand_launched(data->name);
    int r = start_cart(&prog, pkey, "program cart");
    if (r) return r;
    r = kind < 0 ? tc_run_wasm_data(dbody, data->raw_len) : tc_run_wasm_file(dbody, data->raw_len, kind);
    return r ? TC_LAUNCH_DATA_REFUSED : 0;
}

/* Lua cart with blobs: the body is unpacked once into the data window. Only the code is copied to the pool. Blobs are read in place. */
static int launch_blobs(tc_cart_info *ci) {
    static tc_blob_table table;
    uint8_t *pool = tc_arena_pool(1);
    uint8_t *data = tc_arena_data();
    int e = tc_cart_body(ci, data, tc_board_now()->body_max);
    if (!e) e = tc_cart_blobs(data, ci->raw_len, &table);
    if (e) return bad_cart("cartridge", e);
    if (table.code_len > tc_board_now()->pool) return bad_cart("cartridge", TC_CART_NO_ROOM);
    memcpy(pool, data + table.code_off, table.code_len);
    tc_help_stage(ci);
    tc_set_program_id(ci->id);
    tc_run_start_screen(ci->need.min ? 0 : ci->need.w, ci->need.min ? 0 : ci->need.h);
    int r = tc_run_lua_data((const char *)pool, table.code_len, data, &table);
    tc_run_start_screen(0, 0);
    return r ? TC_LAUNCH_START_FAILED : 0;
}

static int launch(const uint8_t *buf, uint32_t len);

/* A data cart of blobs (TC_CART_FLAG_PACKS) has no program. Starting the cart starts its target Lua program, which calls data(name). */
static int launch_packs(const tc_cart_info *data) {
    uint32_t plen = 0;
    const uint8_t *pfile = tc_store_program(data->target, &plen, NULL);
    if (!pfile) return refuse(TC_LAUNCH_NO_PROGRAM, "program '%s' is not installed", data->target);
    tc_cart_info prog;
    int e = tc_cart_parse(pfile, plen, &prog);
    if (e) return bad_cart("program cart", e);
    if (prog.type != TC_CART_LUA) return refuse(TC_LAUNCH_NOT_A_PROGRAM, "'%s' is not a Lua program cart", data->target);
    return launch(pfile, plen);
}

static int launch(const uint8_t *buf, uint32_t len) {
    tc_run_clear_error();
    tc_expand_reset();
    tc_place_stage(TC_PLACE_GAME);
    tc_cart_info ci;
    int e = tc_cart_parse_header(buf, len, &ci);          /* A ranged cart is passed with only its header. */
    if (!e && !ci.body && !(ci.flags & TC_CART_FLAG_RANGED)) e = TC_CART_TRUNCATED;
    if (e) return bad_cart("cartridge", e);
    int r = fits(&ci);
    if (r) return r;
    if (ci.type == TC_CART_DATA) return ci.flags & TC_CART_FLAG_PACKS ? launch_packs(&ci) : launch_data(&ci);
    if (ci.flags & TC_CART_FLAG_BLOBS) return launch_blobs(&ci);
    tc_help_stage(&ci);
    tc_set_program_id(ci.id);
    if (ci.type == TC_CART_WASM && ci.opens.n > 0) tc_place_stage(TC_PLACE_NO_GAME);
    return start_cart(&ci, tc_launched_key(), "cartridge");
}

__attribute__((weak)) int tc_host_can_pick_file(void) { return 0; }
__attribute__((weak)) void tc_host_pick_file(void) {}

static char offered[TC_FILE_NAME_MAX + 1];      /* Name of the file that the host holds for the shell. An empty string means no file. */
static uint32_t offered_size;
__attribute__((weak)) void tc_host_file_open(const char *program_id) { (void)program_id; }
/* A long name is cut in the stem, not in the extension (dot and 1 to 8 letters or digits): the launcher picks the program by extension. */
void tc_file_offer(const char *name, uint32_t size) {
    if (!name) name = "";
    offered_size = size;
    const size_t len = strlen(name);
    size_t ext = len;
    for (size_t i = len; i > 0 && len - i <= 8; i--) {
        const char c = name[i - 1];
        if (c == '.') { if (len - i >= 1) ext = i - 1; break; }
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) break;
    }
    const size_t tail = len - ext;
    int n = (int)(len < TC_FILE_NAME_MAX ? len : TC_FILE_NAME_MAX);
    if ((size_t)n < len) {
        n = (int)(TC_FILE_NAME_MAX - tail);
        n = tc_utf8_cut(name, n);
        memcpy(offered, name, (size_t)n);
        memcpy(offered + n, name + ext, tail);
        offered[n + tail] = 0;
    } else {
        memcpy(offered, name, (size_t)n);
        offered[n] = 0;
    }
    tc_host_exit_to_shell();
}
const char *tc_file_name(void) { return offered[0] ? offered : NULL; }
int tc_file_size(void) { return offered[0] ? (int)offered_size : -1; }
int tc_file_open(const char *program_id) {
    if (!offered[0]) return -1;
    offered[0] = 0;
    tc_host_file_open(program_id);
    return 0;
}

static int cart_again(const void *buf, uint32_t len) { return tc_cart_launch(buf, len); }

static int launch_shell(const uint8_t *buf, uint32_t len) {
    if (tc_shell_kind() == TC_SHELL_C) return tc_shell_c_run();      /* The board's Lua heap is too small for the launcher cart, so the cart bytes are not read. */
    tc_run_clear_error();
    tc_cart_info ci;
    int e = tc_cart_parse(buf, len, &ci);
    if (e) return bad_cart("shell cartridge", e);
    if (ci.type != TC_CART_LUA || strcmp(ci.id, "launcher")) return refuse(TC_LAUNCH_NOT_A_PROGRAM, "'%s' is not the launcher cartridge", ci.name);
    uint32_t used = 0;
    uint8_t *body;
    if ((e = unpack(&ci, &used, &body, 0))) return bad_cart("shell cartridge", e);
    tc_help_stage(&ci);
    tc_set_program_id(ci.id);
    return tc_shell_run((const char *)body, ci.raw_len) ? TC_LAUNCH_START_FAILED : 0;
}

static int shell_again(const void *buf, uint32_t len) { return tc_run_shell(buf, len); }

int tc_run_shell(const uint8_t *buf, uint32_t len) {
    tc_place_stage(TC_PLACE_SHELL);
    int r = launch_shell(buf, len);
    tc_help_stage(NULL);
    tc_restart_note(shell_again, buf, len);
    return r;
}

__attribute__((weak)) void tc_host_launched(void) {}

int tc_cart_launch(const uint8_t *buf, uint32_t len) {
    int r = launch(buf, len);
#ifdef TC_ARENA_HOST
    if (!r) tc_store_release();                          /* Frees the catalog rows, which share the program's heap. The shell lists the store again when it starts. */
#endif
    tc_help_stage(NULL);
    tc_restart_note(cart_again, buf, len);
    tc_host_launched();
    return r;
}
