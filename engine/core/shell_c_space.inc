static struct { uint16_t row[SC_ITEMS]; int n, sel; uint8_t back; long used; char result[96]; } sp;       /* sv.step: 0 is the list, 1 is the delete question, 2 is the result (text in sp.result). */

static const char *space_name(int it) {
    static char b[TC_STORE_KEY_MAX + 24];
    if (!is_version_row(it)) return tc_sys_text(it, SYS_NAME);
    snprintf(b, sizeof b, "%s v%d", tc_sys_text(it, SYS_NAME), tc_sys_num(it, SYS_VERSION));
    return b;
}
static const char *space_what(int it) {
    static char b[TC_CART_ID_MAX + 40];
    const int type = tc_sys_num(it, SYS_TYPE);
    if (is_version_row(it)) return tc_sys_tr("старая версия");
    snprintf(b, sizeof b, "%s%s", type == TC_CART_DATA ? tc_sys_tr("данные для ") : tc_sys_tr("игра "), type == TC_CART_DATA ? tc_sys_text(it, SYS_TARGET) : kind(type));
    return b;
}
static int space_before(int a, int b) {
    const long x = tc_sys_num(a, SYS_SIZE), y = tc_sys_num(b, SYS_SIZE);
    return x != y ? x > y : strcmp(tc_sys_text(a, SYS_KEY), tc_sys_text(b, SYS_KEY)) < 0;
}
static void space_scan(void) {
    sp.n = 0; sp.used = 0;
    for (int i = 0; i < sc.count && sp.n < SC_ITEMS; i++) {
        if (tc_sys_num(i, SYS_BUILTIN) == TC_STORE_BUILTIN) continue;
        int at = sp.n++;
        while (at > 0 && space_before(i, sp.row[at - 1])) { sp.row[at] = sp.row[at - 1]; at--; }
        sp.row[at] = (uint16_t)i;
        sp.used += tc_sys_num(i, SYS_SIZE);
    }
    sp.sel = clamp(sp.sel, sp.n);
}
static void open_space(void) { sp.back = sv.mode; sp.sel = 0; sp.result[0] = 0; space_scan(); go_to(M_SPACE, 0); }

static void update_space(void) {
    if (sv.step == 2) {
        if (tc_btnp(TC_BTN_A) || tc_btnp(TC_BTN_B)) sv.step = 0;
        keys(tc_sys_tr("дальше"), tc_sys_tr("дальше"), NULL, NULL);
    } else if (sv.step == 1) {
        if (tc_btnp(TC_BTN_B)) sv.step = 0;
        if (tc_btnp(TC_BTN_A)) {
            char key[SC_KEY];                                          /* A copy of the key, because tc_sys_delete() scans the catalog again. */
            snprintf(key, sizeof key, "%s", tc_sys_text(sp.row[sp.sel], SYS_KEY));
            const int r = tc_sys_delete(key);
            if (r > 0) snprintf(sp.result, sizeof sp.result, tc_sys_tr("Удалено. Данных без игры: %d"), r);
            else snprintf(sp.result, sizeof sp.result, "%s", r < 0 ? tc_sys_tr("Не удалось удалить") : tc_sys_tr("Удалено"));
            rescan(NULL);
            space_scan();
            sv.step = 2;
        }
        keys(tc_sys_tr("удалить"), tc_sys_tr("отмена"), NULL, NULL);
    } else {
        sp.sel = clamp(sp.sel + moved(), sp.n);
        if (tc_btnp(TC_BTN_A) && sp.n > 0) sv.step = 1;
        if (tc_btnp(TC_BTN_B)) sv.mode = sp.back;
        keys(sp.n > 0 ? tc_sys_tr("удалить") : NULL, tc_sys_tr("назад"), NULL, sp.n > 1 ? tc_sys_tr("выбор") : NULL);
    }
}

static void draw_space(void) {
    char q[200];
    const int ask = sv.step == 1 && sp.n > 0;
    title(tc_sys_tr("Память"), sp.n > 0 ? sp.sel + 1 : 0, sp.n);
    if (ask) snprintf(q, sizeof q, "%s: %s\n%s", space_name(sp.row[sp.sel]), space_what(sp.row[sp.sel]), tc_sys_tr("A ещё раз: удалить"));
    else if (sv.step == 2) snprintf(q, sizeof q, "%s", sp.result);
    if (ask || sv.step == 2) {                                         /* The list and the question or result do not both fit on a 128x64 display. */
        block(q);
        return;
    }
    snprintf(q, sizeof q, "%s%s%s%s", tc_sys_tr("Занято: "), kb(sp.used), tc_sys_tr(", свободно: "), kb(tc_sys_free()));
    const int lines = tc_textbox(q, (int)strlen(q), 2, L.y0, L.w - 4, 0, 0);
    tc_textbox(q, (int)strlen(q), 2, L.y0, L.w - 4, 0, 1);
    if (sp.n == 0) { put(2, L.y0 + lines * L.ch, L.w - 4, tc_sys_tr("Своих игр нет")); return; }
    const int rows = L.rows - lines;
    if (rows < 1) return;
    const int top = sp.n <= rows ? 0 : (sp.sel - rows / 2 < 0 ? 0 : sp.sel - rows / 2 > sp.n - rows ? sp.n - rows : sp.sel - rows / 2);
    L.bar = sp.n > rows ? 4 : 0;
    for (int r = 0; r < rows && top + r < sp.n; r++) {
        const int y = L.y0 + (lines + r) * L.ch;
        const char *size = kb(tc_sys_num(sp.row[top + r], SYS_SIZE));
        const int sw = tc_text_width(size);
        if (top + r == sp.sel) { tc_rectfill(0, y, L.w - L.bar, L.ch); tc_color(0); }
        put(2, y, L.w - L.bar - 4 - sw - L.cw, space_name(sp.row[top + r]));
        tc_text(size, L.w - L.bar - 2 - sw, y);
        tc_color(1);
    }
    if (sp.n > rows) {
        const int hgt = rows * L.ch, th = hgt * rows / sp.n < 3 ? 3 : hgt * rows / sp.n, y0 = L.y0 + lines * L.ch;
        tc_rect(L.w - 3, y0, 3, hgt);
        tc_rectfill(L.w - 3, y0 + (hgt - th) * top / (sp.n - rows), 3, th);
    }
}
