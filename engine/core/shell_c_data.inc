enum { SC_SHELVES = 48, SC_ITEMS = 256, SC_RECENT = 8, SC_ADD = 0xFFF0, SC_KEY = TC_STORE_KEY_MAX + 1, SC_TAG = TC_CART_SHELF_MAX + 1 };
enum { SK_RECENT, SK_OWN, SK_FEATURED, SK_NAMED, SK_PLATFORM, SK_ADD };
typedef struct { uint8_t kind; uint16_t at, n; } sc_shelf;

static struct {
    sc_shelf shelf[SC_SHELVES]; uint8_t ns, si, sel[SC_SHELVES];
    uint16_t item[SC_ITEMS], ni;
    int count, programs, data, builtin;
    char recent[SC_RECENT][SC_KEY], last[SC_KEY], shelf_key[SC_KEY];
    uint32_t when[SC_RECENT];
    uint8_t nrecent;
} sc;

static const char *trim_to(const char *s, char *out, int cap) {
    while (*s && (unsigned char)*s <= ' ') s++;
    int n = (int)strlen(s);
    while (n && (unsigned char)s[n - 1] <= ' ') n--;
    if (n > cap - 1) n = tc_utf8_cut(s, cap - 1);
    memcpy(out, s, (size_t)n);
    out[n] = 0;
    return out;
}
static const char *tag_of(int row, char *out) { return trim_to(tc_sys_text(row, SYS_SHELF), out, SC_TAG); }
static int lower_cmp(const char *a, const char *b) {
    for (;; a++, b++) {
        int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : (unsigned char)*a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : (unsigned char)*b;
        if (x != y || !x) return x - y;
    }
}

static int is_version_row(int i) { return !strncmp(tc_sys_text(i, SYS_KEY), "h/", 2); }
static int is_data(int i) { return tc_sys_num(i, SYS_TYPE) == TC_CART_DATA; }
static int program_of(const char *id) {
    for (int i = 0; i < sc.count; i++) if (!is_version_row(i) && !is_data(i) && !strcmp(tc_sys_text(i, SYS_ID), id)) return i;
    return -1;
}
static int is_platform(int p) {                                    /* Data carts of a Lua program are packs, not games, so a Lua program with data carts is not a platform. */
    if (tc_sys_num(p, SYS_TYPE) != TC_CART_WASM) return 0;
    if (tc_sys_text(p, SYS_OPENS)[0]) return 1;
    for (int i = 0; i < sc.count; i++)
        if (!is_version_row(i) && is_data(i) && !strcmp(tc_sys_text(i, SYS_TARGET), tc_sys_text(p, SYS_ID))) return 1;
    return 0;
}
/* Must match FEATURED_SHELVES and SHELF_ORDER, which web/build.sh gives the Lua launcher. */
static const char *const featured_tags[] = { "Featured" }, *const first_tags[] = { "Classics", "DOS" }, *const last_tags[] = { "Music", "Examples" };
static int in_list(const char *const *list, int n, const char *tag) { for (int i = 0; i < n; i++) if (!strcmp(list[i], tag)) return i; return -1; }
static int is_featured(const char *tag) { return in_list(featured_tags, 1, tag) >= 0; }
static int on_tag_shelf(int p) {
    if (!is_platform(p)) return 1;
    char a[SC_TAG], b[SC_TAG];
    if (!tag_of(p, a)[0]) return 0;
    for (int i = 0; i < sc.count; i++) if (!is_version_row(i) && !is_data(i) && !is_platform(i) && !strcmp(tag_of(i, b), a)) return 1;
    return 0;
}
static int shelf_program(int i) {
    if (!is_data(i)) return i;
    int p = program_of(tc_sys_text(i, SYS_TARGET));
    return p >= 0 && is_platform(p) ? p : -1;
}
static int find_key(const char *key) {
    for (int i = 0; i < sc.count; i++) if (!strcmp(tc_sys_text(i, SYS_KEY), key)) return i;
    return -1;
}
static int is_add(int it) { return it >= SC_ADD; }
static const char *add_name(int way) { return way == ADD_FILE ? tc_sys_tr("Выбрать файл") : way == ADD_SOUND ? tc_sys_tr("Принять звуком") : tc_sys_tr("Принять по Wi-Fi"); }
static const char *item_name(int it) { return is_add(it) ? add_name(it - SC_ADD) : tc_sys_text(it, SYS_NAME); }
static const char *item_key(int it) { return it == SC_ADD + ADD_FILE ? "+file" : it == SC_ADD + ADD_SOUND ? "+rx" : it == SC_ADD + ADD_WIFI ? "+wifi" : tc_sys_text(it, SYS_KEY); }

static int by_name(int a, int b) {
    int c = lower_cmp(item_name(a), item_name(b));
    return c ? c : strcmp(item_key(a), item_key(b));
}
static void sort_items(uint16_t *v, int n) {
    for (int i = 1; i < n; i++) {
        uint16_t x = v[i];
        int j = i;
        for (; j > 0 && by_name(v[j - 1], x) > 0; j--) v[j] = v[j - 1];
        v[j] = x;
    }
}

static int collect(const sc_shelf *sh, uint16_t *out, int cap) {
    int n = 0;
#define PUSH(v) do { if (out && n < cap) out[n] = (uint16_t)(v); n++; } while (0)
    char a[SC_TAG], b[SC_TAG];
    switch (sh->kind) {
    case SK_RECENT:
        for (int r = 0; r < sc.nrecent; r++) { int i = find_key(sc.recent[r]); if (i >= 0 && shelf_program(i) >= 0) PUSH(i); }
        break;
    case SK_OWN:
        for (int i = 0; i < sc.count; i++) {
            if (is_version_row(i) || tc_sys_num(i, SYS_BUILTIN) != TC_STORE_USER) continue;
            int p = shelf_program(i);
            if (p >= 0 && (p != i || on_tag_shelf(p))) PUSH(i);
        }
        break;
    case SK_FEATURED:
    case SK_NAMED:
        if (sh->kind == SK_NAMED) tag_of(sh->at, a);
        for (int i = 0; i < sc.count; i++) {
            if (is_version_row(i)) continue;
            int p = shelf_program(i);
            if (p < 0 || !on_tag_shelf(p)) continue;
            tag_of(p, b);
            if (sh->kind == SK_FEATURED ? is_featured(b) : !strcmp(a, b) && !is_featured(b) && (b[0] || tc_sys_num(p, SYS_BUILTIN) != TC_STORE_USER)) PUSH(i);
        }
        break;
    case SK_PLATFORM:
        for (int i = 0; i < sc.count; i++)
            if (!is_version_row(i) && is_data(i) && !strcmp(tc_sys_text(i, SYS_TARGET), tc_sys_text(sh->at, SYS_ID))) PUSH(i);
        break;
    case SK_ADD:
        for (int way = ADD_WIFI; way >= ADD_FILE; way--) if (tc_sys_add_can(way)) PUSH(SC_ADD + way);
        break;
    }
#undef PUSH
    return n;
}

static const char *shelf_name(const sc_shelf *sh, char *buf) {
    switch (sh->kind) {
    case SK_RECENT: return tc_sys_tr("Недавние");
    case SK_OWN: return tc_sys_tr("Мои игры");
    case SK_FEATURED: return tc_sys_tr("Лучшее");
    case SK_ADD: return tc_sys_tr("Добавить игру");
    case SK_PLATFORM:
        return !strcmp(tc_sys_text(sh->at, SYS_ID), "music") && tc_sys_num(sh->at, SYS_BUILTIN) != TC_STORE_USER ? tc_sys_tr("Музыка") : tc_sys_text(sh->at, SYS_NAME);
    case SK_NAMED:
        tag_of(sh->at, buf);
        return !buf[0] ? tc_sys_tr("Другие") : !strcmp(buf, "Classics") ? tc_sys_tr("Классика") : !strcmp(buf, "Examples") ? tc_sys_tr("Примеры") : buf;
    }
    return "";
}
static const char *shelf_key(const sc_shelf *sh, char *out) {
    char tag[SC_TAG];
    switch (sh->kind) {
    case SK_RECENT: return "recent";
    case SK_OWN: return "own";
    case SK_FEATURED: return "featured";
    case SK_ADD: return "add";
    case SK_PLATFORM: snprintf(out, SC_KEY, "p/%s", tc_sys_text(sh->at, SYS_ID)); return out;
    case SK_NAMED: snprintf(out, SC_KEY, "s/%s", tag_of(sh->at, tag)); return out;
    }
    return "";
}
static int shelf_rank(const sc_shelf *sh) {                       /* The shelf order must match the Lua launcher (00_data.lua). */
    char tag[SC_TAG];
    tag_of(sh->at, tag);
    if (!tag[0]) return sh->kind == SK_NAMED ? 101 : 100;
    const int first = in_list(first_tags, 2, tag), last = in_list(last_tags, 2, tag);
    return first >= 0 ? first : last >= 0 ? 102 + last : 100;
}
static int shelf_before(const sc_shelf *x, const sc_shelf *y) {
    char a[SC_TAG], b[SC_TAG], ka[SC_KEY], kb[SC_KEY];
    const int rx = shelf_rank(x), ry = shelf_rank(y);
    if (rx != ry) return rx < ry;
    int c = lower_cmp(shelf_name(x, a), shelf_name(y, b));
    return c ? c < 0 : strcmp(shelf_key(x, ka), shelf_key(y, kb)) < 0;
}
static void add_shelf(int kind, int at) {
    if (sc.ns < SC_SHELVES) sc.shelf[sc.ns++] = (sc_shelf){ (uint8_t)kind, (uint16_t)at, 0 };
}

static void note_seen(void);
static void scan_shelves(void) {
    sc.count = tc_sys_count();
    sc.programs = sc.data = sc.builtin = 0;
    sc.ns = 0;
    add_shelf(SK_RECENT, 0);
    add_shelf(SK_OWN, 0);
    add_shelf(SK_FEATURED, 0);
    int mid = sc.ns;
    for (int i = 0; i < sc.count; i++) {
        if (is_version_row(i)) continue;
        sc.builtin += tc_sys_num(i, SYS_BUILTIN) == TC_STORE_BUILTIN;
        if (is_data(i)) { sc.data++; continue; }
        sc.programs++;
        char a[SC_TAG], b[SC_TAG];
        const int named = on_tag_shelf(i);
        if (named && is_featured(tag_of(i, a))) continue;
        int found = 0;
        for (int s = mid; s < sc.ns && !found; s++)
            found = named ? sc.shelf[s].kind == SK_NAMED && !strcmp(tag_of(sc.shelf[s].at, a), tag_of(i, b)) : 0;
        if (!found) add_shelf(named ? SK_NAMED : SK_PLATFORM, i);
    }
    for (int i = mid + 1; i < sc.ns; i++) {
        sc_shelf x = sc.shelf[i];
        int j = i;
        for (; j > mid && shelf_before(&x, &sc.shelf[j - 1]); j--) sc.shelf[j] = sc.shelf[j - 1];
        sc.shelf[j] = x;
    }
    add_shelf(SK_ADD, 0);
    int kept = 0;
    for (int s = 0; s < sc.ns; s++) {
        sc.shelf[s].n = (uint16_t)collect(&sc.shelf[s], NULL, 0);
        if (sc.shelf[s].n) sc.shelf[kept++] = sc.shelf[s];
    }
    sc.ns = (uint8_t)kept;
    note_seen();
}

static void enter_shelf(int si) {
    sc.si = (uint8_t)si;
    const sc_shelf *sh = &sc.shelf[si];
    int n = collect(sh, sc.item, SC_ITEMS);
    sc.ni = (uint16_t)(n > SC_ITEMS ? SC_ITEMS : n);
    if (sh->kind != SK_RECENT && sh->kind != SK_ADD) sort_items(sc.item, sc.ni);
    if (sc.sel[si] >= sc.ni) sc.sel[si] = (uint8_t)(sc.ni ? sc.ni - 1 : 0);
}
static void select_item(const char *key) {
    for (int i = 0; i < sc.ni; i++) if (!strcmp(item_key(sc.item[i]), key)) { sc.sel[sc.si] = (uint8_t)i; return; }
}
static void reselect(const char *shelf, const char *item, int old_si) {
    char k[SC_KEY];
    if (!sc.ns) { sc.si = 0; sc.ni = 0; return; }
    int si = old_si < sc.ns ? old_si : sc.ns - 1;
    for (int s = 0; s < sc.ns; s++) if (!strcmp(shelf_key(&sc.shelf[s], k), shelf)) si = s;
    enter_shelf(si);
    if (item) select_item(item);
}

/* Save layout, as in 01_save.lua: u16 magic, last, shelf, u8 n×(ext,id), target, name, u8 start, u16 n×u16 hash, u8 n×(key, u32 clock, 0=none) */
enum { SC_MAGIC = 0x4C45, SC_OPENERS = 16, SC_EXT = TC_OPENS_NAME_MAX + 1, SC_ID = TC_CART_ID_MAX + 1, SC_FILE = TC_FILE_NAME_MAX + 1, SC_SEEN = 256 };
static struct {
    uint8_t n; char ext[SC_OPENERS][SC_EXT], id[SC_OPENERS][SC_ID];
    char target[SC_ID], name[SC_FILE]; uint8_t launch;               /* target "": no pending game from a file. launch: start the game when the game is in the catalog. */
    uint16_t seen[SC_SEEN]; int nseen, seen_valid;                   /* Hashes of seen games, ascending. seen_valid 0: a fresh save, all present games count as seen. */
} so;
static int save_str(int off, const char *s) {
    uint8_t n = (uint8_t)strlen(s);
    tc_save_put(off, &n, 1);
    tc_save_put(off + 1, s, n);
    return off + 1 + n;
}
static void save_state(void) {
    uint8_t magic[2] = { SC_MAGIC & 255, SC_MAGIC >> 8 };
    tc_save_put(0, magic, 2);
    int off = save_str(save_str(2, sc.last), sc.shelf_key);
    tc_save_put(off++, &so.n, 1);
    for (int i = 0; i < so.n; i++) off = save_str(save_str(off, so.ext[i]), so.id[i]);
    off = save_str(save_str(off, so.target), so.name);
    tc_save_put(off++, &so.launch, 1);
    const uint8_t ns[2] = { (uint8_t)so.nseen, (uint8_t)(so.nseen >> 8) };
    tc_save_put(off, ns, 2);
    off += 2;
    for (int i = 0; i < so.nseen; i++) { const uint8_t h[2] = { (uint8_t)so.seen[i], (uint8_t)(so.seen[i] >> 8) }; tc_save_put(off, h, 2); off += 2; }
    tc_save_put(off++, &sc.nrecent, 1);
    for (int r = 0; r < sc.nrecent; r++) {
        off = save_str(off, sc.recent[r]);
        const uint8_t t[4] = { (uint8_t)sc.when[r], (uint8_t)(sc.when[r] >> 8), (uint8_t)(sc.when[r] >> 16), (uint8_t)(sc.when[r] >> 24) };
        tc_save_put(off, t, 4);
        off += 4;
    }
}
static int load_str(int *off, char *out, int cap) {
    uint8_t n;
    if (tc_save_get(*off, &n, 1) || n >= cap || tc_save_get(*off + 1, out, n)) return -1;
    out[n] = 0;
    *off += 1 + n;
    return 0;
}
static void load_state(void) {
    uint8_t magic[2], n = 0;
    int off = 2;
    sc.last[0] = sc.shelf_key[0] = 0;
    sc.nrecent = 0;
    memset(&so, 0, sizeof so);
    if (tc_save_get(0, magic, 2) || magic[0] != (SC_MAGIC & 255) || magic[1] != SC_MAGIC >> 8) return;
    int bad = load_str(&off, sc.last, SC_KEY) || load_str(&off, sc.shelf_key, SC_KEY) || tc_save_get(off++, &n, 1);
    for (int i = 0; !bad && i < n; i++) {
        char ext[SC_EXT], id[SC_ID];
        bad = load_str(&off, ext, SC_EXT) || load_str(&off, id, SC_ID);
        if (!bad && so.n < SC_OPENERS) { memcpy(so.ext[so.n], ext, SC_EXT); memcpy(so.id[so.n], id, SC_ID); so.n++; }
    }
    uint8_t ns[2] = { 0, 0 };
    bad = bad || load_str(&off, so.target, SC_ID) || load_str(&off, so.name, SC_FILE) || tc_save_get(off++, &so.launch, 1) || tc_save_get(off, ns, 2);
    off += 2;
    const int nseen = ns[0] | ns[1] << 8;
    for (int i = 0; !bad && i < nseen; i++) {
        uint8_t h[2];
        bad = tc_save_get(off, h, 2);
        off += 2;
        if (!bad && so.nseen < SC_SEEN) so.seen[so.nseen++] = (uint16_t)(h[0] | h[1] << 8);
    }
    bad = bad || tc_save_get(off++, &n, 1);
    if (bad) { sc.last[0] = sc.shelf_key[0] = 0; memset(&so, 0, sizeof so); return; }
    so.seen_valid = 1;
    for (int r = 0; r < n && r < SC_RECENT && !load_str(&off, sc.recent[sc.nrecent], SC_KEY); r++) {
        uint8_t t[4];
        if (tc_save_get(off, t, 4)) break;
        off += 4;
        sc.when[sc.nrecent++] = (uint32_t)t[0] | (uint32_t)t[1] << 8 | (uint32_t)t[2] << 16 | (uint32_t)t[3] << 24;
    }
}

static void remember(const char *key) {
    char k[SC_KEY];
    snprintf(sc.last, SC_KEY, "%s", key);
    snprintf(sc.shelf_key, SC_KEY, "%s", shelf_key(&sc.shelf[sc.si], k));
    int at = 0;
    while (at < sc.nrecent && strcmp(sc.recent[at], key)) at++;
    if (at == sc.nrecent) at = sc.nrecent < SC_RECENT ? sc.nrecent++ : SC_RECENT - 1;
    for (; at > 0; at--) { memcpy(sc.recent[at], sc.recent[at - 1], SC_KEY); sc.when[at] = sc.when[at - 1]; }
    snprintf(sc.recent[0], SC_KEY, "%s", key);
    sc.when[0] = (uint32_t)tc_clock();
    save_state();
}
