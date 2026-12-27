/* The screen for a file without a program. It lists the programs that open files. The choice is remembered per extension. */
enum { OPEN_POLL = 30, OPEN_TRIES = 20 };                           /* OPEN_POLL is in frames. All OPEN_TRIES polls together take about 10 s. */
static struct {
    char name[SC_FILE], ext[SC_EXT];
    long size;                                                      /* File size in bytes, -1 when the host does not give the size */
    uint16_t prog[SC_ITEMS]; int n, sel, ask, poll, tries;
} op;

static int declares(int p) {
    const char *o = tc_sys_text(p, SYS_OPENS);
    size_t n = strlen(op.ext);
    for (const char *w = o; n && *w; w += strcspn(w, " "), w += *w == ' ')
        if (strcspn(w, " ") == n && !strncmp(w, op.ext, n)) return 1;
    return 0;
}
static int remembered(void) {
    for (int i = 0; op.ext[0] && i < so.n; i++)
        if (!strcmp(so.ext[i], op.ext)) { int p = program_of(so.id[i]); return p >= 0 && tc_sys_text(p, SYS_OPENS)[0] && is_platform(p) && !on_tag_shelf(p) && !tc_sys_fit(p) ? p : -1; }
    return -1;
}
static void open_file(const char *name) {
    snprintf(op.name, sizeof op.name, "%s", name);
    op.size = tc_file_size();
    const char *dot = strrchr(name, '.');
    size_t n = dot ? strlen(dot + 1) : 0;
    op.ext[0] = 0;
    for (size_t i = 0; i < n; i++) {                                /* An extension is 1 to 8 ASCII letters and digits at the end of the name, the same rule as in the host. */
        const char c = dot[1 + i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) n = 0;
    }
    if (n && n < SC_EXT) for (size_t i = 0; i <= n; i++) op.ext[i] = (char)(dot[1 + i] >= 'A' && dot[1 + i] <= 'Z' ? dot[1 + i] + 32 : dot[1 + i]);
    op.n = op.sel = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < sc.count && op.n < SC_ITEMS; i++)
            if (!is_version_row(i) && !is_data(i) && tc_sys_text(i, SYS_OPENS)[0] && is_platform(i) && !on_tag_shelf(i) && !tc_sys_fit(i) && declares(i) == !pass) op.prog[op.n++] = (uint16_t)i;
    if (!op.n) { tc_file_open(NULL); return; }                     /* NULL refuses the file. */
    int split = 0;
    while (split < op.n && declares(op.prog[split])) split++;
    sort_items(op.prog, split);
    sort_items(op.prog + split, op.n - split);
    op.ask = remembered();
    sv.mode = op.ask >= 0 ? M_ASK : M_OPEN;
}
static void answer(int launch) {
    const char *id = tc_sys_text(op.ask, SYS_ID);
    int at = 0;
    while (at < so.n && strcmp(so.ext[at], op.ext)) at++;
    if (op.ext[0] && at < SC_OPENERS) { snprintf(so.ext[at], SC_EXT, "%s", op.ext); snprintf(so.id[at], SC_ID, "%s", id); if (at == so.n) so.n++; }
    snprintf(so.target, sizeof so.target, "%s", id);
    snprintf(so.name, sizeof so.name, "%.*s", (int)(op.ext[0] ? strlen(op.name) - strlen(op.ext) - 1 : strlen(op.name)), op.name);
    so.launch = (uint8_t)launch;
    save_state();
    op.poll = op.tries = 0;
    sv.mode = M_GAMES;
    tc_file_open(id);
}

/* The host cuts a long name, so the longest game name that the file name begins with also matches */
static void find_focus(void) {
    if (!so.target[0]) return;
    int si = -1, best = -1;
    size_t best_len = 0;
    for (int s = 0; s < sc.ns && si < 0; s++) if (sc.shelf[s].kind == SK_OWN) si = s;
    if (si < 0) return;
    uint16_t items[SC_ITEMS];
    int n = collect(&sc.shelf[si], items, SC_ITEMS);
    for (int i = 0; i < n && i < SC_ITEMS; i++) {
        const char *nm = tc_sys_text(items[i], SYS_NAME);
        size_t len = strlen(nm);
        if (!len || strcmp(tc_sys_text(items[i], SYS_TARGET), so.target)) continue;
        if (!strcmp(nm, so.name)) { best = items[i]; break; }
        if (!strncmp(so.name, nm, len) && len > best_len) { best = items[i]; best_len = len; }
    }
    if (best < 0) return;
    const int launch = so.launch;
    so.target[0] = 0;
    save_state();
    if (sv.mode != M_SHELVES && sv.mode != M_GAMES) return;
    enter_shelf(si);
    for (int i = 0; i < sc.ni; i++) if (sc.item[i] == best) sc.sel[si] = (uint8_t)i;
    sv.mode = M_GAMES;
    if (launch) play(best);
}
static void open_check(void) {
    const char *f = tc_file_name();
    if (f && ((sv.mode != M_OPEN && sv.mode != M_ASK) || strcmp(f, op.name))) open_file(f);
    if (!so.target[0] || ++op.poll < OPEN_POLL) return;
    op.poll = 0;
    if (++op.tries > OPEN_TRIES) { so.target[0] = 0; save_state(); return; }
    rescan(sc.ni ? item_key(sc.item[sc.sel[sc.si]]) : NULL);          /* Rescan on every poll: a file that replaces a game of the same name does not change the number of carts. */
    find_focus();
}

static void update_open(void) {
    op.sel = listed(op.sel, op.n);
    if (tc_btnp(TC_BTN_B)) { tc_file_open(NULL); sv.mode = M_GAMES; return; }
    if (confirm()) { op.ask = op.prog[op.sel]; sv.mode = M_ASK; }
    keys(tc_sys_tr("выбрать"), tc_sys_tr("отмена"), NULL, NULL);
}
static void update_ask(void) {
    if (confirm()) return answer(1);
    if (tc_btnp(TC_BTN_B)) return answer(0);
    if (tc_btnp(TC_BTN_SELECT)) sv.mode = M_OPEN;
    tc_hints_begin();
    tc_hints_add("a", tc_sys_tr("запустить"));
    tc_hints_add("b", tc_sys_tr("на полку"));
    tc_hints_add("select", tc_sys_tr("другая"));
    tc_hints_show(0);
}

static void draw_open(void) {
    char t[160];
    snprintf(t, sizeof t, tc_sys_tr("Открыть %s"), op.name);
    title(t, op.sel + 1, op.n);
    L.bar = op.n > L.rows ? 4 : 0;
    int top = first_row(op.n, op.sel);
    for (int r = 0; r < L.rows && top + r < op.n; r++) {
        snprintf(t, sizeof t, ".%s", op.ext);
        row(r, top + r == op.sel, tc_sys_text(op.prog[top + r], SYS_NAME), declares(op.prog[top + r]) ? t : NULL);
    }
    scroll_bar(op.n, top);
}
static void draw_ask(void) {
    char q[200];
    title(op.name, 0, 0);
    int n = snprintf(q, sizeof q, tc_sys_tr("Откроется в программе %s."), tc_sys_text(op.ask, SYS_NAME));
    if (op.size >= 0) n += snprintf(q + n, sizeof q - (size_t)n, "\n%s%s", tc_sys_tr("Размер: "), kb(op.size));
    snprintf(q + n, sizeof q - (size_t)n, "\n\n%s", tc_sys_tr("Запустить сейчас?"));
    snprintf(sv.text, sizeof sv.text, "%s", q);
    block(sv.text);
}
