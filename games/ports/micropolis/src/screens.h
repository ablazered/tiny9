static bool small() { return W < 320; }
static void panel(int x, int y, int w, int h) { color(0); rectfill_wh(x - 2, y - 2, w + 4, h + 4); color(7); rect_wh(x - 1, y - 1, w + 2, h + 2); rect_wh(x + 1, y + 1, w - 2, h - 2); }
static void dark_row(int x, int y, int w, int h) { color(7); rectfill_wh(x, y, w, h); color(0); }
static void list_move(int n) {
    if (btnp(BTN_UP, 10, 3)) { sel = (sel + n - 1) % n; sound(S_MOVE); } if (btnp(BTN_DOWN, 10, 3)) { sel = (sel + 1) % n; sound(S_MOVE); }
}
static bool press(int b) { return btnp(b, -1, 0); }
static bool back() { if (press(BTN_B) || press(BTN_START)) { sound(S_CLOSE); return true; } return false; }

static void budget_open();

static void want(const char *s, int v, int most, int x, int y) {
    print(s, x, y + 3); color(7); hline(x + 7, x + 11, y + 7); int h = v * 7 / most; h = clamp(h, -7, 7);
    if (h > 0) rectfill_wh(x + 7, y + 7 - h, 5, h); else if (h < 0) rect_wh(x + 7, y + 7, 5, 1 - h);
}
static void status_draw() {
    int y = VH; color(0); rectfill_wh(0, y, W, H - y); color(7); hline(0, W - 1, y);
    t0(); money(sim.totalFunds); at(4, y + 4);
    t0(); date(sim.cityTime, sim.startingYear); at(small() ? 62 : 70, y + 4);
    int rx = W - 46; want("R", sim.resValve, RES_VALVE_RANGE, rx, y + 1); want("C", sim.comValve, COM_VALVE_RANGE, rx + 15, y + 1); want("I", sim.indValve, IND_VALVE_RANGE, rx + 30, y + 1);
    const Tool &t = TOOLS[tool]; t0(); if (!small()) { ts(t.name); ts(" "); } if (t.price) money(t.price); int tw = text_width(text); int x = rx - tw - 8;
    at(x, y + 4); clip(0, y + 1, W, 15); icon(t.icon, x - 19, y); clip_reset();
    if (W >= 390) { t0(); td(now_people, true); if (139 + text_width(text) < x - 24) { blit((const u8 *)"\x18\x3c\x3c\x18\x7e\xff\xff\x7e", 8, 8, 128, y + 4, 0); at(139, y + 4); } }
    if (sim.simSpeed == 0) { paper_box(W / 2 - 22, y - 14, 44, 14); center("PAUSE", y - 12); }
}
static bool in_view(int x, int y) { x = x * 16 + 8 - camx; y = y * 16 + 8 - camy; return x >= 0 && y >= 0 && x < W && y < VH; }
static void message_draw() {
    Advice a = advice(); const char *s = said_t > 0 ? said : a.text; if (!s) return;
    bool tip = said_t <= 0; int w = text_width(s) + 14 + (tip ? 20 : 0), key = tip ? (a.x >= 0 && !in_view(a.x, a.y) ? BTN_Y : tool == a.tool ? BTN_A : BTN_B) : said_x >= 0 && said_loud ? BTN_Y : -1;
    if (key >= 0) w += 20;
    int x = 4, y = 4;
    if ((cy * 16 - camy) < 56 && cx * 16 - camx < w + 40) y = VH - 28;
    paper_box(x, y, w, 22); rect_wh(x + 2, y + 2, w - 4, 18); int tx = x + 7;
    if (tip) { icon(TOOLS[a.tool].icon, tx, y + 3); tx += 20; }
    print(s, tx, y + 6); tx += text_width(s) + 5;
    if (key >= 0) button_icon(key, tx, y + 6);
}

static int cols() { return W >= 380 ? 8 : 4; }
static bool build_auto;
static void build_open() { build_auto = true; int a = advice().tool; sel = a >= 0 ? a : tool; }
static void build_update() {
    int c = cols(), n = 16, was = sel;
    if (build_auto) { if (fresh > 0) { survey_run(40); fresh -= 2; } build_open(); was = sel; }
    if (btnp(BTN_LEFT, 8, 3)) { sel = sel % c ? sel - 1 : sel + c - 1; sound(S_MOVE); } if (btnp(BTN_RIGHT, 8, 3)) { sel = sel % c == c - 1 ? sel - c + 1 : sel + 1; sound(S_MOVE); }
    if (btnp(BTN_UP, 8, 3)) { sel = (sel + n - c) % n; sound(S_MOVE); } if (btnp(BTN_DOWN, 8, 3)) { sel = (sel + c) % n; sound(S_MOVE); }
    if (sel != was) build_auto = false;
    if (press(BTN_A)) { swap_to(sel); keep_on_map(); go(M_PLAY); sound(S_PICK); } else if (back()) go(M_PLAY);
}
static void build_draw() {
    int c = cols(), rows = 16 / c, cw = c == 8 ? 46 : 54, ch = 36, w = cw * c + 8, h = rows * ch + 26, x0 = (W - w) / 2, y0 = VH - h - 6, tip = advice().tool;
    panel(x0, y0, w, h);
    for (int i = 0; i < 16; i++) {
        int x = x0 + 4 + i % c * cw, y = y0 + 4 + i / c * ch; bool on = i == sel; const Tool &t = TOOLS[i];
        if (on) dark_row(x, y, cw, ch - 1); else color(7);
        icon(t.icon, x + (cw - 16) / 2, y + 4);
        t0(); if (t.price) money(t.price); else ts("free"); at(x + (cw - text_width(text)) / 2, y + 23);
        if (t.price > sim.totalFunds) { int k = y + 27; line(x + 4, k, x + cw - 5, k); }
        if (i == tip) { for (int k = 0; k < 4; k++) hline(x + cw - 11 + k, x + cw - 5 - k, y + 3 + k); }
    }
    const Tool &t = TOOLS[sel]; color(7); hline(x0 + 4, x0 + w - 5, y0 + h - 18);
    if (small()) { t0(); ts(t.name); ts(": "); at(x0 + 7, y0 + h - 13); int nx = x0 + 7 + text_width(text); if (nx + text_width(t.what) < x0 + w - 4) print(t.what, nx, y0 + h - 13); }
    else { font(1); print(t.name, x0 + 8, y0 + h - 15); font(0); print(t.what, x0 + 16 + text_width(t.name), y0 + h - 14); int bx = button_icon(BTN_A, x0 + w - 44, y0 + h - 14); print("take", bx + 2, y0 + h - 14); }
}

static int mx, my, ring_x, ring_y;
static void map_open() { layer = L_CITY; map_begin(); mx = cx; my = cy; ring_x = -1; Advice a = advice();
    if (said_x >= 0 && said_t > 0) { ring_x = said_x; ring_y = said_y; } else if (said_t <= 0 && a.x >= 0 && !in_view(a.x, a.y)) { ring_x = a.x; ring_y = a.y; }
    if (ring_x >= 0) { mx = ring_x; my = ring_y; } go(M_MAP); }
static void map_update() {
    static int h; h = btn(BTN_LEFT) || btn(BTN_RIGHT) || btn(BTN_UP) || btn(BTN_DOWN) ? h + 1 : 0; int s = h == 1 ? 2 : h > 6 ? 2 : 0;
    mx = clamp(mx + (btn(BTN_RIGHT) - btn(BTN_LEFT)) * s, 0, WORLD_W - 1); my = clamp(my + (btn(BTN_DOWN) - btn(BTN_UP)) * s, 0, WORLD_H - 1);
    if (press(BTN_X)) { layer = (u8)((layer + 1) % LAYERS); map_begin(); sound(S_MOVE); }
    map_run(map_filled < WORLD_W ? 6 : 1);
    if (press(BTN_A)) { cx = mx; cy = my; keep_on_map(); cam_center(); go(M_PLAY); sound(S_PICK); } else if (press(BTN_Y) || back()) go(M_PLAY);
}
static void map_place(int *x, int *y) { *x = small() ? (W - 240) / 2 : 0; *y = H >= 200 ? (small() ? 0 : (H - 200) / 2) : clamp(H / 2 - my * 2, H - 200, 0); }
static void map_frame(int x, int y, int c, int r) {
    int w = W / 8, h = VH / 8, a = clamp(x + c * 2 - w / 2, x, x + 240 - w), b = clamp(y + r * 2 - h / 2, y, y + 200 - h);
    color(0); rect_wh(a - 1, b - 1, w + 2, h + 2); rect_wh(a + 1, b + 1, w - 2, h - 2); color(7); rect_wh(a, b, w, h);
    if (tick / 8 & 1) { hline(x + c * 2 - 3, x + c * 2 + 4, y + r * 2); line(x + c * 2, y + r * 2 - 3, x + c * 2, y + r * 2 + 4); }
}
static void map_screen_draw() {
    int x, y; map_place(&x, &y); map_draw(x, y); map_frame(x, y, mx, my);
    if (ring_x >= 0) { int r = 3 + (tick / 2) % 8; color(0); circ(x + ring_x * 2, y + ring_y * 2, r + 1); color(7); circ(x + ring_x * 2, y + ring_y * 2, r); }
    if (small()) {
        color(0); rectfill_wh(0, 200, W, H - 200); color(7); hline(0, W - 1, 200); font(1); print(LAYER_NAME[layer], 6, 204); font(0); int b = button_icon(BTN_X, 6, 222); print("layer", b + 2, 222); b = button_icon(BTN_A, 80, 222); print("go", b + 2, 222); b = button_icon(BTN_B, 140, 222); print("back", b + 2, 222);
        if (layer > L_POWER) for (int i = 1; i < 5; i++) for (int a = 0; a < 6; a++) for (int c = 0; c < 5; c++) { int s = shade(a, c, i); for (int k = 0; k < 4; k++) if (s >> (3 - k) & 1) pset(140 + i * 14 + a * 2 + (k & 1), 206 + c * 2 + (k >> 1), 7); }
        return;
    }
    int px = 240; color(0); rectfill_wh(px, 0, W - px, H); color(7); line(px, 0, px, H - 1); px += 12;
    font(2); print(LAYER_NAME[layer], px, 10); font(0); y = 34;
    if (layer == L_CITY) {
        static const struct { const char *s; int t; } K[] = {{"homes", RESBASE}, {"shops", COMBASE}, {"industry", INDBASE}, {"police, fire", FIRESTBASE}};
        for (auto &k : K) { for (int i = 0; i < 9; i++) for (int b = 0; b < 4; b++) if (MAPCELL[k.t + i] >> (3 - b) & 1) rectfill_wh(px + (i % 3 * 2 + (b & 1)) * 2, y + (i / 3 * 2 + (b >> 1)) * 2 - 1, 2, 2); print(k.s, px + 18, y); y += 15; }
    } else if (layer == L_POWER) { rectfill_wh(px, y, 12, 9); print("has power", px + 18, y); y += 15; for (int i = 0; i < 12; i++) for (int j = 0; j < 9; j++) if ((i / 2 + j / 2) % 2 == 0 && (i + j) % 2 == 0) pset(px + i, y + j, 7); print("no power", px + 18, y); }
    else for (int i = 1; i < 5; i++) { rect_wh(px - 1, y - 1, 16, 12); for (int a = 0; a < 7; a++) for (int c = 0; c < 5; c++) { int s = shade(a, c, i); for (int k = 0; k < 4; k++) if (s >> (3 - k) & 1) pset(px + a * 2 + (k & 1), y + c * 2 + (k >> 1), 7); } if (i == 1) print(layer == L_VALUE ? "poor" : "low", px + 20, y); if (i == 4) print(layer == L_VALUE ? "rich" : "high", px + 20, y); y += 15; }
    y = H - 48; int b = button_icon(BTN_X, px, y); print("layer", b + 4, y); b = button_icon(BTN_A, px, y + 14); print("go there", b + 4, y + 14); b = button_icon(BTN_B, px, y + 28); print("back", b + 4, y + 28);
}

static const char *const SPEED[4] = {"pause", "slow", "medium", "fast"};
enum { MI_SPEED, MI_BUDGET, MI_REPORT, MI_DISASTER, MI_SAVE, MI_LEAVE, MENU_N };
static void menu_update() {
    list_move(MENU_N); int d = btnp(BTN_RIGHT, 10, 4) - btnp(BTN_LEFT, 10, 4); bool a = press(BTN_A);
    if (sel == MI_SPEED && (d || a)) { sim.setSpeed((short)((sim.simSpeed + (d ? d + 4 : 1)) & 3)); sound(S_MOVE); }
    else if (sel == MI_DISASTER && (d || a)) { sim.setEnableDisasters(!sim.enableDisasters); sound(S_MOVE); }
    else if (a) {
        sound(S_PICK);
        if (sel == MI_BUDGET) budget_open(); else if (sel == MI_REPORT) go(M_REPORT);
        else if (sel == MI_SAVE) { saving = 1; save_note = 1; go(M_PLAY); }
        else if (sel == MI_LEAVE) { saving = 1; save_note = 0; leaving = true; go(M_PLAY); }
    } else if (back()) go(M_PLAY);
}
static void menu_draw() {
    int w = 176, h = MENU_N * 18 + 12, x = (W - w) / 2, y = (VH - h) / 2 - (sim.scenario ? 12 : 0); panel(x, y, w, h);
    static const char *const L[MENU_N] = {"Speed", "Budget", "City report", "Disasters", "Save city", "Save and leave"};
    for (int i = 0; i < MENU_N; i++) {
        int yy = y + 6 + i * 18; if (i == sel) dark_row(x + 5, yy, w - 10, 17); else color(7);
        print(L[i], x + 14, yy + 4); const char *v = i == MI_SPEED ? SPEED[sim.simSpeed & 3] : i == MI_DISASTER ? (sim.enableDisasters ? "on" : "off") : 0;
        if (v) { t0(); if (i == sel) ts("\xe2\x97\x84 "); ts(v); if (i == sel) ts(" \xe2\x96\xba"); at(x + w - 14 - text_width(text), yy + 4); }
    }
    color(7); if (sim.scenario) { const char *g = SCENARIO[sim.scenario - 1].goal; int k = text_width(g) + 16; panel((W - k) / 2, y + h + 8, k, 18); print(g, (W - k) / 2 + 8, y + h + 12); }
}

static void budget_open() { sel = 0; go(M_BUDGET); }
static long tax_now() { static const float F[3] = {1.4f, 1.2f, 0.8f}; return (long)((float)((long)sim.totalPop * sim.landValueAverage / 120 * sim.cityTax) * F[sim.gameLevel]); }
static long road_need() { static const float R[3] = {0.7f, 0.9f, 1.2f}; return (long)((float)(now_road + now_rail * 2) * R[sim.gameLevel]); }
/* Runs when a slider moves and after each tax collection, because the road, police and fire sums change with the city. */
static void fund_effects() { sim.roadSpend = (long)((float)sim.roadFund * sim.roadPercent); sim.policeSpend = (long)((float)sim.policeFund * sim.policePercent); sim.fireSpend = (long)((float)sim.fireFund * sim.firePercent); sim.updateFundEffects(); }
static void budget_update() {
    list_move(4); int d = btnp(BTN_RIGHT, 8, 2) - btnp(BTN_LEFT, 8, 2);
    if (d) {
        sound(S_MOVE);
        if (sel == 0) sim.setCityTax((short)clamp(sim.cityTax + d, 0, 20));
        else {
            float &f = sel == 1 ? sim.roadPercent : sel == 2 ? sim.policePercent : sim.firePercent; int p = clamp((int)(f * 20 + 0.5f) + d, 0, 20); f = (float)p / 20;
            fund_effects();
        }
    }
    if (press(BTN_A) || back()) { if (!sim.autoBudget && sim.totalFunds > 0) sim.setAutoBudget(true); go(M_PLAY); sound(S_CLOSE); }
}
static void budget_draw() {
    int w = small() ? 228 : 270, h = 124, x = (W - w) / 2, y = (VH - h) / 2; panel(x, y, w, h); font(1); t0(); ts("Budget "); td(sim.cityTime / 48 + sim.startingYear); at(x + 12, y + 7); font(0);
    static const char *const L[4] = {"Tax", "Roads", "Police", "Fire"}; long need[4] = {tax_now(), road_need(), now_police * 100L, now_fire * 100L}, sum = 0;
    for (int i = 0; i < 4; i++) {
        int yy = y + 24 + i * 18, v = i == 0 ? sim.cityTax : (int)((i == 1 ? sim.roadPercent : i == 2 ? sim.policePercent : sim.firePercent) * 100 + 0.5f), most = i ? 100 : 20;
        if (i == sel) dark_row(x + 5, yy, w - 10, 17); else color(7);
        print(L[i], x + 12, yy + 4); int bw = small() ? 60 : 90; rect_wh(x + 54, yy + 4, bw, 9); rectfill_wh(x + 54, yy + 4, bw * v / most, 9); t0(); td(v); ts("%"); at(x + 60 + bw, yy + 4);
        long m = i ? -(need[i] * v / 100) : need[i]; sum += m; t0(); if (m > 0) ts("+"); money(m); at(x + w - 12 - text_width(text), yy + 4);
    }
    color(7); hline(x + 8, x + w - 9, y + 100); print("Each year", x + 12, y + 106); t0(); if (sum > 0) ts("+"); money(sum); at(x + w - 12 - text_width(text), y + 106);
}

static void report_draw() {
    static const char *const CLASS[6] = {"Village", "Town", "City", "Capital", "Metropolis", "Megalopolis"}, *const P[8] = {"crime", "pollution", "housing costs", "taxes", "traffic", "no work", "fires", 0};
    int w = small() ? 228 : 300, h = 132, x = (W - w) / 2, y = (VH - h) / 2; panel(x, y, w, h);
    font(1); print(CLASS[sim.cityClass], x + 12, y + 7); font(0); t0(); td(sim.cityPop > 0 ? sim.cityPop : 0, true); ts(" people"); at(x + w - 12 - text_width(text), y + 8);
    t0(); ts("Mayor: "); td(sim.cityYes); ts("% yes"); at(x + 12, y + 26); t0(); ts("Score "); td(sim.cityScore); at(x + 12, y + 39);
    print("Complaints", x + 12, y + 58); int yy = y + 71, any = 0;
    for (int i = 0; i < 4; i++) { int p = sim.problemOrder[i]; if (p >= CVP_NUMPROBLEMS || !sim.problemVotes[p]) continue; any = 1; t0(); td(sim.problemVotes[p]); ts("% "); ts(P[p]); at(x + 12, yy); yy += 13; }
    if (!any) print("none", x + 12, yy);
    int gx = x + w - (small() ? 108 : 134), gw = small() ? 96 : 120; const short *const H3[3] = {sim.resHist, sim.comHist, sim.indHist}; static const char *const N[3] = {"R", "C", "I"};
    for (int k = 0; k < 3; k++) {
        int gy = y + 26 + k * 33, top = 1; for (int i = 0; i < 120; i++) if (H3[k][i] > top) top = H3[k][i];
        rect_wh(gx, gy, gw, 28); print(N[k], gx - 9, gy + 9);
        for (int i = 0; i < gw - 4; i++) { int v = H3[k][119 - i * 120 / (gw - 4)] * 23 / top; if (v > 0) line(gx + 2 + i, gy + 25, gx + 2 + i, gy + 26 - v); }
    }
}

static void look_draw() {
    static const char *const C[29] = {"Earth", "Earth", "Water", "Trees", "Rubble", "Flood", "Radiation", "Fire", "Road", "Power line", "Rail", "Homes", "Shops", "Industry", "Seaport", "Airport", "Coal plant", "Fire station", "Police", "Stadium", "Nuclear plant", "Bridge", "Radar", "Fountain", "Industry", "Stadium", "Bridge", "Nuclear plant", "Church"},
        *const V[21] = {"", "low", "medium", "high", "very high", "slum", "low", "middle", "high", "none", "light", "moderate", "dangerous", "none", "moderate", "heavy", "very heavy", "falling", "stable", "slow", "fast"}, *const L[5] = {"People", "Land value", "Crime", "Pollution", "Growth"};
    int v[5] = {look.density, look.value, look.crime, look.pollution, look.growth}, t = tile(look.x, look.y), w = 164, lack = 0, zx = -1, zy = 0;
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) if (Micropolis::testBounds(look.x + i, look.y + j) && sim.map[look.x + i][look.y + j] & ZONEBIT && t >= RESBASE) { zx = look.x + i; zy = look.y + j; }
    if (zx >= 0) { int z = tile(zx, zy); if (!is_plant(z) && !has_power(zx, zy)) lack |= 1; if (needs_road(z) && !has_road(zx, zy)) lack |= 2; }
    int h = 92 + (lack ? 18 : 0), x = (W - w) / 2, y = (VH - h) / 2; panel(x, y, w, h); font(1); print(t == DIRT ? "Earth" : C[clamp(look.category, 0, 28)], x + 12, y + 7); font(0);
    for (int i = 0; i < 5; i++) { print(L[i], x + 12, y + 24 + i * 13); print(V[clamp(v[i], 0, 20)], x + 92, y + 24 + i * 13); }
    if (lack) { int bx = x + 12; if (lack & 1) { mark(BOLT, bx, y + h - 20); print("no power", bx + 18, y + h - 17); bx += 74; } if (lack & 2) { mark(NOROAD, bx, y + h - 20); print("no road", bx + 18, y + h - 17); } }
}
static void end_draw() { const char *s = end_won ? "You did it!" : "The goal was not reached"; int w = text_width(s) + 40, x = (W - w) / 2, y = VH / 2 - 24; panel(x, y, w, 48); font(1); center(s, y + 9); font(0); int b = button_icon(BTN_A, W / 2 - 30, y + 29); print(end_won ? "go on" : "title", b + 4, y + 29); }

static bool have_save;
static void title_open() { sim_stop(); have_save = has_save(); memset(sim.map, 0, sizeof sim.map); while (sim.spriteList) sim.destroySprite(sim.spriteList); view_reset(); job = J_TITLE; sel = 0; go(M_TITLE); }
static void title_back() {
    int x = 420 + (tick / 2) % 1100, y = 560; if ((tick / 2) / 1100 & 1) x = 420 + 1100 - (tick / 2) % 1100;
    camx = clamp(x, 0, WORLD_W * 16 - W); camy = y; int keep = VH; VH = H; draw_city(false); VH = keep;
}
static void title_update() {
    int n = have_save ? 3 : 2; list_move(n); animate();
    if (press(BTN_A) || press(BTN_START)) {
        if (job == J_TITLE) return;
        sound(S_PICK); int i = have_save ? sel : sel + 1;
        if (i == 0) city_begin(CITY_SAVED); else if (i == 1) land_begin(seed); else { sel = 0; go(M_SCENARIOS); }
    }
}
/* Title page attribution required by MicropolisPublicNameLicense.md. On a display too low for the text, "How to play" (pack.sh) shows the text. */
static void owner_draw(int top) {
    static const char *const T = "Micropolis is a registered trademark of Micropolis Corporation (Micropolis GmbH) and is licensed here as a courtesy of the owner.";
    int h = textbox_size(T, (int)__builtin_strlen(T), W) + 4; if (H - h < top) return;
    color(0); rectfill_wh(0, H - h, W, h); color(7); hline(0, W - 1, H - h); textbox(T, (int)__builtin_strlen(T), 0, H - h + 3, W, ALIGN_CENTER);
}
static void title_draw() {
    title_back(); static const char *const L[3] = {"Continue", "New city", "Scenarios"}; int n = have_save ? 3 : 2, s = small() ? 2 : 3;
    int tw = s == 3 ? LOGO_BIG_W : LOGO_SMALL_W, th = s == 3 ? LOGO_BIG_H : LOGO_SMALL_H, tx = (W - tw) / 2, ty = H > 200 ? 32 : 14; panel(tx - 12, ty - 9, tw + 24, th + 18); blit(s == 3 ? LOGO_BIG : LOGO_SMALL, tw, th, tx, ty, 0);
    int w = 132, h = n * 18 + 10, x = (W - w) / 2, y = ty + th + 20; panel(x, y, w, h);
    for (int i = 0; i < n; i++) { int yy = y + 5 + i * 18; const char *t = L[have_save ? i : i + 1]; if (i == sel) dark_row(x + 5, yy, w - 10, 17); else color(7); center(t, yy + 4); }
    color(7); if (have_save && sel == 0) { t0(); date(saved[1], saved[2]); ts(", "); td(saved[3] > 0 ? saved[3] : 0, true); ts(" people"); int k = text_width(text); paper_box((W - k) / 2 - 6, y + h + 8, k + 12, 16); center(text, y + h + 11); }
    owner_draw(y + h + (have_save ? 26 : 2));
}
static bool ask;
static int ask_update() { if (press(BTN_A)) { ask = false; return 1; } if (back()) ask = false; return 0; }
static void ask_draw() { int w = 200, x = (W - w) / 2, y = H / 2 - 26; panel(x, y, w, 52); center("The saved city will be lost", y + 9); int k = button_icon(BTN_A, W / 2 - 60, y + 30); print("go on", k + 4, y + 30); k = button_icon(BTN_B, W / 2 + 10, y + 30); print("back", k + 4, y + 30); }
static void scenarios_update() {
    if (ask) { if (ask_update()) { sound(S_PICK); city_begin(sel); } return; }
    list_move(8);
    if (press(BTN_A) && have_save) { ask = true; sound(S_OPEN); }
    else if (press(BTN_A)) { sound(S_PICK); city_begin(sel); } else if (back()) { sel = 0; go(M_TITLE); }
}
static void scenarios_draw() {
    int row = H < 200 ? 14 : 17, w = 220, h = 8 * row + 32, x = (W - w) / 2, y = (H - h) / 2; panel(x, y, w, h);
    for (int i = 0; i < 8; i++) { int yy = y + 5 + i * row; if (i == sel) dark_row(x + 5, yy, w - 10, row - 1); else color(7); print(SCENARIO[i].name, x + 14, yy + (row - 10) / 2); }
    color(7); hline(x + 8, x + w - 9, y + h - 23); center(SCENARIO[sel].goal, y + h - 17); if (ask) ask_draw();
}
static bool land_go;
static void land_update() {
    if (job != J_NONE) map_run(5); else if (map_filled < 2 * WORLD_W) { map_run(5); map_filled += map_filled >= WORLD_W ? 20 : 0; } int d = btnp(BTN_RIGHT, 12, 12) - btnp(BTN_LEFT, 12, 12);
    if (ask) { if (ask_update()) goto start; return; }
    if (d) { sound(S_MOVE); land_go = false; land_begin((seed + d + LANDS) % LANDS); return; }
    if (press(BTN_B)) { sound(S_CLOSE); land_go = false; title_open(); return; }
    if (press(BTN_A) || press(BTN_START)) land_go = true;
    if (job != J_NONE || !land_go) return;
    land_go = false;
    if (have_save) { ask = true; sound(S_OPEN); return; }
start:
    sound(S_PICK); city_ready(); go(M_PLAY);
}
static void land_draw() {
    int x, y; my = 50; map_place(&x, &y); map_draw(x, y); int px, py;
    if (small()) { color(0); rectfill_wh(0, 200, W, H - 200); color(7); hline(0, W - 1, 200); px = 8; py = 206; } else { color(0); rectfill_wh(240, 0, W - 240, H); color(7); line(240, 0, 240, H - 1); px = 252; py = 34; font(2); print("New city", px, 10); font(0); }
    int b = button_icon(ICON_LR, px, py); print("other land", b + 4, py); if (small()) { px = 124; } else py += 16; b = button_icon(BTN_A, px, py); print(land_go ? "..." : "build here", b + 4, py); py += 16; if (small()) px = 8; b = button_icon(BTN_B, px, py); print("back", b + 4, py);
    if (!small()) { t0(); money(sim.totalFunds); print("Money", px, H - 40); at(px + 40, H - 40); }
    if (ask) ask_draw();
}
