/* Benchmark of single parts of the simulation. Build with -DCITY_NO and -DWHAT (tests/bench.sh). */
#include "../src/core.h"
#include "../src/gen/data.h"
static void ui_message(int, int, int, bool, bool) {} static void ui_sound(const char *, int, int) {} static void ui_quake(int) {} static void ui_lose() {} static void ui_budget() {}
static void ui_status(int, int, int, int, int, int, int, int) {}
static Micropolis m; static int n; static int used;
extern "C" void __wasm_call_ctors();
TC_EXPORT("init") void init() { __wasm_call_ctors(); m.simInit(); }
TC_EXPORT("update") void update() {
    n++;
    workLeft = 1 << 28;
    if (n == 1) { unpack(CITY[CITY_NO]); return; }
    if (n == 2) { if (CITY_NO < 8) m.loadScenario((Scenario)(CITY_NO + 1), file); else m.loadFile(file); m.setSpeed(3); return; }
    workLeft = 1 << 28;
    if (n == 3) { m.doSimInit(); m.enableDisasters = false; return; }
    if (n < 100) return;
    if (WHAT == 1) m.mapScan(0, 120);
    if (WHAT == 2) { m.powerStackPointer = 0; for (int x = 0; x < 120; x++) for (int y = 0; y < 100; y++) if ((m.map[x][y] & LOMASK) == POWERPLANT || (m.map[x][y] & LOMASK) == NUCLEAR) m.pushPowerStack(Position(x, y)); m.doPowerScan(); }
    if (WHAT == 3) m.pollutionTerrainLandValueScan();
    if (WHAT == 4) m.crimeScan();
    if (WHAT == 5) m.populationDensityScan();
    if (WHAT == 6) m.fireAnalysis();
    if (WHAT == 7) m.decTrafficMap();
    if (WHAT == 8) { m.doSmooth1(); workLeft = 1 << 28; }
    if (WHAT == 9) m.smoothTerrain();
    if (WHAT == 10) m.moveObjects();
    if (WHAT == 11) { m.take10Census(); }
    if (WHAT == 12) { m.cityEvaluation(); }
    if (WHAT == 13) { m.animateTiles(); }
    if (WHAT == 14) { m.generateMap(n); }
    if (WHAT == 15) { m.clearCensus(); }
    used = (1 << 28) - workLeft;
    if (n == 119) { char b[16]; int k = 15; b[k] = 0; int v = used; do b[--k] = (char)('0' + v % 10); while (v /= 10); b[--k] = '@'; printh(b + k); }
}
TC_EXPORT("draw") void draw() { pset(n % 100, 0, 7); }
