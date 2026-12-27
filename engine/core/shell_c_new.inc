/* New games in "My games" are announced once. so.seen holds a 16-bit hash per game (FNV-1a of the key and the cart's CRC-32). */
static struct { uint16_t fresh[SC_ITEMS]; int nfresh, narrived, last; } nw;

static uint16_t seen_hash(int row) {
    uint32_t h = 0x811C9DC5u, crc = (uint32_t)tc_sys_num(row, SYS_CRC);
    for (const uint8_t *p = (const uint8_t *)tc_sys_text(row, SYS_KEY); *p; p++) h = (h ^ *p) * 0x01000193u;
    for (int i = 0; i < 4; i++) h = (h ^ ((crc >> (8 * i)) & 255u)) * 0x01000193u;
    return (uint16_t)h;
}
static int seen_has(const uint16_t *v, int n, uint16_t h) { for (int i = 0; i < n; i++) if (v[i] == h) return 1; return 0; }

static void note_seen(void) {
    static uint16_t rows[SC_ITEMS], now[SC_SEEN];
    const sc_shelf own = { SK_OWN, 0, 0 };
    const int all = collect(&own, rows, SC_ITEMS), n = all < SC_ITEMS ? all : SC_ITEMS;
    int nnow = 0, changed = !so.seen_valid;
    nw.nfresh = 0;
    for (int i = 0; i < n; i++) {
        uint16_t h = seen_hash(rows[i]);
        if (!seen_has(now, nnow, h) && nnow < SC_SEEN) now[nnow++] = h;
        if (so.seen_valid && !seen_has(so.seen, so.nseen, h)) { nw.fresh[nw.nfresh++] = rows[i]; changed = 1; }
    }
    for (int i = 1; i < nnow; i++) { uint16_t x = now[i]; int j = i; for (; j > 0 && now[j - 1] > x; j--) now[j] = now[j - 1]; now[j] = x; }
    if (nnow != so.nseen) changed = 1;
    memcpy(so.seen, now, sizeof now[0] * (size_t)nnow);
    so.nseen = nnow;
    so.seen_valid = 1;
    if (changed) save_state();
}

/* The id is the cart id, or "<target>/<name>" for a data cart. Returns -1 when no row matches. */
static int row_of_id(const char *id) {
    for (int i = 0; i < sc.count; i++) {
        if (is_version_row(i)) continue;
        if (!is_data(i)) { if (!strcmp(tc_sys_text(i, SYS_ID), id)) return i; continue; }
        const char *t = tc_sys_text(i, SYS_TARGET);
        size_t n = strlen(t);
        if (!strncmp(id, t, n) && id[n] == '/' && !strcmp(id + n + 1, tc_sys_text(i, SYS_NAME))) return i;
    }
    return -1;
}

static int note_played(void) {
    const char *last = tc_sys_last();
    const int row = last && strcmp(last, "launcher") ? row_of_id(last) : -1;
    if (row < 0) return -1;
    const char *key = tc_sys_text(row, SYS_KEY);
    if (sc.nrecent && !strcmp(sc.recent[0], key)) return row;
    char k[SC_KEY];
    snprintf(k, sizeof k, "%s", key);
    int at = 0;
    while (at < sc.nrecent && strcmp(sc.recent[at], k)) at++;
    if (at == sc.nrecent) at = sc.nrecent < SC_RECENT ? sc.nrecent++ : SC_RECENT - 1;
    for (; at > 0; at--) { memcpy(sc.recent[at], sc.recent[at - 1], SC_KEY); sc.when[at] = sc.when[at - 1]; }
    snprintf(sc.recent[0], SC_KEY, "%s", k);
    sc.when[0] = (uint32_t)tc_clock();
    save_state();
    return row;
}

static int becoming(int row) {
    if (!so.target[0] || !is_data(row) || strcmp(tc_sys_text(row, SYS_TARGET), so.target)) return 0;
    const char *n = tc_sys_text(row, SYS_NAME);
    return n[0] && !strncmp(so.name, n, strlen(n));
}

/* The page starts a game right after installing it. The `played` game counts as the last added. The player is not asked if no other game is new. */
static void take_arrivals(int played) {
    int last = -1;
    nw.narrived = 0;
    for (int i = 0; i < nw.nfresh; i++) {
        const int row = nw.fresh[i];
        if (row == played) last = row;
        else if (!becoming(row) && !tc_sys_fit(row)) { nw.narrived++; nw.last = row; }
    }
    if (last >= 0 && nw.narrived) { nw.narrived++; nw.last = last; }
}

static void select_own(int row) {
    nw.narrived = 0;
    for (int s = 0; s < sc.ns; s++) {
        if (sc.shelf[s].kind != SK_OWN) continue;
        enter_shelf(s);
        for (int i = 0; i < sc.ni; i++) if (sc.item[i] == row) sc.sel[s] = (uint8_t)i;
    }
    sv.mode = M_GAMES;
}

static void show_arrivals(void) { if (nw.narrived == 1) sv.mode = M_NEW; else select_own(nw.last); }

static void update_new(void) {
    const int it = nw.last, start = confirm();
    if (start || tc_btnp(TC_BTN_B)) {
        select_own(it);
        if (start) play(it);
        return;
    }
    tc_hints_begin();
    tc_hints_add("a", tc_sys_tr("запустить"));
    tc_hints_add("b", tc_sys_tr("на полку"));
    tc_hints_show(0);
}

static void draw_new(void) {
    title(tc_sys_text(nw.last, SYS_NAME), 0, 0);
    snprintf(sv.text, sizeof sv.text, "%s\n\n%s", tc_sys_tr("Игра установлена."), tc_sys_tr("Запустить сейчас?"));
    block(sv.text);
}
