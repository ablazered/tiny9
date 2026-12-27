/* Micropolis for Tiny9: the front end. The simulation is the original's C++ core. GPL-3.0-or-later, as the core (LICENSE). */
#include "core.h"
#include "gen/data.h"
#include "gen/logo.h"
#include "view.h"
#include "sound.h"
#include "map.h"

enum Mode { M_TITLE, M_LAND, M_LOADING, M_PLAY, M_BUILD, M_MAP, M_MENU, M_BUDGET, M_REPORT, M_LOOK, M_SCENARIOS, M_END };
static Mode mode; static int mode_t0, sel; static bool playing;          /* playing: a city exists that the player can return to */
static void go(Mode m) { mode = m; mode_t0 = tick; }

static char text[80]; static int tn;
static void t0() { tn = 0; text[0] = 0; }
static void ts(const char *s) { while (*s && tn < 78) text[tn++] = *s++; text[tn] = 0; }
static void td(long v, bool commas = false) {
    char d[16]; int n = 0; unsigned long u = v < 0 ? (unsigned long)-v : (unsigned long)v;
    if (v < 0) ts("-");
    do { if (commas && n % 4 == 3) d[n++] = ','; d[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n && tn < 78) text[tn++] = d[--n]; text[tn] = 0;
}
static void money(long v) { if (v < 0) { ts("-$"); v = -v; } else ts("$"); td(v, true); }
static const char *const MONTH[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static void date(long time, int first) { ts(MONTH[(time % 48) >> 2]); ts(" "); td(time / 48 + first); }
static void at(int x, int y) { print(text, x, y); }
static void center(const char *s, int y) { print(s, (W - text_width(s)) / 2, y); }

static const char *said; static int said_t, said_x = -1, said_y; static bool said_loud;
static void say(const char *s, int frames = 110, int x = -1, int y = -1, bool loud = false) { said = s; said_t = frames; said_loud = loud; if (x >= 0) { said_x = x; said_y = y; } }
/* At most six words per message. 0: the advice or a mark on the map already gives the message. */
static const char *const SAYS[49] = {0, "More homes needed", "More shops needed", "More industry needed", "More roads needed", "Build more rail", 0, "People want a stadium", "Industry wants a seaport", "Shops want an airport",
    "Pollution is very high", "Crime is very high", "Traffic jams", "People want a fire station", "People want police", "Blackouts: see the power map", "Taxes are too high", "Roads decay: raise road funds", "Fire stations need funds", "Police need funds",
    "Fire!", "A monster!", "Tornado!", "Earthquake!", "A plane crashed", "A ship sank", "A train crashed", "A helicopter crashed", "Many people have no work", "The city is broke", "Fire bombs!", "More parks needed", "Explosion!", "Not enough money", "Clear the ground first",
    "Town: 2,000 people", "City: 10,000 people", "Capital: 50,000 people", "Metropolis: 100,000 people", "Megalopolis: 500,000 people", "Not enough power: build a plant", "Heavy traffic", "Flood!", "Nuclear meltdown!", "Riots in the streets!", 0, 0, 0, 0};
static bool end_won; static long short_at = -100;
struct Advice { const char *text; int tool; int x, y; }; static Advice advice();
static void ui_message(int n, int x, int y, bool picture, bool important) {
    if (n == MESSAGE_SCENARIO_WON || n == MESSAGE_SCENARIO_LOST) { end_won = n == MESSAGE_SCENARIO_WON; go(M_END); sound(end_won ? S_GOOD : S_BAD); return; }
    if (n <= MESSAGE_NEED_POLICE_STATION && advice().text) return;
    if (n == MESSAGE_NOT_ENOUGH_POWER) short_at = sim.cityTime;
    if (n == MESSAGE_EXPLOSION_REPORTED && said_t > 0) return;             /* The message about the exploded object is already on the screen. */
    if (n < 1 || n > 48 || !SAYS[n] || (said_t > 0 && said_loud && !important && n < MESSAGE_FIRE_REPORTED)) return;
    bool disaster = (n >= MESSAGE_FIRE_REPORTED && n <= MESSAGE_HELICOPTER_CRASHED) || n == MESSAGE_FIREBOMBING || (n >= MESSAGE_FLOODING_REPORTED && n <= MESSAGE_RIOTS_REPORTED), good = n >= MESSAGE_REACHED_TOWN && n <= MESSAGE_REACHED_MEGALOPOLIS;
    say(SAYS[n], disaster || good ? 180 : 130, x, y, disaster || good);
    if (good) sound(S_GOOD);
    else if (disaster) sound(n == MESSAGE_MONSTER_SIGHTED ? S_MONSTER : n == MESSAGE_EARTHQUAKE ? S_QUAKE : S_SIREN);
}
static bool same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static void ui_sound(const char *s, int, int) {
    static const struct { const char *name; int s; } S[] = {{"Explosion-High", S_BOOM}, {"Explosion-Low", S_BIGBOOM}, {"ExplosionHigh", S_BOOM}, {"ExplosionLow", S_BIGBOOM}, {"Monster", S_MONSTER}, {"HonkHonkLow", S_FOG}, {"FogHornLow", S_FOG}, {"HeavyTraffic", S_HORN}};
    for (auto &e : S) if (same(e.name, s)) { sound(e.s); return; }
}
static void ui_quake(int strength) { quake_t = strength / 12; }
static void ui_lose() {}
static bool budget_due;
static void ui_budget() { budget_due = true; }
static struct { int category, density, value, crime, pollution, growth, x, y; } look;
static void ui_status(int category, int density, int value, int crime, int pollution, int growth, int x, int y) { look = {category, density, value, crime, pollution, growth, x, y}; }

static Advice advice() {
    const Survey &s = now_;
    if (!s.homes) return {"Build homes", T_HOME, -1, 0};
    if (s.roadless) return {s.homes + s.shops + s.works > 1 ? "A building has no road" : "Homes need a road", T_ROAD, s.road_x, s.road_y};
    if (!s.plants) return {"Build a power plant", T_COAL, -1, 0};
    if (s.dark && sim.cityTime - short_at < 8) return {"Too little power: one more plant", T_COAL, -1, 0};
    if (s.dark && s.plants) return {"No power: lay a line", T_WIRE, s.dark_x, s.dark_y};
    if (!s.works) return {"People need work: industry", T_WORKS, -1, 0};
    if (!s.shops) return {"Now some shops", T_SHOP, -1, 0};
    return {0, -1, -1, 0};
}

enum { SAVE_MAGIC = 0x324c504d, SAVE_HEAD = 32 };
static int saving, save_note; static bool leaving; static int saved[8];
static bool has_save() { return save_get(0, saved, sizeof saved) == 0 && saved[0] == SAVE_MAGIC; }
static void save_run() {
    if (saving == 1) { sim.saveFile(file); saving = 2; }
    else {
        int h[8] = {SAVE_MAGIC, (int)sim.cityTime, sim.startingYear, now_people, sim.scoreWait > 0 ? sim.scenario : 0, sim.scoreWait, sim.disasterWait, sim.enableDisasters};
        bool ok = save_put(SAVE_HEAD, file, sizeof file) == 0 && save_put(0, h, sizeof h) == 0;
        saving = 0; if (save_note || !ok) say(ok ? "City saved" : "Could not save", 90);
    }
}

enum { J_NONE, J_LAND, J_FILE, J_CLEAR, J_LOAD, J_INIT, J_TITLE }; static int job, job_city, seed; enum { CITY_SAVED = 100 };
static void view_reset() {
    now_road = now_rail = now_police = now_fire = now_people = 0; short_at = -100;
    now_ = next_ = Survey{}; survey_x = 0; plants = 0; link_on = link_wait = 0; said_t = 0; said_x = -1; quake_t = 0; tool = tool_was = T_HOME;
}
static void sim_stop() { dropWork(); saving = 0; leaving = false; budget_due = false; playing = false; }
/* Map seeds with water and with room for a first town near the middle. seed is an index into this list. */
static const short LAND[] = {239, 85, 162, 1341, 260, 382, 188, 548, 555, 631, 996, 714, 739, 751, 846, 1339, 879, 1107, 1176, 1218, 1298, 1384, 1417, 1492}; enum { LANDS = sizeof LAND / sizeof *LAND };
static void land_begin(int s) { sim_stop(); seed = s; firstSeed = LAND[s]; sim.simInit(); view_reset(); map_begin(); layer = L_CITY; job = J_LAND; go(M_LAND); }
static void city_begin(int n) { sim_stop(); firstSeed = rndi(30000) + 1; job_city = n; job = J_FILE; go(M_LOADING); }
static int ground(int x, int y) {
    int free = 0;
    for (int i = -12; i <= 12; i += 3) for (int j = -6; j <= 6; j += 3) { int t = tile(x + i, y + j); free += t == DIRT ? 2 : t > LASTRIVEDGE ? 1 : 0; }
    return free;
}
static void find_ground() {
    int best = -1000;
    for (int x = 20; x <= 100; x += 4) for (int y = 14; y <= 86; y += 4) { int g = ground(x, y) * 4 - absoluteValue(x - 60) - absoluteValue(y - 50); if (g > best) { best = g; cx = x; cy = y; } }
}
static void city_ready() { playing = true; job = J_NONE; if (job_city < 0) find_ground(); else { cx = sim.cityCenterX; cy = sim.cityCenterY; tool = tool_was = T_LOOK; } cam_center(); }
static const struct { const char *name, *goal; } SCENARIO[8] = {
    {"Dullsville 1900", "30 years: reach 100,000 people"}, {"San Francisco 1906", "Quake! 5 years: 100,000 people"}, {"Hamburg 1944", "Bombs! 5 years: 100,000 people"}, {"Bern 1965", "10 years: end the traffic jams"},
    {"Tokyo 1957", "Monster! 5 years: score over 500"}, {"Detroit 1972", "10 years: bring down crime"}, {"Boston 2010", "Meltdown! 5 years: score over 500"}, {"Rio de Janeiro 2047", "Floods! 10 years: score over 500"}};
static void resume_scenario() {                                          /* The city file format does not store these values. */
    sim.enableDisasters = saved[7]; if (saved[4] <= SC_NONE || saved[4] >= SC_COUNT) return;
    sim.scenario = sim.scoreType = (Scenario)saved[4]; sim.scoreWait = (short)saved[5]; sim.disasterWait = (short)saved[6]; sim.disasterEvent = sim.disasterWait > 0 ? sim.scenario : SC_NONE;
}
static void job_run() {
    if (job == J_TITLE) { if (unpack(CITY[1])) { memcpy(sim.map, file + 6 * HISTORY_LENGTH + MISC_HISTORY_LENGTH, sizeof sim.map); job = J_NONE; } }
    else if (job == J_LAND) { if (sim.generateMap(LAND[seed])) { sim.generateSomeCity(LAND[seed]); sim.setGameLevelFunds(difficulty() ? LEVEL_HARD : LEVEL_EASY); job = J_INIT; job_city = -1; } }
    else if (job == J_FILE) { if (job_city == CITY_SAVED) { if (save_get(SAVE_HEAD, file, sizeof file) == 0) job = J_CLEAR; else { job = J_NONE; go(M_TITLE); } } else if (unpack(CITY[job_city])) job = J_CLEAR; }
    else if (job == J_CLEAR) { sim.simInit(); view_reset(); job = J_LOAD; }
    else if (job == J_LOAD) {
        if (job_city == CITY_SAVED) { sim.loadFile(file); if (has_save()) sim.startingYear = (short)saved[2]; } else sim.loadScenario((Scenario)(job_city + 1), file);
        job = J_INIT;
    }
    else if (job == J_INIT) { if (sim.doSimInit()) { sim.setSpeed(3); sim.setAutoGoto(false); if (job_city == CITY_SAVED && has_save()) resume_scenario(); if (mode == M_LOADING) { city_ready(); sel = 0; go(M_PLAY); if (job_city >= 0 && job_city < 8) say(SCENARIO[job_city].goal, 240, -1, -1, true); } else job = J_NONE; } }
}
static int fresh;                                                        /* Number of frames with a faster map survey, so that new advice appears quickly. */
#include "screens.h"

static void changed() {
    fresh = 6;
    memset(&next_, 0, sizeof next_); survey_x = 0; link_start(); sim.newMapFlags[MAP_TYPE_POWER] = 0; link_wait = tickOpen && sim.phaseCycle == 11 ? 2 : 1;      /* A power scan in progress misses the new tile. */
}
static void use(int fx, int fy) {
    int before = (int)sim.totalFunds; const Tool &t = TOOLS[tool];
    if (t.tool == TOOL_QUERY) { sim.doTool(TOOL_QUERY, (short)cx, (short)cy); go(M_LOOK); sound(S_OPEN); return; }
    if (fx >= 0) { sim.toolDrag((EditingTool)t.tool, (short)fx, (short)fy, (short)cx, (short)cy); if (sim.totalFunds < before) { sound(tool == T_DOZE ? S_DOZE : S_ROAD); changed(); } return; }
    ToolResult r = sim.doTool((EditingTool)t.tool, (short)cx, (short)cy);
    if (r == TOOLRESULT_OK) {
        if (is_plant(tile(cx, cy)) && plants < 40) plant[plants++] = (u16)(cx * WORLD_H + cy);
        if (sim.totalFunds < before) sound(tool == T_DOZE ? S_DOZE : t.size == 1 ? S_ROAD : t.size == 3 ? S_BUILD : S_BIG);
        changed(); built_x = cx; built_y = cy;
    } else { if (r == TOOLRESULT_NO_MONEY) say("Not enough money", 70); else if (r == TOOLRESULT_NEED_BULLDOZE || t.size > 1) say("Clear the ground first", 70); sound(S_NO); }
}
static void play_update() {
    static int held; int ox = cx, oy = cy, dx = 0, dy = 0; bool any = btn(BTN_LEFT) || btn(BTN_RIGHT) || btn(BTN_UP) || btn(BTN_DOWN);
    held = any ? held + 1 : 0; int rate = held > 26 && !btn(BTN_A) ? 1 : 2;
    if (btnp(BTN_LEFT, 7, rate)) dx--; if (btnp(BTN_RIGHT, 7, rate)) dx++; if (btnp(BTN_UP, 7, rate)) dy--; if (btnp(BTN_DOWN, 7, rate)) dy++;
    cx += dx; cy += dy; keep_on_map();
    if (btnp(BTN_A, -1, 0)) use(-1, -1);
    else if (btn(BTN_A) && (cx != ox || cy != oy) && TOOLS[tool].tool != TOOL_QUERY) {
        if (TOOLS[tool].size == 1) use(ox, oy);
        else { bool clear = true; int n = TOOLS[tool].size; for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) clear &= !blocked(cx - 1 + i, cy - 1 + j); if (clear) use(-1, -1); }
    }
    if (mode != M_PLAY) return;
    if (btnp(BTN_B, -1, 0)) { build_open(); go(M_BUILD); sound(S_OPEN); }
    else if (btnp(BTN_X, -1, 0)) { if (tool == T_DOZE) swap_to(tool_was); else swap_to(T_DOZE); keep_on_map(); sound(S_PICK); }
    else if (btnp(BTN_Y, -1, 0)) { map_open(); sound(S_OPEN); }
    else if (btnp(BTN_START, -1, 0)) { sel = 0; go(M_MENU); sound(S_OPEN); }
}

/* The simulation gets the remaining frame time, in units of about 0.03 ms on the ESP32-S3. At most three late ticks are made up. */
static int fast = 1;
static int work_play() { return (680 - (W / 16 + 1) * (VH / 16 + 1) * 4 / 5) * fast; }
static void sim_run(int work) {
    static int due;
    if (saving && tickOpen) { workLeft = work; sim.finishTick(); return; }
    if (saving) { save_run(); if (!saving && leaving) { leaving = false; title_open(); } return; }
    workLeft = work; due = due < 3 ? due + 1 : 3; int year = (int)(sim.cityTime / 48);
    while (due > 0 && workLeft > 0) {
        if (!sim.simTick()) break;
        due--;
        if (sim.cityTime / 48 != year) { saving = 1; save_note = 0; break; }
        if (sim.phaseCycle == 10 && sim.cityTime % 48 == 0) fund_effects();
        if (sim.phaseCycle == 9) { now_road = sim.roadTotal; now_rail = sim.railTotal; now_police = sim.policeStationPop; now_fire = sim.fireStationPop; now_people = (int)sim.getPopulation(); }
        if (link_on && sim.phaseCycle == 12 && sim.newMapFlags[MAP_TYPE_POWER]) { sim.newMapFlags[MAP_TYPE_POWER] = 0; if (link_wait > 0) link_wait--; }
        if (link_on && sim.phaseCycle == 9 && link_wait == 0 && flood_n == 0) link_on = 0;           /* The map scan after doPowerScan() has set the power on the tiles. */
    }
    if (budget_due && !tickOpen) { budget_due = false; budget_open(); say("The city is broke", 150); }
}
extern "C" void __wasm_call_ctors();
TC_EXPORT("init") void init() {
    __wasm_call_ctors();
    if (has("fast")) fast = 3;
    set_fps(30); W = width(); H = height(); VH = H - 16;
    sim.simInit(); seed = rndi(LANDS);
    title_open();
}
TC_EXPORT("update") void update() {
    tick++;
    if (said_t > 0) said_t--;
    if (job) { workLeft = mode == M_TITLE ? 370 : map_filled < WORLD_W && mode == M_LAND ? 370 : mode == M_LAND ? 480 : 600; job_run(); }
    switch (mode) {
        case M_TITLE: title_update(); break;
        case M_LAND: land_update(); break;
        case M_LOADING: break;
        case M_PLAY: play_update(); if (mode == M_PLAY) { cam_follow(); sim_run(work_play()); } break;
        case M_BUILD: build_update(); break;
        case M_MAP: { bool filling = map_filled < WORLD_W; map_update(); if (mode == M_MAP && !filling) sim_run(work_play()); break; }
        case M_MENU: menu_update(); break;
        case M_BUDGET: budget_update(); break;
        case M_REPORT: case M_LOOK: case M_END: if (btnp(BTN_A, -1, 0) || btnp(BTN_B, -1, 0) || btnp(BTN_START, -1, 0)) { if (mode == M_END && !end_won) title_open(); else go(M_PLAY); sound(S_CLOSE); } break;
        case M_SCENARIOS: scenarios_update(); break;
    }
    if (playing && mode != M_LAND) { if (flood_n > 0) link_run(250); else { survey_run(fresh > 0 ? 20 : 5); if (fresh > 0) fresh--; } if (mode == M_PLAY) animate(); }
}
#ifdef TRACE
static void trace() {
    if (tick % 20) return;
    int moving = 0; for (SimSprite *s = sim.spriteList; s; s = s->next) moving += s->type != SPRITE_EXPLOSION && s->frame > 0;
    int v[] = {tick, mode, now_.homes, now_.shops, now_.works, now_.plants, now_.dark, now_.roadless, now_people, (int)sim.totalFunds, (int)sim.cityTime, sim.scenario, moving, sim.simSpeed}; t0(); ts("@");
    for (int i : v) { td(i); ts(" "); } printh(text);
}
#endif
TC_EXPORT("draw") void draw() {
    cls(0); color(7); font(0);
#ifdef TRACE
    trace();
#endif
    switch (mode) {
        case M_TITLE: title_draw(); break;
        case M_LAND: land_draw(); break;
        case M_SCENARIOS: title_back(); scenarios_draw(); break;
        case M_LOADING: center("...", H / 2 - 5); break;
        case M_MAP: map_screen_draw(); break;
        default:
            draw_city(true); if (mode == M_PLAY || mode == M_BUILD) draw_cursor(); status_draw(); if (mode == M_PLAY) message_draw();
            if (mode == M_BUILD) build_draw(); if (mode == M_MENU) menu_draw(); if (mode == M_BUDGET) budget_draw(); if (mode == M_REPORT) report_draw(); if (mode == M_LOOK) look_draw(); if (mode == M_END) end_draw();
    }
}
