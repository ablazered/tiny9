/* C shell for a board whose Lua heap is too small for the launcher cart (tc_board.shell). Text only, from 96x64, no icons, no version rollback. */
#include "lua_p8.h"
#include "tc_state.h"
#include "shell_c_data.inc"
enum { M_SHELVES, M_GAMES, M_HELP, M_INFO, M_CONSOLE, M_KEYS, M_RX, M_SPACE, M_OPEN, M_ASK, M_NEW };

static struct {
    uint8_t mode, back, step;           /* step belongs to the info screen: 0 view, 1 delete confirmation, 2 result. */
    uint16_t cur;
    int scroll, max;
    char text[640];
} sv;
static struct { int w, h, cw, ch, y0, rows, bar; } L;

static void lay(void) {
    L.w = tc_width(); L.h = tc_height();
    tc_font(L.w >= 240 && L.h >= 160 ? 2 : L.h >= 120 ? 1 : 0);
    L.cw = tc_font_w(); L.ch = tc_font_h();
    L.y0 = L.ch + 3;
    L.rows = (L.h - L.y0) / L.ch;
    if (L.rows < 1) L.rows = 1;
}

static void put(int x, int y, int maxw, const char *s) {
    char b[200];
    if (maxw < L.cw) return;
    tc_text_fit(s, maxw, b, sizeof b);
    tc_text(b, x, y);
}

static void title(const char *s, int at, int of) {
    char m[16] = "";
    int mw = 0;
    if (of > 0) { snprintf(m, sizeof m, "%d/%d", at, of); mw = tc_text_width(m) + L.cw; }
    put(2, 0, L.w - 4 - mw, s);
    if (mw) tc_text(m, L.w - 2 - (mw - L.cw), 0);
    tc_hline(0, L.w - 1, L.ch + 1);
}

static void scroll_bar(int total, int top) {
    if (total <= L.rows) return;
    int hgt = L.rows * L.ch, th = hgt * L.rows / total;
    if (th < 3) th = 3;
    tc_rect(L.w - 3, L.y0, 3, hgt);
    tc_rectfill(L.w - 3, L.y0 + (hgt - th) * top / (total - L.rows), 3, th);
}

static int first_row(int n, int sel) {
    int top = sel - L.rows / 2;
    return top > n - L.rows ? (n - L.rows > 0 ? n - L.rows : 0) : top < 0 ? 0 : top;
}

static void row(int r, int sel, const char *s, const char *right) {
    int y = L.y0 + r * L.ch, rw = right ? tc_text_width(right) : 0;
    if (sel) { tc_rectfill(0, y, L.w - L.bar, L.ch); tc_color(0); }
    put(2, y, L.w - L.bar - 4 - (rw ? rw + L.cw : 0), s);
    if (rw) tc_text(right, L.w - L.bar - 2 - rw, y);
    tc_color(1);
}

static void add(const char *a, const char *b) {
    size_t n = strlen(sv.text);
    snprintf(sv.text + n, sizeof sv.text - n, "%s%s%s", n ? "\n" : "", a, b);
}
static const char *num(long v) { static char b[16]; snprintf(b, sizeof b, "%ld", v); return b; }
static const char *kb(long n) {
    static char two[2][32];                                     /* Two buffers, because one text can hold two sizes. */
    static uint8_t at;
    char *b = two[at ^= 1];
    const char *mark = tc_sys_tr(","), *unit = n < 1024 ? tc_sys_tr("Б") : n < 1048576 ? tc_sys_tr("КБ") : tc_sys_tr("МБ");
    if (n < 1024) snprintf(b, sizeof two[0], "%ld %s", n, unit);
    else if (n < 1048576) snprintf(b, sizeof two[0], "%ld%s%ld %s", n / 1024, mark, n % 1024 * 10 / 1024, unit);
    else snprintf(b, sizeof two[0], "%ld%s%ld %s", n / 1048576, mark, n % 1048576 * 10 / 1048576, unit);
    return b;
}
static const char *kind(int t) { return t == TC_CART_WASM ? "C" : t == TC_CART_LUA ? "Lua" : tc_sys_tr("данные"); }

static void info_text(void) {
    char t[SC_TAG + 8], what[96];
    const int it = sv.cur, type = tc_sys_num(it, SYS_TYPE), v = tc_sys_num(it, SYS_VERSION);
    const char *fit = tc_sys_fit(it);
    sv.text[0] = 0;
    snprintf(what, sizeof what, "%s%s", type == TC_CART_DATA ? tc_sys_tr("данные для ") : tc_sys_tr("игра "), type == TC_CART_DATA ? tc_sys_text(it, SYS_TARGET) : kind(type));
    add(tc_sys_tr("Тип: "), what);
    add(tc_sys_tr("Версия содержимого: "), v > 0 ? num(v) : tc_sys_tr("нет"));
    add(tc_sys_tr("Размер: "), kb(tc_sys_num(it, SYS_SIZE)));
    const int layer = tc_sys_num(it, SYS_BUILTIN);
    add(tc_sys_tr("Где: "), layer == TC_STORE_BUILTIN ? tc_sys_tr("встроенная") : layer == TC_STORE_WITH_IMAGE ? tc_sys_tr("записана с прошивкой") : tc_sys_tr("установлена тобой"));
    add(tc_sys_tr("Полка: "), shelf_name(&sc.shelf[sc.si], t));
    if (fit) add(tc_sys_tr("Не подходит: "), fit);
    add(tc_sys_tr("Ключ: "), tc_sys_text(it, SYS_KEY));
    if (type != TC_CART_DATA) add(tc_sys_tr("Данных для неё: "), num(tc_sys_num(it, SYS_DEPENDENTS)));
}

static int own_games(void) {
    for (int i = 0; i < sc.ns; i++) if (sc.shelf[i].kind == SK_OWN) return sc.shelf[i].n;
    return 0;
}
static void console_text(void) {
    char t[24];
    sv.text[0] = 0;
    add(tc_sys_tr("Версия Tiny9: "), num(TC_ENGINE_VERSION));
    snprintf(t, sizeof t, "%d×%d", tc_phys_w(), tc_phys_h());
    add(tc_sys_tr("Экран: "), t);
    add(tc_sys_tr("Свободно для игр: "), kb(tc_sys_free()));
    add(tc_sys_tr("Своих игр: "), num(own_games()));
}

static void block(const char *s) {
    int len = (int)strlen(s), w = L.w - 8, lines = tc_textbox(s, len, 2, L.y0, w, 0, 0);
    tc_clip(0, L.y0, L.w, L.rows * L.ch);
    tc_textbox(s, len, 2, L.y0 - sv.scroll * L.ch, w, 0, 1);
    tc_clip_reset();
    L.bar = 4;
    scroll_bar(lines, sv.scroll);
    sv.max = lines > L.rows ? lines - L.rows : 0;
}

static void draw_info(void) {
    char q[120];
    const int deps = tc_sys_num(sv.cur, SYS_DEPENDENTS);
    title(tc_sys_text(sv.cur, SYS_NAME), 0, 0);
    if (sv.step == 0) info_text();
    else if (sv.step == 1) {
        if (deps > 0) snprintf(q, sizeof q, tc_sys_tr("Данные (%d) останутся без игры"), deps);
        else snprintf(q, sizeof q, "%s", tc_sys_tr("Игра будет удалена"));
        snprintf(sv.text, sizeof sv.text, "%s\n%s", q, tc_sys_tr("A ещё раз: удалить"));
    }
    block(sv.text);
}

static void draw_shelves(void) {
    char nb[SC_TAG];
    title(tc_sys_tr("Игры"), sc.si + 1, sc.ns);
    L.bar = sc.ns > L.rows ? 4 : 0;
    int top = first_row(sc.ns, sc.si);
    for (int r = 0; r < L.rows && top + r < sc.ns; r++) {
        const sc_shelf *sh = &sc.shelf[top + r];
        row(r, top + r == sc.si, shelf_name(sh, nb), num(sh->n));
    }
    scroll_bar(sc.ns, top);
}

static void draw_games(void) {
    char nb[SC_TAG];
    int sel = sc.sel[sc.si], top = first_row(sc.ni, sel);
    title(shelf_name(&sc.shelf[sc.si], nb), sel + 1, sc.ni);
    L.bar = sc.ni > L.rows ? 4 : 0;
    for (int r = 0; r < L.rows && top + r < sc.ni; r++) {
        int it = sc.item[top + r];
        row(r, top + r == sel, item_name(it), !is_add(it) && tc_sys_fit(it) ? "!" : NULL);
    }
    scroll_bar(sc.ni, top);
}
static struct { uint8_t step; int code, parse; } rx;             /* step: 0 listening, 1 asks to install, 2 result, 3 received data is not a cart, 4 second confirmation for a cart with machine code */

static const struct { int code; const char *ru; } install_result[] = {
    { 0, "Установлена" }, { 1, "Обновлена до новой версии" }, { 2, "Такая игра уже установлена" },
    { -1, "Не установлена: повреждена" }, { -2, "Нужна более новая версия Tiny9." }, { -3, "Не установлена: имя занято системой" },
    { -4, "Не установлена: слишком большая" }, { -5, "Не установлена: нет места" }, { -7, "Не установлена: на устройстве версия новее" },
    { -8, "Не установлена: та же версия, но другое содержимое" }, { -9, "Не установлена: браузер не смог записать" },
};

static void keys(const char *a, const char *b, const char *x, const char *ud);
static void rx_open(void) {
    tc_sys_rx_begin();
    if (sv.mode != M_RX) sv.back = sv.mode;
    sv.mode = M_RX;
    rx.step = 0;
}

static void take_arrivals(int played);
static void rx_leave(int installed) {
    char k[SC_KEY], item[SC_KEY] = "";
    tc_sys_rx_end();
    shelf_key(&sc.shelf[sc.si], k);
    if (sc.ni) snprintf(item, sizeof item, "%s", item_key(sc.item[sc.sel[sc.si]]));
    scan_shelves();
    reselect(k, item[0] ? item : NULL, sc.si);
    if (installed) take_arrivals(-1);
    sv.mode = sv.back;
}

static void rx_update(void) {
    if (rx.step == 0) {
        if (tc_btnp(TC_BTN_B)) return rx_leave(0);
        if (tc_sys_rx_state(SYS_RX_STATE) == 2) { rx.parse = tc_sys_rx_state(SYS_RX_PARSE); rx.step = rx.parse == 0 ? 1 : 3; }
        keys(NULL, tc_sys_tr("отмена"), NULL, NULL);
    } else if (rx.step == 1) {
        if (tc_btnp(TC_BTN_B)) return rx_leave(0);
        if (tc_btnp(TC_BTN_A)) {
            if (tc_sys_rx_code()) rx.step = 4;                    /* Every received cart with machine code needs a second confirmation, also a new version of an installed cart. */
            else { rx.code = tc_sys_rx_install(); rx.step = 2; }
        }
        keys(tc_sys_tr("установить"), tc_sys_tr("нет"), NULL, NULL);
    } else if (rx.step == 4) {
        if (tc_btnp(TC_BTN_B)) return rx_leave(0);
        if (tc_btnp(TC_BTN_A)) { rx.code = tc_sys_rx_install(); rx.step = 2; }
        keys(tc_sys_tr("да"), tc_sys_tr("нет"), NULL, NULL);
    } else {
        if (tc_btnp(TC_BTN_A) || tc_btnp(TC_BTN_B)) return rx_leave(rx.step == 2 && rx.code >= 0);
        keys(tc_sys_tr("дальше"), tc_sys_tr("дальше"), NULL, NULL);
    }
}

static void rx_cart_text(void) {
    char what[160];
    const int type = tc_sys_rx_cart(SYS_TYPE), v = tc_sys_rx_cart(SYS_VERSION);
    snprintf(what, sizeof what, "%s%s, %s%s%s%s", type == TC_CART_DATA ? tc_sys_tr("данные для ") : tc_sys_tr("игра "), type == TC_CART_DATA ? tc_sys_rx_text(SYS_TARGET) : kind(type),
             v > 0 ? tc_sys_tr("версия ") : "", v > 0 ? num(v) : "", v > 0 ? ", " : "", kb(tc_sys_rx_cart(SYS_SIZE)));
    sv.text[0] = 0;
    add(tc_sys_rx_text(SYS_NAME), "");
    add(what, "");
    if (rx.step == 1) { add(tc_sys_tr("Установить?"), ""); add(tc_sys_tr("A  да      B  нет"), ""); return; }
    const char *r = NULL;
    for (unsigned i = 0; i < sizeof install_result / sizeof *install_result; i++) if (install_result[i].code == rx.code) r = tc_sys_tr(install_result[i].ru);
    if (r) add(r, "");
    else add(tc_sys_tr("Код "), num(rx.code));
}

static void rx_listening_text(void) {
    const int st = tc_sys_rx_state(SYS_RX_STATE), ok = tc_sys_rx_state(SYS_RX_SEGS_OK), bad = tc_sys_rx_state(SYS_RX_SEGS_BAD);
    const int rank = tc_sys_rx_state(SYS_RX_RANK), k = tc_sys_rx_state(SYS_RX_K), p = tc_sys_rx_state(SYS_RX_PROFILE), secs = tc_sys_rx_state(SYS_RX_SECONDS);
    char t[96];
    sv.text[0] = 0;
    add(st == 1 ? tc_sys_tr("идёт сегмент") : ok + bad > 0 ? tc_sys_tr("жду следующий сегмент") : tc_sys_tr("поиск сигнала"), "");
    snprintf(t, sizeof t, "%s%d/%d  %d%s", tc_sys_tr("сегм "), ok, bad, secs, tc_sys_tr(" с"));
    add(t, "");
    if (k > 0) { snprintf(t, sizeof t, tc_sys_tr("независимых пакетов %d из %d"), rank, k); add(t, ""); }
    else add(tc_sys_tr("пакетов пока нет"), "");
    add(tc_sys_tr("Профиль: "), p == 0 ? tc_sys_tr("F (файл)") : p == 1 ? tc_sys_tr("A (воздух)") : tc_sys_tr("ещё не определён"));
}

static void rx_draw(void) {
    const int k = tc_sys_rx_state(SYS_RX_K), rank = tc_sys_rx_state(SYS_RX_RANK);
    if (rx.step == 0) {
        const int bh = L.ch >= 12 ? 10 : 6, by = L.h - bh - 1, keep = L.rows;
        title(tc_sys_tr("Принять звуком"), 0, 0);
        rx_listening_text();
        L.rows = (by - 1 - L.y0) / L.ch > 0 ? (by - 1 - L.y0) / L.ch : 1;
        block(sv.text);
        L.rows = keep;
        tc_rect(2, by, L.w - 4, bh);
        if (k > 0) tc_rectfill(4, by + 2, (rank < k ? rank : k) * (L.w - 8) / k, bh - 4);
    } else if (rx.step == 4) {
        title(tc_sys_tr("Установить?"), 0, 0);
        if (L.h < 110) snprintf(sv.text, sizeof sv.text, "%s", tc_sys_tr("Картридж с системным кодом может повредить устройство. Установить? Ⓐ да Ⓑ нет"));
        else {
            int n = snprintf(sv.text, sizeof sv.text, "%s\n\n", tc_sys_tr("Этот картридж содержит системный машинный код, он не изолирован и может повредить устройство или стереть данные."));
            snprintf(sv.text + n, sizeof sv.text - (size_t)n, "%s\n%s", tc_sys_tr("Точно установить?"), tc_sys_tr("Ⓐ — да, Ⓑ — нет"));
        }
        block(sv.text);
    } else if (rx.step == 3) {
        title(tc_sys_tr("Принять звуком"), 0, 0);
        snprintf(sv.text, sizeof sv.text, "%s\n%s%d", tc_sys_tr("Принятые данные не игра"), tc_sys_tr("код проверки: "), rx.parse);
        block(sv.text);
    } else {
        title(tc_sys_tr("Принять звуком"), 0, 0);
        rx_cart_text();
        block(sv.text);
    }
}

static TC_STATE int forced_shell = -1, sc_lang;
void tc_shell_force(int kind) { forced_shell = kind; }
int tc_shell_kind(void) { return forced_shell == TC_SHELL_LUA || forced_shell == TC_SHELL_C ? forced_shell : tc_board_now()->shell; }

static void set_help(void) {
    char how[TC_CART_HOW_MAX + 1];
    int n = snprintf(how, sizeof how, "%s\n", tc_sys_tr("Вправо: к играм полки, влево: к полкам"));
    n += snprintf(how + n, sizeof how - (size_t)n, "%s\n", tc_sys_tr("Новые игры: полка «Добавить игру»"));
    snprintf(how + n, sizeof how - (size_t)n, "%s", tc_sys_tr("Громкость, язык и память: в меню"));
    tc_help_set_how(how);
    tc_help_set_controls(tc_sys_tr("dpad=выбор A=играть B=назад X=подробно"));
}

static void keys(const char *a, const char *b, const char *x, const char *ud) {
    tc_hints_begin();
    if (a) tc_hints_add("a", a);
    if (b) tc_hints_add("b", b);
    if (x) tc_hints_add("x", x);
    if (ud) tc_hints_add("ud", ud);
    tc_hints_show(0);
}
static int confirm(void) { return tc_btnp(TC_BTN_A) || tc_btnp(TC_BTN_START); }

static int moved(void) {
    return (tc_btnrep_default(TC_BTN_DOWN) ? 1 : 0) - (tc_btnrep_default(TC_BTN_UP) ? 1 : 0) + (tc_btnp(TC_BTN_RIGHT) ? L.rows : 0) - (tc_btnp(TC_BTN_LEFT) ? L.rows : 0);
}
static int listed(int at, int n) {
    const int down = tc_btnrep_default(TC_BTN_DOWN), up = tc_btnrep_default(TC_BTN_UP);
    if (n < 1) return 0;
    if (down) return at < n - 1 ? at + 1 : tc_btnp(TC_BTN_DOWN) ? 0 : at;
    if (up) return at > 0 ? at - 1 : tc_btnp(TC_BTN_UP) ? n - 1 : at;
    return at < n ? at : n - 1;
}
static int clamp(int v, int n) { return v < 0 ? 0 : v >= n ? (n > 0 ? n - 1 : 0) : v; }
static void scroll(void) { int to = sv.scroll + moved(); sv.scroll = to < 0 ? 0 : to > sv.max ? sv.max : to; }

static void go_to(int mode, int cur) { sv.back = sv.mode; sv.mode = (uint8_t)mode; sv.cur = (uint16_t)cur; sv.scroll = 0; sv.step = 0; }
static void rescan(const char *item) {
    char k[SC_KEY] = "";
    if (sc.ns) shelf_key(&sc.shelf[sc.si], k);
    scan_shelves();
    reselect(k, item, sc.si);
}

static void play(int it) {
    if (tc_sys_fit(it)) return go_to(M_INFO, it);
    char key[SC_KEY];                                               /* A copy, because launching scans the catalog again. */
    snprintf(key, sizeof key, "%s", tc_sys_text(it, SYS_KEY));
    remember(key);
    tc_sys_launch(key);
}

#include "shell_c_space.inc"
#include "shell_c_open.inc"
#include "shell_c_new.inc"

static int menu_row(int slot, int buttons) {
    (void)buttons;
    if (sv.mode == M_OPEN || sv.mode == M_ASK) return 0;
    if (sv.mode == M_SPACE) sv.mode = sp.back;
    if (sv.mode == M_CONSOLE || sv.mode == M_KEYS) sv.mode = sv.back;
    if (slot == 1) go_to(M_KEYS, 0);
    else if (slot == 2) open_space();
    else if (slot == 3) go_to(M_CONSOLE, 0);
    return 0;
}
static void menu_rows(void) {
    tc_menu_item(1, tc_sys_shortcuts(-1) ? tc_sys_tr("Быстрые клавиши") : NULL, 3);
    tc_menu_item(2, tc_sys_tr("Память"), 3);
    tc_menu_item(3, tc_sys_tr("О приставке"), 3);
    tc_menu_item_hook = menu_row;
}

static void update_info(void) {
    char key[SC_KEY];
    snprintf(key, sizeof key, "%s", tc_sys_text(sv.cur, SYS_KEY));
    if (sv.step == 2) {
        if (tc_btnp(TC_BTN_A) || tc_btnp(TC_BTN_B)) { rescan(NULL); sv.mode = M_GAMES; }
        keys(tc_sys_tr("дальше"), tc_sys_tr("дальше"), NULL, NULL);
    } else if (sv.step == 1) {
        if (tc_btnp(TC_BTN_B)) sv.step = 0;
        if (tc_btnp(TC_BTN_A)) {
            int r = tc_sys_delete(key);
            if (r > 0) snprintf(sv.text, sizeof sv.text, tc_sys_tr("Удалено. Данных без игры: %d"), r);
            else snprintf(sv.text, sizeof sv.text, "%s", r < 0 ? tc_sys_tr("Не удалось удалить") : tc_sys_tr("Удалено"));
            sv.step = 2;
        }
        keys(tc_sys_tr("удалить"), tc_sys_tr("отмена"), NULL, NULL);
    } else {
        const int builtin = tc_sys_num(sv.cur, SYS_BUILTIN) == TC_STORE_BUILTIN;
        scroll();
        if (tc_btnp(TC_BTN_B)) sv.mode = M_GAMES;
        if (confirm() && !builtin) sv.step = 1;
        keys(builtin ? NULL : tc_sys_tr("удалить"), tc_sys_tr("назад"), NULL, sv.max > 0 ? tc_sys_tr("листать") : NULL);
    }
}

static void sc_update(void) {
    lay();
    if (tc_lang() != sc_lang) {
        sc_lang = tc_lang();
        set_help();
        menu_rows();
        rescan(sc.ni ? item_key(sc.item[sc.sel[sc.si]]) : NULL);
        if (sv.mode == M_HELP || sv.mode == M_INFO || sv.mode == M_SPACE) sv.mode = M_GAMES;
    }
    if (tc_sys_rx_wanted()) rx_open();
    open_check();
    if ((sv.mode == M_SHELVES || sv.mode == M_GAMES) && nw.narrived > 0) show_arrivals();
    switch (sv.mode) {
    case M_SHELVES:
        sc.si = (uint8_t)listed(sc.si, sc.ns);
        if ((confirm() || tc_btnp(TC_BTN_RIGHT)) && sc.ns) { enter_shelf(sc.si); sv.mode = M_GAMES; }
        keys(tc_sys_tr("открыть"), NULL, NULL, NULL);
        break;
    case M_GAMES: {
        sc.sel[sc.si] = (uint8_t)listed(sc.sel[sc.si], sc.ni);
        const int it = sc.ni ? sc.item[sc.sel[sc.si]] : -1;
        if (tc_btnp(TC_BTN_B) || tc_btnp(TC_BTN_LEFT)) { sv.mode = M_SHELVES; break; }
        if (confirm() && is_add(it)) { if (it == SC_ADD + ADD_SOUND) rx_open(); tc_sys_add(it - SC_ADD); }
        else if (confirm() && it >= 0) play(it);
        else if (tc_btnp(TC_BTN_X) && it >= 0 && !is_add(it))               /* A user's data file has no how-to-play text, so X opens the info screen of the file. */
            go_to(is_data(it) && tc_sys_num(it, SYS_BUILTIN) == TC_STORE_USER ? M_INFO : M_HELP, it);
        keys(is_add(it) ? tc_sys_tr("открыть") : it >= 0 && !tc_sys_fit(it) ? tc_sys_tr("играть") : NULL, tc_sys_tr("назад"), it >= 0 && !is_add(it) ? tc_sys_tr("подробно") : NULL, NULL);
        break;
    }
    case M_HELP:
        scroll();
        if (confirm() || tc_btnp(TC_BTN_B)) sv.mode = M_GAMES;
        if (tc_btnp(TC_BTN_X)) go_to(M_INFO, sv.cur);
        keys(NULL, tc_sys_tr("назад"), tc_sys_tr("об игре"), sv.max > 0 ? tc_sys_tr("листать") : NULL);
        break;
    case M_INFO: update_info(); break;
    case M_CONSOLE: case M_KEYS:
        scroll();
        if (tc_btnp(TC_BTN_B)) sv.mode = sv.back;
        keys(NULL, tc_sys_tr("назад"), NULL, sv.max > 0 ? tc_sys_tr("листать") : NULL);
        break;
    case M_SPACE: update_space(); break;
    case M_RX: rx_update(); break;
    case M_OPEN: update_open(); break;
    case M_ASK: update_ask(); break;
    case M_NEW: update_new(); break;
    }
}

static void sc_draw(void) {
    tc_surface_end();
    tc_modes(16, TC_DRAW_INK);
    tc_text_step(0);
    tc_clip_reset();
    tc_cls(0);
    tc_color(1);
    lay();
    L.bar = 0;
    switch (sv.mode) {
    case M_SHELVES: draw_shelves(); break;
    case M_GAMES: draw_games(); break;
    case M_HELP: sv.max = tc_sys_help(sv.cur, sv.scroll); sv.scroll = clamp(sv.scroll, sv.max + 1); break;
    case M_INFO: draw_info(); break;
    case M_KEYS: sv.max = tc_sys_shortcuts(sv.scroll); sv.scroll = clamp(sv.scroll, sv.max + 1); break;
    case M_CONSOLE: title(tc_sys_tr("О приставке"), 0, 0); console_text(); block(sv.text); break;
    case M_RX: rx_draw(); break;
    case M_SPACE: draw_space(); break;
    case M_OPEN: draw_open(); break;
    case M_ASK: draw_ask(); break;
    case M_NEW: draw_new(); break;
    }
}

static void sc_init(void) {
    lay();
    sc_lang = tc_lang();
    set_help();
    load_state();
    scan_shelves();
    reselect(sc.shelf_key, sc.last[0] ? sc.last : NULL, 0);
    char k[SC_KEY];
    sv.mode = sc.ns && !strcmp(shelf_key(&sc.shelf[sc.si], k), sc.shelf_key) ? M_GAMES : M_SHELVES;
    if (tc_sys_rx_wanted()) rx_open(); else tc_sys_rx_end();
    menu_rows();
    const int played = note_played();
    take_arrivals(played);
    if (played >= 0) { scan_shelves(); reselect(sc.shelf_key, sc.last[0] ? sc.last : NULL, 0); }
    find_focus();
}

static const tc_program shell_c_program = { sc_init, sc_update, sc_draw };

int tc_shell_c_run(void) {
    tc_run_clear_error();
    tc_lua_unload();
    tc_wasm_unload();
    tc_arena_release();
    (void)tc_arena_pool(0);                                         /* No program is running, so the receiver may lease the pool. */
    tc_p8_loop_forget();
    tc_menu_clear();
    tc_menu_item_hook = NULL;
    tc_help_stage(NULL);
    tc_help_stage_hints(1);
    tc_help_begin(NULL, 0);
    tc_set_program_id("launcher");
    memset(&sv, 0, sizeof sv);
    memset(&sc, 0, sizeof sc);
    tc_set_screen(tc_phys_w(), tc_phys_h() - tc_hints_zone_logical());
    tc_run(&shell_c_program);
    return 0;
}
