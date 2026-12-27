static Micropolis sim;
static int W, H, VH;
static int cx = 60, cy = 50, camx, camy, tick;      /* the cursor (a tile), the top left pixel of the view */
static int quake_t;

struct Tool { u8 tool, icon, size; short price; const char *name, *what; };
static const Tool TOOLS[16] = {
    {TOOL_ROAD, I_ROAD, 1, 10, "Road", "Every building needs one"}, {TOOL_RAILROAD, I_RAIL, 1, 20, "Rail", "Like a road, never jams"}, {TOOL_WIRE, I_WIRE, 1, 5, "Power line", "Carries power over gaps"}, {TOOL_BULLDOZER, I_DOZE, 1, 1, "Bulldozer", "Clears anything"},
    {TOOL_RESIDENTIAL, I_HOME, 3, 100, "Homes", "People move in"}, {TOOL_COMMERCIAL, I_SHOP, 3, 100, "Shops", "Work, near the center"}, {TOOL_INDUSTRIAL, I_WORKS, 3, 100, "Industry", "Work, and smoke"}, {TOOL_PARK, I_PARK, 1, 10, "Park", "Raises land value"},
    {TOOL_COALPOWER, I_COAL, 4, 3000, "Coal plant", "Powers about 60 zones"}, {TOOL_NUCLEARPOWER, I_ATOM, 4, 5000, "Nuclear plant", "Powers about 140 zones"}, {TOOL_POLICESTATION, I_POLICE, 3, 500, "Police", "Less crime around"}, {TOOL_FIRESTATION, I_FIRE, 3, 500, "Fire station", "Puts out fires around"},
    {TOOL_STADIUM, I_STADIUM, 4, 5000, "Stadium", "Homes keep growing"}, {TOOL_SEAPORT, I_PORT, 4, 3000, "Seaport", "Industry keeps growing"}, {TOOL_AIRPORT, I_PLANE, 6, 10000, "Airport", "Shops keep growing"}, {TOOL_QUERY, I_QUERY, 1, 0, "Look", "What is here?"}};
enum { T_ROAD, T_RAIL, T_WIRE, T_DOZE, T_HOME, T_SHOP, T_WORKS, T_PARK, T_COAL, T_ATOM, T_POLICE, T_FIRE, T_STADIUM, T_PORT, T_PLANE, T_LOOK };
static int tool = T_HOME, tool_was = T_HOME;

static int tile(int x, int y) { return sim.map[x][y] & LOMASK; }
static void icon(int i, int x, int y) { blit(ICON + i * 32, 16, 16, x, y, 0); }
static void paper_box(int x, int y, int w, int h) { color(0); rectfill_wh(x, y, w, h); color(7); rect_wh(x, y, w, h); }

/* The simulation checks power only once in five rounds. linked[] hides the "no power" mark on newly connected tiles until the next check. */
static u8 linked[WORLD_W][WORLD_H]; static u16 flood[6000]; static int flood_n, link_on, link_wait; static u16 plant[40]; static int plants;
static void link_start() { memset(linked, 0, sizeof linked); flood_n = 0; for (int i = 0; i < plants; i++) { flood[flood_n++] = plant[i]; linked[plant[i] / WORLD_H][plant[i] % WORLD_H] = 1; } link_on = 1; }
static void link_run(int n) {
    static const short DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
    while (flood_n > 0 && n-- > 0) {
        int p = flood[--flood_n], x = p / WORLD_H, y = p % WORLD_H;
        for (int d = 0; d < 4; d++) {
            int a = x + DX[d], b = y + DY[d];
            if (a < 0 || a >= WORLD_W || b < 0 || b >= WORLD_H || linked[a][b] || !(sim.map[a][b] & CONDBIT)) continue;
            linked[a][b] = 1; if (flood_n < 6000) flood[flood_n++] = (u16)(a * WORLD_H + b);
        }
    }
}
static bool has_power(int x, int y) { return sim.map[x][y] & PWRBIT || (link_on && linked[x][y]); }
static bool needs_road(int t) { return (t >= RESBASE && t < PORTBASE && !(t >= HOSPITALBASE && t < COMBASE)) || (t >= FIRESTBASE && t < STADIUMBASE) ; }          /* Hospitals and churches need no road. */
static bool has_road(int x, int y) { Position p(x, y); return sim.findPerimeterRoad(&p); }
static bool is_plant(int t) { return t == POWERPLANT || t == NUCLEAR; }

struct Survey { int homes, shops, works, plants, dark, roadless, dark_x, dark_y, road_x, road_y; };
static Survey now_, next_; static int now_road, now_rail, now_police, now_fire, now_people;     /* The last complete counts of the simulation. The simulation restarts its own counts from 0 in every round. */
static int survey_x; static u16 plant_next[40];
static void survey_run(int columns) {
    while (columns-- > 0) {
        const MapValue *c = sim.map[survey_x];
        for (int y = 0; y < WORLD_H; y++) {
            if (!(c[y] & ZONEBIT)) continue;
            int t = c[y] & LOMASK;
            if (is_plant(t)) { if (next_.plants < 40) plant_next[next_.plants] = (u16)(survey_x * WORLD_H + y); next_.plants++; continue; }
            if (t >= RESBASE && t < COMBASE) next_.homes++; else if (t >= COMBASE && t < INDBASE) next_.shops++; else if (t >= INDBASE && t < PORTBASE) next_.works++;
            if (!has_power(survey_x, y)) { next_.dark++; next_.dark_x = survey_x; next_.dark_y = y; }
            if (needs_road(t) && !has_road(survey_x, y)) { next_.roadless++; next_.road_x = survey_x; next_.road_y = y; }
        }
        if (++survey_x == WORLD_W) { now_ = next_; plants = now_.plants < 40 ? now_.plants : 40; memcpy(plant, plant_next, sizeof plant); memset(&next_, 0, sizeof next_); survey_x = 0; }
    }
}

static void animate_column(int x, int y0, int y1) { MapValue *c = sim.map[x]; for (int y = y0; y < y1; y++) if (c[y] & ANIMBIT) c[y] = (MapValue)(animatedTiles[c[y] & LOMASK] | (c[y] & ALLBITS)); }
static void animate() {
    static int far; int x0 = camx >> 4, x1 = (camx + W + 15) >> 4, y0 = camy >> 4, y1 = (camy + VH + 15) >> 4;
    if (x1 > WORLD_W) x1 = WORLD_W; if (y1 > WORLD_H) y1 = WORLD_H;
    for (int i = 0; i < 2; i++) { far = (far + 1) % WORLD_W; if (far < x0 || far >= x1) animate_column(far, 0, WORLD_H); else { animate_column(far, 0, y0); animate_column(far, y1, WORLD_H); } }
    if (tick % 5 == 0) for (int x = x0; x < x1; x++) animate_column(x, y0, y1);
}

static int foot() { return TOOLS[tool].size > 1 ? 1 : 0; }
static int cam_limit(int v, int most) { return most < 0 ? most / 2 : clamp(v, 0, most); }
static int cam_goal(int c, int off, int size, int cam, int view, int world) {
    int a = (c - off) * 16, b = a + size * 16, m = view > 200 ? 48 : 32;
    if (a - m < cam) cam = a - m;
    if (b + m > cam + view) cam = b + m - view;
    return cam_limit(cam, world * 16 - view);
}
static void cam_center() { camx = cam_limit(cx * 16 + 8 - W / 2, WORLD_W * 16 - W) & ~1; camy = cam_limit(cy * 16 + 8 - VH / 2, WORLD_H * 16 - VH) & ~1; }
static int toward(int v, int goal) { int d = goal - v, s = d / 3; if (d && !s) s = d > 0 ? 1 : -1; s = clamp(s, -16, 16); return d > 1 || d < -1 ? v + (s & ~1 ? s & ~1 : d > 0 ? 2 : -2) : goal; }
static void cam_follow() {
    int n = TOOLS[tool].size;
    camx = toward(camx, cam_goal(cx, foot(), n, camx, W, WORLD_W)); camy = toward(camy, cam_goal(cy, foot(), n, camy, VH, WORLD_H));
}

static const u8 BOLT[] = {0x1f,0xe0, 0x3f,0xf0, 0x7c,0x78, 0xf8,0xfc, 0xf1,0xfc, 0xe0,0x1c, 0xf8,0x3c, 0xf8,0x7c, 0xf0,0xfc, 0xf1,0xfc, 0x73,0xf8, 0x3f,0xf0, 0x1f,0xe0};
static const u8 NOROAD[] = {0x1f,0xe0, 0x3f,0xf0, 0x60,0x18, 0xec,0xdc, 0xec,0xdc, 0xe8,0x5c, 0xec,0xdc, 0xec,0xdc, 0xe8,0x5c, 0xec,0xdc, 0x60,0x18, 0x3f,0xf0, 0x1f,0xe0};
static void mark(const u8 *b, int x, int y) { color(0); rectfill_wh(x + 2, y - 1, 10, 15); rectfill_wh(x - 1, y + 2, 16, 9); rectfill_wh(x, y, 14, 13); color(7); blit(b, 14, 13, x, y, 0); }

static void draw_sprites() {
    for (SimSprite *s = sim.spriteList; s; s = s->next) {
        if (s->frame <= 0) continue;
        int t = s->type - 1, n = SPRITE_SIZE[t], bytes = n / 8 * n, x = s->x + s->xOffset - camx, y = s->y + s->yOffset - camy;
        if (x <= -n || y <= -n || x >= W || y >= VH) continue;
        const u8 *b = SPRITE + SPRITE_AT[t] + (s->frame - 1) * bytes * 2;
        drawmode(DRAW_PAPER); blit(b + bytes, n, n, x, y, 0); drawmode(DRAW_INK); sprite_outline(1); blit(b, n, n, x, y, 0); sprite_outline(0);
    }
}
enum { GRAINS = 11 };
static void earth() {
    static float dot[GRAINS * 9 * 7 * 2]; static int n; static const u8 G[GRAINS][2] = {{5, 9}, {27, 3}, {44, 13}, {59, 28}, {14, 25}, {33, 33}, {50, 43}, {3, 45}, {22, 52}, {39, 58}, {61, 6}};
    if (!n) for (int i = 0; i < W / 64 + 2 && i < 9; i++) for (int j = 0; j < VH / 64 + 2 && j < 7; j++) for (auto &g : G) { dot[n * 2] = (float)(i * 64 + g[0]); dot[n * 2 + 1] = (float)(j * 64 + g[1]); n++; }
    if (quake_t <= 0) camera(camx & 63, camy & 63);
    drawlist(DLIST_PSET, dot, sizeof dot, n, 2, 7, 0);
    if (quake_t <= 0) camera(0, 0);
}
static void draw_city(bool marks) {
    static int zx[80], zy[80]; int zones = 0, x0 = camx >> 4, y0 = camy >> 4, x1 = (camx + W + 15) >> 4, y1 = (camy + VH + 15) >> 4;
    if (camx < 0) x0 = 0; if (camy < 0) y0 = 0; if (x1 > WORLD_W) x1 = WORLD_W; if (y1 > WORLD_H) y1 = WORLD_H;
    clip(0, 0, W, VH);
    if (quake_t > 0) { quake_t--; camera((quake_t * 7) % 5 - 2, (quake_t * 11) % 5 - 2); }
    earth(); color(7);
    for (int x = x0; x < x1; x++) {
        const MapValue *c = &sim.map[x][y0]; int sx = x * 16 - camx;
        for (int y = y0, sy = y0 * 16 - camy; y < y1; y++, sy += 16) {
            int v = *c++, t = v & LOMASK;
            if (!t) continue;
            if (t >= 956) t = 414 + (t - 956) % 9;                                /* The black and white tile set has no pictures for the extra churches. Use the first church. */
            blit(TILE16 + t * 32, 16, 16, sx, sy, BLIT_OPAQUE);
            if (v & ZONEBIT && zones < 80) { zx[zones] = x; zy[zones++] = y; }
        }
    }
    draw_sprites();
    if (marks) for (int i = 0; i < zones; i++) {
        int x = zx[i], y = zy[i], t = tile(x, y), sx = x * 16 - camx, sy = y * 16 - camy;
        if (!is_plant(t) && !has_power(x, y)) mark(BOLT, sx - 13, sy - 13);
        if (needs_road(t) && !has_road(x, y)) mark(NOROAD, sx + 15, sy - 13);
    }
    camera(0, 0); clip_reset();
}

static void swap_to(int t) { if (t != tool) { tool_was = tool; tool = t; } }
static void keep_on_map() { int n = TOOLS[tool].size, f = foot(); cx = clamp(cx, f, WORLD_W - n + f); cy = clamp(cy, f, WORLD_H - n + f); }

static bool blocked(int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return true;
    int t = tile(x, y), k = TOOLS[tool].tool;
    if (k == TOOL_QUERY || k == TOOL_BULLDOZER || t == DIRT) return false;
    if (k == TOOL_PARK) return true;
    if (TOOLS[tool].size > 1) return !sim.tally(t);
    return t >= RESBASE - 1;
}
static void stop_mark(int x, int y, int n) { paper_box(x, y, n, n); for (int k = 0; k < 2; k++) { line(x + 2 + k, y + 2, x + n - 4 + k, y + n - 3); line(x + n - 4 + k, y + 2, x + 2 + k, y + n - 3); } }
static int built_x = -1, built_y;
static void draw_cursor() {
    int n = TOOLS[tool].size, x0 = cx - foot(), y0 = cy - foot(), sx = x0 * 16 - camx, sy = y0 * 16 - camy; bool bad = false;
    clip(0, 0, W, VH);
    if (built_x == cx && built_y == cy) bad = true; else built_x = -1;
    static bool stop[6][6]; int count = 0;
    if (!bad) for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) count += stop[i][j] = blocked(x0 + i, y0 + j);
    if (count > n * n / 2) stop_mark(sx + n * 8 - 9, sy + n * 8 - 9, 18);
    else if (count) for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) if (stop[i][j]) stop_mark(sx + i * 16 + 2, sy + j * 16 + 2, 12);
    if (count) bad = true;
    int w = n * 16, in = tick / 8 & 1;
    color(7); rect_wh(sx - 2 - in, sy - 2 - in, w + 4 + 2 * in, w + 4 + 2 * in); rect_wh(sx - in, sy - in, w + 2 * in, w + 2 * in); color(0); rect_wh(sx - 1 - in, sy - 1 - in, w + 2 + 2 * in, w + 2 + 2 * in); color(7);
    if (n > 1 && !bad) { int m = w / 2 - 10; paper_box(sx + m, sy + m, 20, 20); icon(TOOLS[tool].icon, sx + m + 2, sy + m + 2); }
    clip_reset();
}
