/* The sys_* functions of api.def, which only the shell (the launcher cart) may call. */
#include <stdio.h>
#include <string.h>
#include "lua_glue.h"
#include "lualib.h"
#include "run.h"
#include "store.h"
#include "hib.h"
#include "modem_rx.h"
#include "help.h"
#include "cover.h"
#include "aot.h"

static int tc_sys_count(void);
static const char *tc_sys_text(int i, int what);
static int tc_sys_num(int i, int what);
static const char *tc_sys_fit(int i);
static const char *tc_sys_text_fit(const char *s, int w);
static int tc_sys_help(int i, int scroll);
static int tc_sys_cover(int i, int slot, int w, int h);
static int tc_sys_launch(const char *key);
static int tc_sys_delete(const char *key);
static int tc_sys_free(void);
static int tc_sys_st_scan(void);
static const char *tc_sys_st_text(int i, int what);
static int tc_sys_st_num(int i, int what);
static int tc_sys_st_volumes(void);
static const char *tc_sys_st_vol_name(int v);
static int tc_sys_st_vol_num(int v, int what);
static int tc_sys_rx_begin(void);
static void tc_sys_rx_end(void);
static int tc_sys_rx_wanted(void);
static int tc_sys_rx_state(int what);
static int tc_sys_rx_cart(int what);
static const char *tc_sys_rx_text(int what);
static int tc_sys_rx_install(void);
static int tc_sys_rx_code(void);
static int tc_sys_add_can(int way);
static void tc_sys_add(int way);
static int tc_sys_display(void);
static int tc_sys_shortcuts(int scroll);
static const char *tc_sys_tr(const char *ru);
#include "api_sys_lua.inc"

static char launch_key[TC_STORE_KEY_MAX + 1];

static char view_key[TC_STORE_KEY_MAX + 1];
static tc_help_text view;
static const tc_help_text *entry_view(const tc_store_entry *e);

static struct { char key[TC_STORE_KEY_MAX + 1]; char text[TC_CART_OPENS_MAX + 1]; const char *want; } opens_cache;

static int tc_sys_count(void) {
    view_key[0] = 0;
    opens_cache.key[0] = 0;
    return tc_store_scan();
}

static void opens_item(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len) {
    tc_cart_info ci;
    (void)builtin; (void)file_len;
    if (strcmp(key, opens_cache.want) || tc_cart_parse_header(header, header_len, &ci) || !ci.opens.n) return;
    memcpy(opens_cache.text, ci.opens.p, ci.opens.n);
    opens_cache.text[ci.opens.n] = 0;
}
static const char *entry_opens(const tc_store_entry *e) {
    if (e->type != TC_CART_WASM) return "";
    if (strcmp(opens_cache.key, e->key)) {
        opens_cache.text[0] = 0;
        opens_cache.want = e->key;
        tc_host_store_list(opens_item);
        snprintf(opens_cache.key, sizeof opens_cache.key, "%s", e->key);
    }
    return opens_cache.text;
}

static const char *tc_sys_text(int i, int what) {
    const tc_store_entry *e = tc_store_entry_at(i);
    if (!e) return NULL;
    switch (what) {
    case SYS_ID: return e->id;
    case SYS_KEY: return e->key;
    case SYS_NAME: return e->name;
    case SYS_TARGET: return e->target;
    case SYS_SHELF: return e->shelf;
    case SYS_OPENS: return entry_opens(e);
    case SYS_HOW: return entry_view(e)->how;
    default: return NULL;
    }
}

static const char *tc_sys_text_fit(const char *s, int w) {
    static char out[260];
    tc_text_fit(s, w, out, sizeof out);
    return out;
}

static const char *tc_sys_fit(int i) {
    static char why[TC_WHY_BYTES];
    const tc_store_entry *e = tc_store_entry_at(i);
    return e && tc_store_fits(e, why, sizeof why) ? why : NULL;
}

static void view_item(const char *key, int builtin, const uint8_t *header, uint32_t header_len, uint32_t file_len) {
    tc_cart_info ci;
    (void)builtin;
    (void)file_len;
    if (strcmp(key, view_key) || tc_cart_parse_header(header, header_len, &ci)) return;
    tc_help_from_header(&view, &ci);
}

static const tc_help_text *entry_view(const tc_store_entry *e) {
    if (strcmp(view_key, e->key)) {
        memset(&view, 0, sizeof view);
        snprintf(view_key, sizeof view_key, "%s", e->key);
        tc_host_store_list(view_item);
    }
    return &view;
}

/* Returns the largest scroll position. The cart does not need to be read or started. */
static int tc_sys_help(int i, int scroll) {
    const tc_store_entry *e = tc_store_entry_at(i);
    return e ? tc_help_draw(entry_view(e), scroll, NULL) : -1;
}

static int tc_sys_cover(int i, int slot, int w, int h) { return tc_cover_load(tc_store_entry_at(i), slot, w, h); }

static int dependents(const tc_store_entry *program) {
    int n = 0;
    for (int i = 0; tc_store_entry_at(i); i++) {
        const tc_store_entry *d = tc_store_entry_at(i);
        n += d->type == TC_CART_DATA && !strcmp(d->target, program->id);
    }
    return n;
}

static int tc_sys_num(int i, int what) {
    const tc_store_entry *e = tc_store_entry_at(i);
    if (!e) return -1;
    switch (what) {
    case SYS_TYPE: return e->type;
    case SYS_VERSION: return (int)e->version;
    case SYS_SIZE: return (int)e->file_len;
    case SYS_BUILTIN: return e->builtin;
    case SYS_DEPENDENTS: return e->type == TC_CART_DATA ? 0 : dependents(e);
    case SYS_CRC: return (int)e->crc32;
    default: return -1;
    }
}

static void launch_now(void) {
    uint8_t *file = tc_arena_file();                    /* Restart launches the same cart bytes from this buffer. tc_arena_file() ends a reception. */
    int32_t n = tc_store_read_loaded(launch_key, file, tc_board_now()->file_max);     /* Only the header of a ranged cart is read here (the body is read in pieces). A program is read without its machine code (aot.h). */
    if (n <= 0) tc_run_abort("shell", "the cartridge is gone from the store");
    else tc_cart_launch(file, (uint32_t)n);
}

const char *tc_launched_key(void) { return launch_key; }
int tc_relaunch(const char *key) {
    if (!key || strlen(key) > TC_STORE_KEY_MAX) return -1;
    snprintf(launch_key, sizeof launch_key, "%s", key);
    launch_now();
    return tc_run_error() ? -1 : 0;
}

/* The launch happens between frames, after the calling update. */
static int tc_sys_launch(const char *key) {
    int n = tc_store_scan();
    for (int i = 0; i < n; i++) {
        if (strcmp(tc_store_entry_at(i)->key, key)) continue;
        snprintf(launch_key, sizeof launch_key, "%s", key);
        tc_defer(launch_now);
        return 0;
    }
    return -1;
}

static int tc_sys_delete(const char *key) { return tc_store_delete(key); }
__attribute__((weak)) int tc_host_storage_scan(void) { return 0; }
__attribute__((weak)) int tc_host_storage_volumes(void) { return 0; }
__attribute__((weak)) void tc_host_storage_item(int i, tc_storage_item *out) { (void)i; *out = (tc_storage_item){ "", "", "", "", 0, TC_ST_FILE, 0 }; }
__attribute__((weak)) void tc_host_storage_volume(int v, tc_storage_volume *out) { (void)v; *out = (tc_storage_volume){ "", 0, 0 }; }
__attribute__((weak)) int tc_host_storage_delete(const char *key, int with_saves) { (void)key; (void)with_saves; return -1; }
#include "lang_shell.inc"

static int tc_sys_st_scan(void) { return tc_host_storage_scan(); }
static const char *tc_sys_st_text(int i, int what) {
    static const char *const KINDS[] = { "builtin", "cart", "data", "file", "saves", "snapshot" };
    tc_storage_item it;
    tc_host_storage_item(i, &it);
    switch (what) {
    case 0: return it.key;
    case 1: return it.name;
    case 2: return it.program;
    case 3: return it.saves;
    case 4: return it.kind < sizeof KINDS / sizeof *KINDS ? KINDS[it.kind] : "file";
    }
    return "";
}
static int tc_sys_st_num(int i, int what) {
    tc_storage_item it;
    tc_host_storage_item(i, &it);
    return what == 0 ? (int)(it.bytes > 0x7fffffffu ? 0x7fffffff : it.bytes) : what == 1 ? it.deletable : 0;
}
static int tc_sys_st_volumes(void) { return tc_host_storage_volumes(); }
static const char *tc_sys_st_vol_name(int v) { tc_storage_volume vol; tc_host_storage_volume(v, &vol); return vol.name; }
static int tc_sys_st_vol_num(int v, int what) {
    tc_storage_volume vol;
    tc_host_storage_volume(v, &vol);
    const uint32_t n = what == 0 ? vol.total : what == 1 ? vol.used : 0;
    return n > 0x7fffffffu ? 0x7fffffff : (int)n;
}
static int tc_sys_free(void) { uint32_t f = tc_host_store_free(); return f > 0x7fffffffu ? 0x7fffffff : (int)f; }

static uint8_t rx_wanted;

/* The receiver uses the arena's pool and file windows (arena.h). "active" marks its lease on them. Launching a cart ends the lease. */
void tc_shell_rx_request(void) {
    if (tc_modem_reset()) return;       /* A program holds the memory. The host must start the shell first. */
    rx_wanted = 1;
}

int tc_shell_rx_push48(const int16_t *s, int n) {
    tc_modem_st st;
    tc_modem_status(&st);
    if (!tc_modem_live() || st.done) return 0;
    tc_modem_push48(s, n);
    tc_modem_status(&st);
    return !st.done;
}

int tc_shell_rx_flush(void) {
    tc_modem_st st;
    tc_modem_flush();
    tc_modem_status(&st);
    return tc_modem_live() && st.done;
}
int tc_shell_rx_active(void) { return tc_modem_live(); }

static int tc_sys_rx_begin(void) {
    if (!tc_modem_live()) tc_modem_reset();
    return 0;
}
static void tc_sys_rx_end(void) { rx_wanted = 0; tc_modem_release(); }
static int tc_sys_rx_wanted(void) { int w = rx_wanted && tc_modem_live(); rx_wanted = 0; return w; }

static int tc_sys_rx_state(int what) {
    tc_modem_st st;
    tc_modem_status(&st);
    const uint8_t *p;
    uint32_t len;
    tc_cart_info ci;
    switch (what) {
    case SYS_RX_STATE: return st.state;
    case SYS_RX_PROFILE: return st.profile;
    case SYS_RX_SEGS_OK: return st.segs_ok;
    case SYS_RX_SEGS_BAD: return st.segs_bad;
    case SYS_RX_RANK: return st.rank;
    case SYS_RX_K: return st.k;
    case SYS_RX_PK_OK: return (int)st.pk_ok;
    case SYS_RX_PK_BAD: return (int)st.pk_bad;
    case SYS_RX_SECONDS: return (int)(st.samples / 16000);
    case SYS_RX_PARSE: return tc_modem_result(&p, &len) ? -1 : tc_cart_parse(p, len, &ci);
    default: return -1;
    }
}

static int rx_parse(tc_cart_info *ci) {
    const uint8_t *p;
    uint32_t len;
    return tc_modem_result(&p, &len) || tc_cart_parse(p, len, ci);
}

static int tc_sys_rx_cart(int what) {
    tc_cart_info ci;
    if (rx_parse(&ci)) return -1;
    switch (what) {
    case SYS_TYPE: return ci.type;
    case SYS_VERSION: return (int)ci.version;
    case SYS_SIZE: return (int)ci.total_len;
    case SYS_CRC: return (int)ci.crc32;
    default: return -1;
    }
}

static const char *tc_sys_rx_text(int what) {
    static tc_cart_info ci;
    if (rx_parse(&ci)) return NULL;
    return what == SYS_ID ? ci.id : what == SYS_NAME ? ci.name : what == SYS_TARGET ? ci.target : what == SYS_SHELF ? ci.shelf : NULL;
}

static int tc_sys_rx_code(void) {
    const uint8_t *p;
    uint32_t len;
    return !tc_modem_result(&p, &len) && tc_cart_system_code(p, len);
}
static int tc_sys_rx_install(void) {
    const uint8_t *p;
    uint32_t len;
    return tc_modem_result(&p, &len) ? TC_INSTALL_BAD_CART : tc_cart_install(p, len);
}

#include "shell_c_keys.inc"
#include "shell_c.inc"

static void extend(lua_State *L) {
    lua_pushglobaltable(L);
    luaL_setfuncs(L, api_sys_funcs, 0);
    for (const api_const *c = api_sys_consts; c->name; c++) {
        lua_pushinteger(L, c->value);
        lua_setfield(L, -2, c->name);
    }
    lua_pop(L, 1);
}

int tc_shell_run(const char *src, uint32_t len) { return tc_run_lua_shell(src, len, extend); }
