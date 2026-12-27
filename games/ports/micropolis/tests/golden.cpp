/* golden.cpp - the runs of tests/cases.txt in the real module: load, seed, speed 3, ticks, one report line every EVERY ticks (printh). BUDGET: the work of one call of simTick(), 0 = no limit.
   -DCITY_NO=.. -DCITY_KIND='S' (scenario), 'c' (city file) or 'G' (generated) -DSEED=.. -DTICKS=.. -DEVERY=.. -DTOOLS=0/1 -DBUDGET=..; the lines must equal the ones of the original (golden/). */
#ifndef PER
#define PER 4          /* ticks per update at most */
#endif
#include "../src/core.h"
#include "../src/gen/data.h"
#include "cities.h"
static void ui_message(int, int, int, bool, bool) {} static void ui_sound(const char *, int, int) {} static void ui_quake(int) {} static void ui_lose() {} static void ui_budget() {}
static void ui_status(int, int, int, int, int, int, int, int) {}
static Micropolis m;
static char buf[400]; static int bn;
static void s(const char *t) { while (*t) buf[bn++] = *t++; }
static void d(long v) { char t[12]; int n = 0; if (v < 0) { buf[bn++] = '-'; } unsigned long u = v < 0 ? -(unsigned long)v : (unsigned long)v; do t[n++] = (char)('0' + u % 10); while (u /= 10); while (n) buf[bn++] = t[--n]; }
static void list(const char *name, const long *v, int n) { s(name); for (int i = 0; i < n; i++) { if (i) s(","); d(v[i]); } }
static void pct(float f) { long v = (long)(f * 1000000 + 0.5f); d(v / 1000000); if (v % 1000000) { s("."); long k = 100000; v %= 1000000; while (v) { d(v / k); v %= k; k /= 10; } } }
static void report(int i) {
    u32 h = 2166136261u; for (int x = 0; x < WORLD_W; x++) for (int y = 0; y < WORLD_H; y++) { h ^= m.map[x][y]; h *= 16777619u; }
    bn = 0; s("@"); d(i); s(" t="); d(m.cityTime); s(" f="); d(m.totalFunds);
    { long v[] = {m.resPop, m.comPop, m.indPop, m.totalPop}; list(" pop=", v, 4); } s(" cls="); d(m.cityClass); s(" score="); d(m.cityScore);
    { long v[] = {m.resValve, m.comValve, m.indValve}; list(" valves=", v, 3); } s(" crime="); d(m.crimeAverage); s(" poll="); d(m.pollutionAverage); s(" lv="); d(m.landValueAverage);
    s(" traf="); d(m.trafficAverage); s(" pow="); d(m.poweredZoneCount); s(" road="); d(m.roadTotal); s(" rail="); d(m.railTotal); s(" fire="); d(m.firePop);
    s(" pct="); pct(m.policePercent); s(","); pct(m.firePercent); s(","); pct(m.roadPercent); s(" rnd="); d((int)m.nextRandom); s(" hash=");
    for (int k = 28; k >= 0; k -= 4) buf[bn++] = "0123456789abcdef"[h >> k & 15];
    buf[bn] = 0; printh(buf);
}
static u32 ts = 12345; static int trnd(int n) { ts = ts * 1664525u + 1013904223u; return (int)((ts >> 8) % (u32)n); }
static int now, busy, calls;
extern "C" void __wasm_call_ctors();
TC_EXPORT("init") void init() {
    __wasm_call_ctors();
    firstSeed = SEED; m.simInit();
}
static bool start() {
    if (CITY_KIND == 'G') { if (!m.generateMap(CITY_NO)) return false; m.generateSomeCity(CITY_NO); } else { if (!unpack(CITY_KIND == 'c' ? TEST_CITY[CITY_NO] : CITY[CITY_NO])) return false; if (CITY_KIND == 'S') m.loadScenario((Scenario)(CITY_NO + 1), file); else m.loadFile(file); }
    return true;
}
static void step_tools(int i) {
    if (!TOOLS || i % 6) return;
    int kind = trnd(5); EditingTool tool = (EditingTool)trnd(20); if (tool == TOOL_QUERY) tool = TOOL_ROAD;
    int x = trnd(WORLD_W), y = trnd(WORLD_H);
    if (kind == 0) { int tx = x + trnd(21) - 10, ty = y + trnd(21) - 10; tx = clamp(tx, 0, WORLD_W - 1); ty = clamp(ty, 0, WORLD_H - 1); m.toolDrag(tool, x, y, tx, ty); } else m.toolDown(tool, x, y);
}
TC_EXPORT("update") void update() {
    static int phase;
    workLeft = BUDGET ? BUDGET : 0x7fffffff;
    if (phase == 0) { if (start()) phase = 1; return; }
    if (phase == 1) { if (!m.doSimInit()) return; m.seedRandom(SEED); m.setSpeed(3); report(0); if (TOOLS) m.setFunds(2000000); phase = 2; return; }
    if (now > TICKS) return;
    for (int k = 0; k < PER && now <= TICKS; k++) {
        if (!busy) { if (++now > TICKS) { printh("@end"); return; } step_tools(now); busy = 1; }
        calls++; if (!m.simTick()) return;
        busy = 0; if (now % EVERY == 0) report(now);
    }
}
TC_EXPORT("draw") void draw() { static int t; pset(t++ % 100, 0, 7); }
