#!/usr/bin/env python3
"""Writes sim/: the simulation core of Micropolis (MicropolisCore, C++) with the changes listed in this script and no other changes.
Source: https://github.com/SimHacker/micropolis, commit c98f6b08519887b450d9be198bfca5237aab6d0c, MicropolisCore/src/MicropolisEngine/src (GPL-3.0-or-later with the additional terms in each file).
MICROPOLIS_SRC names the clone (default: sources/micropolis of the repository).
The module has no libc and no STL. Heavy loops can stop and resume in the next frame. The order of work and of random numbers must not change.
Every replacement must match exactly as often as stated, so a different source fails."""
import os, re
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
SRC = os.path.join(os.environ.get("MICROPOLIS_SRC", os.path.join(ROOT, "../../../sources/micropolis")), "MicropolisCore/src/MicropolisEngine/src")
OUT = os.path.join(ROOT, "sim")
os.makedirs(OUT, exist_ok=True)
T = {}
for n in ("allocate animate budget connect disasters evaluate fileio generate graph initialize main message micropolis position power random scan simulate sprite stubs tool traffic update utilities zone").split():
    T[n + ".cpp"] = open(os.path.join(SRC, n + ".cpp"), encoding="utf-8", errors="replace").read()
for n in "data_types generate map_type micropolis position text tool".split():
    T[n + ".h"] = open(os.path.join(SRC, n + ".h"), encoding="utf-8", errors="replace").read()

def sub(f, a, b, n=1):
    c = T[f].count(a)
    assert c == n, (f, a[:70], c)
    T[f] = T[f].replace(a, b)
def rx(f, a, b, n=1, flags=re.S):
    T[f], c = re.subn(a, b, T[f], flags=flags)
    assert n is None or c == n, (f, a[:70], c)
def func(f, head):
    i = T[f].index(head); assert T[f].count(head) == 1, (f, head)
    i = T[f].rindex("\n", 0, i) + 1
    return i, T[f].index("\n}\n", i) + 3
def replace(f, head, new):
    i, j = func(f, head); T[f] = T[f][:i] + new + T[f][j:]
def inside(f, head, pairs):
    i, j = func(f, head); body = T[f][i:j]
    for a, b in pairs:
        assert body.count(a) == 1, (f, head, a[:60], body.count(a)); body = body.replace(a, b)
    T[f] = T[f][:i] + body + T[f][j:]

for f in T:                                             # One translation unit: src/main.cpp includes the files in order
    if f.endswith(".cpp"):
        T[f] = re.sub(r'#include "(stdafx|micropolis|text|stubs)\.h"\n', "", T[f]); T[f] = re.sub(r'#include <cassert>\n', "", T[f])

rx("micropolis.h", r'#include <stdio\.h>.*?#include <map>\n', '#include "shim.h"\n')
sub("micropolis.h", 'fprintf(stderr, "Code unexpectedly executed at line %d, at file %s\\n", line, fname);\n\n    exit(1);' if 'fname);\n\n    exit(1);' in T["micropolis.h"] else 'fprintf(stderr, "Code unexpectedly executed at line %d, at file %s\\n", line, fname);\n    exit(1);', "(void)line; (void)fname; __builtin_trap();")
rx("micropolis.h", r"typedef void \(\*CallbackFunction\)\(.*?\);\n", "")
rx("micropolis.h", r"\nclass Resource \{.*?\n\};\n", "\n"); rx("micropolis.h", r"\nclass StringTable \{.*?\n\};\n", "\n")
sub("micropolis.h", "    unsigned short *map[WORLD_W];", "    unsigned short map[WORLD_W][WORLD_H];")
for n in "res com ind money pollution crime".split(): rx("micropolis.h", r"    short \*%sHist;" % n, "    short %sHist[HISTORY_LENGTH / 2];" % n)
sub("micropolis.h", "    short *miscHist;", "    short miscHist[MISC_HISTORY_LENGTH / 2];")
rx("micropolis.h", r"    unsigned short \*mapBase;\n", ""); rx("micropolis.h", r"    void destroyMapArrays\(\);\n", "")
rx("micropolis.h", r"    std::string (cityFileName|homeDir|resourceDir);[^\n]*\n", "", 3)
sub("micropolis.h", "    std::string cityName; ", "    const char *cityName; ")
rx("micropolis.h", r"    Resource \*resources;[^\n]*\n", ""); rx("micropolis.h", r"    StringTable \*stringTables;[^\n]*\n", "")
rx("micropolis.h", r"    Resource \*getResource\([^;]*;\n", ""); rx("micropolis.h", r"    void getIndString\([^;]*;\n", "")
rx("micropolis.h", r"    CallbackFunction callbackHook;", ""); rx("micropolis.h", r"    void \*callbackData;", "")
rx("micropolis.h", r"    void callback\(const char \*name, const char \*params, \.\.\.\);", "    template <typename... A> inline void callback(const char *, const char *, A...) {}   // messages the port does not show")
rx("micropolis.h", r"    Quad tickCount\(\);\n", ""); rx("micropolis.h", r"    Ptr newPtr\(int size\);\n", ""); rx("micropolis.h", r"    void freePtr\(void \*data\);\n", "")
sub("micropolis.h", "    void setCityName(const std::string &name);\n", ""); sub("micropolis.h", "    void setCleanCityName(const std::string &name);", "    void setCleanCityName(const char *name);")
rx("micropolis.h", r"    void makeDollarDecimalStr\([^;]*;\n", "")
rx("micropolis.h", r"    void environmentInit\(\);\n", ""); rx("micropolis.h", r"    void simHeat\(\);\n", "")
rx("micropolis.h", r"    bool loadFileDir\(.*?    void saveCityAs\(const char \*filename\);\n", """    void loadFile(const unsigned char *file);       // the 27120 bytes of a city file, words little-endian
    void saveFile(unsigned char *file);
    void loadScenario(Scenario s, const unsigned char *file);
""")
sub("micropolis.h", "    void simTick();", "    bool simTick();                 // false: the work of this frame is used up, call it again to go on with the same tick\n    bool finishTick();              // goes on with an open tick even when the game is paused; false: not done yet")
sub("micropolis.h", "    void simLoop(bool doSim);", "    bool simLoop(bool doSim);")
for n in ("simFrame", "simulate", "doSimInit", "decTrafficMap", "fireAnalysis", "populationDensityScan", "pollutionTerrainLandValueScan", "crimeScan", "doPowerScan"): sub("micropolis.h", "    void %s();" % n, "    bool %s();" % n)
sub("micropolis.h", "    void mapScan(int x1, int x2);", "    bool mapScan(int x1, int x2);")
sub("micropolis.h", "    ~Micropolis();\n", ""); sub("micropolis.h", "    void destroy();\n", "")
T["micropolis.h"] = T["micropolis.h"].replace("\nprivate:\n", "\npublic:\n").replace("\n  private:\n", "\n  public:\n")      # Everything is public because the front end is in the same module and reads the state directly

rx("map_type.h", r"    const int MAP_BLOCKSIZE;\n", "    static const int MAP_BLOCKSIZE = BLKSIZE;\n")
rx("map_type.h", r"    const int MAP_W; ", "    static const int MAP_W = (WORLD_W + BLKSIZE - 1) / BLKSIZE; "); rx("map_type.h", r"    const int MAP_H; ", "    static const int MAP_H = (WORLD_H + BLKSIZE - 1) / BLKSIZE; ")
sub("map_type.h", """            MAP_BLOCKSIZE(BLKSIZE),
            MAP_W((WORLD_W + BLKSIZE - 1) / BLKSIZE),
            MAP_H((WORLD_H + BLKSIZE - 1) / BLKSIZE),
""", "", 2)
sub("map_type.h", "    ~Map();\n", ""); rx("map_type.h", r"/\*\* Generic map destructor \*/\ntemplate <typename DATA, int BLKSIZE>\nMap<DATA, BLKSIZE>::~Map\(\)\n\{\n\}\n", "")
sub("map_type.h", "    inline bool worldOnMap(int x, int y) const;\n\n    DATA *getBase();\n\nprivate:", "    inline bool worldOnMap(int x, int y) const;\n\n    DATA *getBase();\n\npublic:")

rx("allocate.cpp", r"void Micropolis::initMapArrays\(\)\n\{.*\Z", """void Micropolis::initMapArrays()
{
}
""")
# The arrays are members of a static object, which starts zeroed. No destructor or pointer setup is needed.
rx("micropolis.cpp", r"/\*\* Simulator destructor\. \*/.*?\n\}\n", ""); rx("micropolis.cpp", r"void Micropolis::destroy\(\)\n\{.*?\n\}\n", "")
sub("micropolis.cpp", "    memset(map, 0, sizeof(short *) * WORLD_W);", "    memset(map, 0, sizeof map);")
rx("micropolis.cpp", r"    (mapBase|resHist|comHist|indHist|moneyHist|pollutionHist|crimeHist|miscHist|resources|stringTables|callbackHook|callbackData) = NULL;\n", "", 12)
rx("micropolis.cpp", r'    (cityFileName|homeDir|resourceDir) = "";\n', "", 3)
rx("main.cpp", r"/\*\*[^/]*?\*/\nstatic bool testDirectory\(.*?\n\}\n", ""); rx("main.cpp", r"/\*\* Locate resource directory\. \*/.*?\n\}\n", "")
i = T["main.cpp"].index("void Micropolis::simLoop(bool doSim)"); k = T["main.cpp"].index("void Micropolis::simUpdate()"); k = T["main.cpp"].index("\n}\n", k) + 3
T["main.cpp"] = T["main.cpp"][:k] + "\n\n// simHeat() (a cellular automaton that the game never starts) is left out\n\n" + T["main.cpp"][i:]
replace("main.cpp", "void Micropolis::simLoop(bool doSim)", """bool Micropolis::simLoop(bool doSim)
{
    if (doSim && !simFrame()) return false;       // RESUMABLE: the sprites move when the whole phase is done
    moveObjects();
    simRobots();
    simLoops++;
    return true;
}
""")
replace("main.cpp", "void Micropolis::simTick()", """bool Micropolis::simTick()
{
    if (simSpeed) {                               // simPasses is always 1 in the game
        if (!simLoop(true)) return false;
    }
    simUpdate();
    return true;
}


/** The rest of a tick that was stopped, also in a paused game: a save needs the end of the tick. */
bool Micropolis::finishTick()
{
    if (!tickOpen) return true;
    short speed = simSpeed;
    simSpeed = tickSpeed;
    simTick();
    simSpeed = speed;
    return !tickOpen;
}
""")
rx("main.cpp", r"    blinkFlag = [^;]*tickCount[^;]*;", "    // blinkFlag follows the clock in the original, the front end has its own")
sub("sprite.cpp", "    register ", "    ")
rx("random.cpp", r"void Micropolis::randomlySeedRandom\(\)\n\{.*?\n\}\n", """void Micropolis::randomlySeedRandom()
{
    seedRandom(firstSeed);                        // the clock in the original
}
""")
i = T["fileio.cpp"].index("#ifdef IS_INTEL") if "#ifdef IS_INTEL" in T["fileio.cpp"] else T["fileio.cpp"].index("/**\n * Convert an array of short")
j = T["fileio.cpp"].index("/**\n * Load a file, and initialize the game variables.")
T["fileio.cpp"] = T["fileio.cpp"][:i] + """/** The words of a city file. The original's are big-endian on disk; tools/gen_data.py turns them, so here and in the save they lie as in memory. */
static const unsigned char *load_short(short *buf, int len, const unsigned char *p) { memcpy(buf, p, len * 2); return p + len * 2; }
static unsigned char *save_short(const short *buf, int len, unsigned char *p) { memcpy(p, buf, len * 2); return p + len * 2; }
/** A long is two words of the file, the high word first. */
static long get_long(const short *w) { return (long)((unsigned)(unsigned short)w[0] << 16 | (unsigned short)w[1]); }
static void put_long(short *w, long v) { w[0] = (short)(v >> 16); w[1] = (short)v; }

/** loadFileDir of the original: the order of the parts is the file's. */
static void load_parts(Micropolis *m, const unsigned char *f)
{
    f = load_short(m->resHist, HISTORY_LENGTH / 2, f);
    f = load_short(m->comHist, HISTORY_LENGTH / 2, f);
    f = load_short(m->indHist, HISTORY_LENGTH / 2, f);
    f = load_short(m->crimeHist, HISTORY_LENGTH / 2, f);
    f = load_short(m->pollutionHist, HISTORY_LENGTH / 2, f);
    f = load_short(m->moneyHist, HISTORY_LENGTH / 2, f);
    f = load_short(m->miscHist, MISC_HISTORY_LENGTH / 2, f);
    load_short((short *)&m->map[0][0], WORLD_W * WORLD_H, f);
}

""" + T["fileio.cpp"][j:]
inside("fileio.cpp", "bool Micropolis::loadFile(const char *filename)", [
    ("bool Micropolis::loadFile(const char *filename)", "void Micropolis::loadFile(const unsigned char *file)"),
    ("    if (!loadFileDir(filename, NULL)) {\n        return false;\n    }\n", "    load_parts(this, file);\n"),
    ("    n = *(Quad *)(miscHist + 50);\n    HALF_SWAP_LONGS(&n, 1);\n", "    n = get_long(miscHist + 50);\n"), ("    n = *(Quad *)(miscHist + 8);\n    HALF_SWAP_LONGS(&n, 1);\n", "    n = get_long(miscHist + 8);\n"),
    ("    n = *(Quad *)(miscHist + 58);\n    HALF_SWAP_LONGS(&n, 1);\n", "    n = get_long(miscHist + 58);\n"), ("    n = *(Quad *)(miscHist + 60);\n    HALF_SWAP_LONGS(&n, 1);\n", "    n = get_long(miscHist + 60);\n"),
    ("    n = *(Quad *)(miscHist + 62);\n    HALF_SWAP_LONGS(&n, 1);\n", "    n = get_long(miscHist + 62);\n"),
    ("""    policePercent =
        (float)(*(Quad*)(miscHist + 58)) /
        (float)65536.0;   /* and 59 */
    firePercent =
        (float)(*(Quad*)(miscHist + 60)) /
        (float)65536.0;   /* and 61 */
    roadPercent =
        (float)(*(Quad*)(miscHist + 62)) /
        (float)65536.0;   /* and 63 */
""", "    // DEFECT: the original reads the three percentages again without swapping the words\n"),
    ("    doSimInit();\n    invalidateMaps();\n\n    return true;\n", "    initOpen = true;                              // RESUMABLE: the caller runs doSimInit() until it is done\n    invalidateMaps();\n")])
inside("fileio.cpp", "bool Micropolis::saveFile(const char *filename)", [
    ("bool Micropolis::saveFile(const char *filename)", "void Micropolis::saveFile(unsigned char *file)"),
    ("    FILE *f;\n\n    if ((f = fopen(filename, \"wb\")) == NULL) {\n        /// @todo Report error saving file.\n        return false;\n    }\n", "")])
for off in (50, 8, 58, 60, 62): sub("fileio.cpp", "    HALF_SWAP_LONGS(&n, 1);\n    (*(Quad *)(miscHist + %d)) = n;\n" % off, "    put_long(miscHist + %d, n);\n" % off)
rx("fileio.cpp", r"    bool result =\n        save_short\(resHist.*?    return result;\n", """    file = save_short(resHist, HISTORY_LENGTH / 2, file);
    file = save_short(comHist, HISTORY_LENGTH / 2, file);
    file = save_short(indHist, HISTORY_LENGTH / 2, file);
    file = save_short(crimeHist, HISTORY_LENGTH / 2, file);
    file = save_short(pollutionHist, HISTORY_LENGTH / 2, file);
    file = save_short(moneyHist, HISTORY_LENGTH / 2, file);
    file = save_short(miscHist, MISC_HISTORY_LENGTH / 2, file);
    save_short((short *)&map[0][0], WORLD_W * WORLD_H, file);
""")
inside("fileio.cpp", "void Micropolis::loadScenario(Scenario s)", [("void Micropolis::loadScenario(Scenario s)", "void Micropolis::loadScenario(Scenario s, const unsigned char *file)"), ("    const char *fname = NULL;\n", ""), ('    cityFileName = "";\n', ""),
    ("    loadFileDir(\n        fname,\n        resourceDir.c_str());\n", "    load_parts(this, file);\n"), ("    doSimInit();\n    didLoadScenario();\n", "    initOpen = true;                              // RESUMABLE\n")])
rx("fileio.cpp", r'            fname = "snro\.\d+";\n', "", 8)
T["fileio.cpp"] = T["fileio.cpp"][:T["fileio.cpp"].index("/** Report to the front-end that the scenario was loaded. */")]
T["micropolis.h"] = T["micropolis.h"].replace("    void didLoadScenario();\n", "")
sub("micropolis.h", "    void generateMap(int seed);", "    bool generateMap(int seed);"); sub("micropolis.h", "    void doTrees();", "    bool doTrees();"); sub("micropolis.h", "    void smoothTrees();", "    bool smoothTrees();"); sub("micropolis.h", "    void makeIsland();", "    bool makeIsland();"); sub("micropolis.h", "    void smoothRiver();", "    bool smoothRiver();")
rx("generate.cpp", r"/\*\*(?:(?!\*/).)*?\*/\nvoid Micropolis::generateMap\(\)\n\{.*?\n\}\n", ""); sub("micropolis.h", "    void generateMap();\n", "")
rx("generate.cpp", r"/\*\* Temporary function to prevent breaking a lot of code\. \*/\nvoid Micropolis::smoothTreesAt\(.*?\n\}\n", ""); sub("micropolis.h", "    void smoothTreesAt(int x, int y, bool preserve);\n", "")
S = "void Micropolis::generateMap(int seed)"
inside("generate.cpp", S, [(S, "bool Micropolis::generateMap(int seed)"), ("    generatedCitySeed = seed;\n", "    RESUME\n    generatedCitySeed = seed;\n"),
    ("            makeIsland();\n            return;\n", "            while (!makeIsland()) { workLeft = 0; YIELD }\n            at = 0;\n            return true;\n"),
    ("    smoothRiver();\n", "    workLeft -= 3000; YIELD\n    while (!smoothRiver()) { workLeft = 0; YIELD }\n"), ("        doTrees();\n    }\n", "        while (!doTrees()) { workLeft = 0; YIELD }\n    }\n    FINISH;\n")])
for k in ("B", "S"):
    sub("micropolis.h", "    Direction2 do%sRiver(const Position &riverPos," % k, "    bool do%sRiver(const Position &riverPos," % k)
    S = "Direction2 Micropolis::do%sRiver(const Position &riverPos," % k
    n = 4 if k == "B" else 3
    inside("generate.cpp", S, [(S, "bool Micropolis::do%sRiver(const Position &riverPos," % k), ("    int rate1, rate2;\n", "    int rate1, rate2;\n    static Position pos;\n    static Direction2 terrainDir;\n"), ("Direction2 terrainDir)\n", "Direction2 startDir)\n"),
        ("    Position pos(riverPos);\n", "    RESUME\n    pos = riverPos;\n    terrainDir = startDir;\n"), ("        pos.move(terrainDir);\n", "        pos.move(terrainDir);\n        workLeft -= %d;\n        YIELD\n" % (20 if k == "B" else 11)), ("    return terrainDir;\n", "    riverEnd = terrainDir;\n    FINISH;\n")])
sub("micropolis.h", "    void doRivers(const Position &terrainPos);", "    bool doRivers(const Position &terrainPos);\n    Direction2 riverEnd;"); sub("micropolis.h", "    void makeLakes();", "    bool makeLakes();")
S = "void Micropolis::doRivers(const Position &terrainPos)"
inside("generate.cpp", S, [(S, "bool Micropolis::doRivers(const Position &terrainPos)"), ("    Direction2 riverDir;   // Global direction of the river\n    Direction2 terrainDir; // Local direction of the river\n", "    static Direction2 riverDir;   // Global direction of the river\n    static Direction2 terrainDir; // Local direction of the river\n\n    RESUME\n"),
    ("    doBRiver(terrainPos, riverDir, riverDir);\n\n    riverDir = rotate180(riverDir);\n    terrainDir = doBRiver(terrainPos, riverDir, riverDir);\n", "    while (!doBRiver(terrainPos, riverDir, riverDir)) { workLeft = 0; YIELD }\n\n    riverDir = rotate180(riverDir);\n    while (!doBRiver(terrainPos, riverDir, riverDir)) { workLeft = 0; YIELD }\n    terrainDir = riverEnd;\n"),
    ("    doSRiver(terrainPos, riverDir, terrainDir);\n", "    while (!doSRiver(terrainPos, riverDir, terrainDir)) { workLeft = 0; YIELD }\n    FINISH;\n")])
S = "void Micropolis::makeLakes()"
inside("generate.cpp", S, [(S, "bool Micropolis::makeLakes()"), ("    short numLakes;\n", "    static short numLakes;\n\n    RESUME\n"), ("        int x = getRandom(WORLD_W - 21) + 10;\n", "        {\n        int x = getRandom(WORLD_W - 21) + 10;\n"), ("        numLakes--;\n    }\n", "        }\n        numLakes--;\n        workLeft -= 120;\n        YIELD\n    }\n    FINISH;\n")])
S = "bool Micropolis::generateMap(int seed)"
inside("generate.cpp", S, [("        int terrainXStart = 40", "        static Position start;\n        start.posX = 40"), ("        int terrainYStart = 33", "        start.posY = 33"), ("        Position terrainPos(terrainXStart, terrainYStart);\n\n        doRivers(terrainPos);\n", "        while (!doRivers(start)) { workLeft = 0; YIELD }\n"),
    ("        makeLakes();\n", "        while (!makeLakes()) { workLeft = 0; YIELD }\n"), ("    workLeft -= 3000; YIELD\n", "")])
S = "void Micropolis::makeIsland()"
inside("generate.cpp", S, [(S, "bool Micropolis::makeIsland()"), ("    makeNakedIsland();\n    smoothRiver();\n    doTrees();\n", "    RESUME\n    makeNakedIsland();\n    workLeft -= 3000; YIELD\n    while (!smoothRiver()) { workLeft = 0; YIELD }\n    while (!doTrees()) { workLeft = 0; YIELD }\n    FINISH;\n")])
S = "void Micropolis::doTrees()"
inside("generate.cpp", S, [(S, "bool Micropolis::doTrees()"), ("    short Amount, x, xloc, yloc;\n", "    static short Amount, x;\n    short xloc, yloc;\n\n    RESUME\n"), ("        treeSplash(xloc, yloc);\n", "        treeSplash(xloc, yloc);\n        workLeft -= 220;\n        YIELD\n"),
    ("    smoothTrees();\n    smoothTrees();\n", "    while (!smoothTrees()) { workLeft = 0; YIELD }\n    while (!smoothTrees()) { workLeft = 0; YIELD }\n    FINISH;\n")])
replace("generate.cpp", "void Micropolis::smoothTrees()", """bool Micropolis::smoothTrees()
{
    static const short treeTable[16] = { 0, 0, 0, 34, 0, 0, 36, 35, 0, 32, 0, 33, 30, 31, 29, 37 };     // smoothTreesAt()
    static short x;

    RESUME
    for (x = 0; x < WORLD_W; x++) {
        workLeft -= 10;
        YIELD
        MapValue *c = map[x];
        for (int y = 0; y < WORLD_H; y++) {
            if (!isTree(c[y])) continue;
            int bits = (x > 0 && isTree(c[y - WORLD_H]) ? 8 : 0) | (y < WORLD_H - 1 && isTree(c[y + 1]) ? 4 : 0) | (x < WORLD_W - 1 && isTree(c[y + WORLD_H]) ? 2 : 0) | (y > 0 && isTree(c[y - 1]) ? 1 : 0);
            int temp = treeTable[bits];
            if (temp && temp != WOODS && (x + y) & 1) temp -= 8;
            c[y] = temp ? temp | BLBNBIT : 0;
        }
        workLeft -= 15;
    }
    FINISH;
}
""")
S = "void Micropolis::smoothRiver()"
inside("generate.cpp", S, [(S, "bool Micropolis::smoothRiver()"), ("    short temp, x, y;\n", "    short temp, y;\n    static short x;\n\n    RESUME\n"), ("    for (x = 0; x < WORLD_W; x++) {\n", "    for (x = 0; x < WORLD_W; x++) {\n        workLeft -= 12;\n        YIELD\n"), ("                map[x][y] = temp;\n            }\n        }\n    }\n", "                map[x][y] = temp;\n            }\n        }\n    }\n    FINISH;\n")])
sub("generate.cpp", "    generateMap(seed);\n", "    // generateMap(seed) is done already\n    workLeft = 0;\n")
sub("generate.cpp", '    cityFileName = "";\n', ""); sub("generate.cpp", "    doSimInit();\n\n    simUpdate();\n", "    initOpen = true;                              // RESUMABLE; simUpdate() only refreshes the front end\n")
rx("message.cpp", r'    callback\("update", "sdddbb", "message",.*?;\n', "    ui_message(mesgNum, x, y, picture, important);\n"); sub("message.cpp", '    callback("loseGame", "");', "    ui_lose();")
rx("utilities.cpp", r"/\* comefrom: drawTaxesCollected.*?\*/\nvoid Micropolis::makeDollarDecimalStr\(.*?\n\}\n", ""); rx("utilities.cpp", r"void Micropolis::setCityName\(const std::string &name\)\n\{.*?\n\}\n", "")
sub("utilities.cpp", "void Micropolis::setCleanCityName(const std::string &name)", "void Micropolis::setCleanCityName(const char *name)")
sub("budget.cpp", '    callback("showBudgetAndWait", "");', "    ui_budget();")
i = T["stubs.cpp"].index("/**\n * Deduct \\a dollars from the player funds."); T["stubs.cpp"] = T["stubs.cpp"][:T["stubs.cpp"].index("/** @file stubs.cpp")] + "/** @file stubs.cpp */\n\n\n" + T["stubs.cpp"][i:]
for h in (r"Quad Micropolis::tickCount\(\)", r"Ptr Micropolis::newPtr\(int size\)", r"void Micropolis::freePtr\(void \*data\)", r"void Micropolis::callback\([^\n]*"): rx("stubs.cpp", r"/\*\*(?:(?!\*/).)*?\*/\n" + h + r"\n\{.*?\n\}\n", "")
sub("stubs.cpp", '        callback("makeSound", "ssdd", channel, sound, x, y);', "        (void)channel; ui_sound(sound, x, y);"); sub("stubs.cpp", '    callback("startEarthquake", "d", strength);', "    ui_quake(strength);")
sub("stubs.cpp", "    return (void *)mapBase;", "    return (void *)map;")
sub("sprite.cpp", "        sprite = (SimSprite *)newPtr(sizeof (SimSprite));\n", "        static SimSprite pool[200];              // only explosions can be many at once\n        static int used;\n        if (used == 200) return NULL;\n        sprite = &pool[used++];\n")
sub("sprite.cpp", "    sprite->name = (char *)newPtr((int)strlen(name) + 1);\n    strcpy(sprite->name, name);\n", "    sprite->name = name;\n"); sub("sprite.cpp", "    if (sprite->name != NULL) {\n        freePtr(sprite->name);\n        sprite->name = NULL;\n    }\n", "    sprite->name = NULL;\n")
sub("micropolis.h", "    char *name; ///< Name of the sprite.", "    const char *name; ///< Name of the sprite.")
sub("tool.h", "#include <map>\n#include <list>\n", "")
rx("tool.h", r"/\*\* Set of modifications in the world accessible by position\. \*/.*?typedef std::list<FrontendMessage \*> FrontendMessages;\n", """/** A message to the front end: a sound (sound != NULL) or "tool used". */
struct FrontendMessage { const char *sound; int x, y; };
/** A changed cell. */
struct WorldModification { short x, y; MapValue value; };
enum { MAX_MODIFICATIONS = 200, MAX_FRONTEND = 4 };       // the airport, the largest building: 36 cells, 24 around it and their neighbours
""")
sub("tool.h", "    WorldModificationsMap modifications; ///< Collected world modifications.\n    FrontendMessages frontendMessages; ///< Collected messages to send.", "    int numModifications, numMessages;\n    WorldModification modifications[MAX_MODIFICATIONS]; ///< Collected world modifications.\n    FrontendMessage frontendMessages[MAX_FRONTEND]; ///< Collected messages to send.")
sub("tool.h", "    inline void addFrontendMessage(FrontendMessage *msg);", "    inline void addFrontendMessage(const FrontendMessage &msg);"); sub("tool.h", "inline void ToolEffects::addFrontendMessage(FrontendMessage *msg)\n{\n    this->frontendMessages.push_back(msg);", "inline void ToolEffects::addFrontendMessage(const FrontendMessage &msg)\n{\n    if (msg.sound && this->numMessages < MAX_FRONTEND) this->frontendMessages[this->numMessages++] = msg;")
sub("tool.h", "\nprivate:\n    Micropolis *sim;", "\npublic:\n    Micropolis *sim;"); sub("tool.h", "    ~ToolEffects();\n", ""); rx("tool.h", r"class FrontendMessage;\n", "")
rx("tool.cpp", r"ToolEffects::~ToolEffects\(\)\n\{.*?\n\}\n", "")
rx("tool.cpp", r"    this->modifications\.clear\(\);\n\n    /\* free all frontend messages \*/\n.*?\n    \}\n\}", "    this->numModifications = 0;\n    this->numMessages = 0;\n}")
rx("tool.cpp", r"    WorldModificationsMap::const_iterator modIter;\n    FrontendMessages::const_iterator msgIter;\n", "")
rx("tool.cpp", r"    for \(modIter = this.*?\n    \}\n", "    for (int i = 0; i < this->numModifications; i++) {\n        const WorldModification &m = this->modifications[i];\n        mpolis->map[m.x][m.y] = m.value;\n    }\n")
rx("tool.cpp", r"    for \(msgIter = this.*?\n    \}\n", "    for (int i = 0; i < this->numMessages; i++) mpolis->makeSound(\"city\", this->frontendMessages[i].sound, this->frontendMessages[i].x, this->frontendMessages[i].y);\n")
rx("tool.cpp", r"    WorldModificationsMap::const_iterator iter;\n.*?    return \(\*iter\)\.second;\n", "    for (int i = this->numModifications - 1; i >= 0; i--) {\n        const WorldModification &m = this->modifications[i];\n        if (m.x == pos.posX && m.y == pos.posY) return m.value;\n    }\n    return this->sim->map[pos.posX][pos.posY];\n")
sub("tool.cpp", "    this->modifications[pos] = mapVal;\n", """    for (int i = this->numModifications - 1; i >= 0; i--) {
        WorldModification &m = this->modifications[i];
        if (m.x == pos.posX && m.y == pos.posY) { m.value = mapVal; return; }
    }
    if (this->numModifications == MAX_MODIFICATIONS) __builtin_trap();
    WorldModification &m = this->modifications[this->numModifications++];
    m.x = (short)pos.posX; m.y = (short)pos.posY; m.value = mapVal;
""")
rx("tool.cpp", r"FrontendMessage \*(frontendMsg|didToolMsg);", r"FrontendMessage \1;", None)
rx("tool.cpp", r'new FrontendMessageMakeSound\(\s*"city", ("[^"]*"), dozeX, dozeY\);', r"FrontendMessage{\1, dozeX, dozeY};", 4)
rx("tool.cpp", r"new FrontendMessageDidTool\([^;]*\);", "FrontendMessage{NULL, x, y};", 11)
rx("tool.cpp", r'    callback\("showZoneStatus", [^;]*;\n', "    ui_status(tileCategory, s0, s1, s2, s3, s4, x, y);\n")
rx("tool.cpp", r"BuildingProperties::~BuildingProperties\(\)\n\{\n\}\n", ""); rx("tool.h", r"    ~BuildingProperties\(\);\n", "")
sub("evaluate.cpp", "short problemTable[PROBNUM]; // Score", "short problemTable[PROBNUM + 1] = { 0 }; // DEFECT: voteProblems() reads one entry past the end; Score")
inside("evaluate.cpp", "short Micropolis::getTrafficAverage()", [("    short x, y, count;\n", "    short count;\n"), ("""    for (x=0; x < WORLD_W; x += landValueMap.MAP_BLOCKSIZE) {
        for (y=0; y < WORLD_H; y += landValueMap.MAP_BLOCKSIZE) {
            if (landValueMap.worldGet(x, y) > 0) {
                trafficTotal += trafficDensityMap.worldGet(x, y);
                count++;
            }
        }
    }
""", """    for (int i = 0; i < MapByte2::MAP_W * MapByte2::MAP_H; i++) {     // SMOOTH: the same sum over the same cells
        if (landValueMap._mapData[i] > 0) {
            trafficTotal += trafficDensityMap._mapData[i];
            count++;
        }
    }
""")])
rx("zone.cpp", r'    printf\("UNEXPOECTED ZONE: %d !!!\\n", tile\);\n', "")

sub("simulate.cpp", "static const int TAX_FREQUENCY = 48;\n", """static const int TAX_FREQUENCY = 48;

// RESUMABLE. A tick of a large city is more work than one frame has. workLeft is the work of this frame, in units of about 100 operations of the WASM interpreter. A scan that uses it up
// returns false and keeps its place in static variables; the next call goes on at that place. Nothing else runs in between except the player's tools.
// dropWork() forgets every place: the city is thrown away in the middle of a scan.
#define RESUME static int at, mine; if (mine != workRound) { mine = workRound; at = 0; } switch (at) { case 0:
#define YIELD if (workLeft <= 0) { at = __LINE__; return false; case __LINE__:; }
#define FINISH } at = 0; return true
""")
T["simulate.cpp"] = T["simulate.cpp"].replace("static const int TAX_FREQUENCY", "static const int TAX_FREQUENCY", 1)
replace("simulate.cpp", "void Micropolis::simFrame()", """bool Micropolis::simFrame()
{

    if (simSpeed == 0) {
        return true;
    }

    if (!tickOpen) {                              // RESUMABLE: these lines run once a tick

    if (++speedCycle > 1023) {
        speedCycle = 0;
    }

    if (simSpeed == 1 && (speedCycle % 5) != 0) {
        return true;
    }

    if (simSpeed == 2 && (speedCycle % 3) != 0) {
        return true;
    }

    tickOpen = true;
    tickSpeed = simSpeed;
    }

    if (!simulate()) return false;
    tickOpen = false;
    return true;
}
""")
S = "void Micropolis::simulate()"
inside("simulate.cpp", S, [(S, "bool Micropolis::simulate()"), ("clamp((short)(simSpeed - 1), (short)0, (short)2)", "clamp((short)(tickSpeed - 1), (short)0, (short)2)"),
    ("            if (++simCycle > 1023) {", "            if (doInitialEval && !phaseOpen) { phaseOpen = true; workLeft = 0; return false; }      // the evaluation is one piece: it gets a frame of its own\n            phaseOpen = false;\n            if (++simCycle > 1023) {"),
    ("            if (cityTime % CENSUS_FREQUENCY_10 == 0) {", "            if (cityTime % TAX_FREQUENCY == 0 && !phaseOpen) { phaseOpen = true; workLeft = 0; return false; }\n            phaseOpen = false;\n            if (cityTime % CENSUS_FREQUENCY_10 == 0) {"),
    ("                collectTax();\n                cityEvaluation();\n", "                collectTax();\n                cityEvaluation();\n                workLeft = 0;\n"), ("                doInitialEval = false;\n                cityEvaluation();\n", "                doInitialEval = false;\n                cityEvaluation();\n                workLeft = 0;\n"),
    ("            mapScan((phaseCycle - 1) * WORLD_W / 8, phaseCycle * WORLD_W / 8);\n", "            if (!mapScan((phaseCycle - 1) * WORLD_W / 8, phaseCycle * WORLD_W / 8)) return false;\n"),
    ("            if (!(simCycle % 5)) {\n                decRateOfGrowthMap();\n            }\n\n            decTrafficMap();\n", "            if (!phaseOpen && !(simCycle % 5)) {\n                decRateOfGrowthMap();\n            }\n\n            phaseOpen = true;\n            if (!decTrafficMap()) return false;\n            phaseOpen = false;\n"),
    ("                doPowerScan();\n", "                if (!doPowerScan()) return false;\n"), ("                pollutionTerrainLandValueScan();\n", "                if (!pollutionTerrainLandValueScan()) return false;\n"),
    ("                crimeScan();\n", "                if (!crimeScan()) return false;\n"), ("                populationDensityScan();\n", "                if (!populationDensityScan()) return false;\n"), ("                fireAnalysis();\n", "                if (!fireAnalysis()) return false;\n"),
    ("    phaseCycle = (phaseCycle + 1) & 15;\n", "    phaseCycle = (phaseCycle + 1) & 15;\n    return true;\n")])
S = "void Micropolis::doSimInit()"
inside("simulate.cpp", S, [(S, "bool Micropolis::doSimInit()"), ("    phaseCycle = 0;\n", "    RESUME\n    phaseCycle = 0;\n"), ("    setValves();\n", "    workLeft = 0; YIELD\n    setValves();\n"), ("    mapScan(0, WORLD_W);\n    doPowerScan();\n", "    while (!mapScan(0, WORLD_W)) { workLeft = 0; YIELD }\n    while (!doPowerScan()) { workLeft = 0; YIELD }\n"),
    ("    pollutionTerrainLandValueScan();\n    crimeScan();\n    populationDensityScan();\n    fireAnalysis();\n", "    while (!pollutionTerrainLandValueScan()) { workLeft = 0; YIELD }\n    while (!crimeScan()) { workLeft = 0; YIELD }\n    while (!populationDensityScan()) { workLeft = 0; YIELD }\n    while (!fireAnalysis()) { workLeft = 0; YIELD }\n"),
    ("    doInitialEval = true;\n", "    doInitialEval = true;\n    initOpen = false;\n    FINISH;\n")])
S = "void Micropolis::mapScan(int x1, int x2)"
inside("simulate.cpp", S, [(S, "bool Micropolis::mapScan(int x1, int x2)"), ("    short x, y;\n\n    for (x = x1; x < x2; x++) {\n        for (y = 0; y < WORLD_H; y++) {\n", "    static short x, y;\n\n    RESUME\n    for (x = x1; x < x2; x++) {\n        workLeft -= 14;\n        for (y = 0; y < WORLD_H; y++) {\n            YIELD\n            {\n"),
    ("                map[x][y] = randomRubble();\n            }\n        }\n    }\n", "                map[x][y] = randomRubble();\n            }\n            }\n        }\n    }\n    FINISH;\n"),
    ("                doRoad(pos);\n", "                workLeft -= 1;\n                doRoad(pos);\n"), ("                doZone(pos);\n", "                workLeft -= 5;\n                doZone(pos);\n"), ("                doRail(pos);\n", "                workLeft -= 1;\n                doRail(pos);\n")])
S = "void Micropolis::decTrafficMap()"
inside("simulate.cpp", S, [(S, "bool Micropolis::decTrafficMap()"), ("    short x, y, z;\n", "    static short x;\n    short y, z;\n\n    RESUME\n"), ("    for (x = 0; x < WORLD_W; x += trafficDensityMap.MAP_BLOCKSIZE) {\n", "    for (x = 0; x < WORLD_W; x += trafficDensityMap.MAP_BLOCKSIZE) {\n        workLeft -= 8;\n        YIELD\n"),
    ("                trafficDensityMap.worldSet(x, y, z - 24);\n            }\n        }\n    }\n", "                trafficDensityMap.worldSet(x, y, z - 24);\n            }\n        }\n    }\n    FINISH;\n")])
rx("simulate.cpp", r"(void Micropolis::initSimMemory\(\).*?)    doPowerScan\(\);\n", r"\1    powerGridMap.clear();                         // doPowerScan() with an empty stack" + "\n")
i, j = func("traffic.cpp", "bool Micropolis::tryDrive(const Position &startPos, ZoneType destZone)")
T["traffic.cpp"] = T["traffic.cpp"][:i] + """/** DRIVE. What driving asks of a tile: bit 3 roadTest(), bit 0 to 2 the destinations of driveDone(), in the order of ZoneType. */
static unsigned char driveTile[1024];
static void driveInit(Micropolis *m)
{
    static const MapTile low[3] = {COMBASE, LHTHR, LHTHR}, high[3] = {NUCLEAR, PORT, COMBASE};     // targetLow, targetHigh of driveDone()
    for (int t = 0; t < 1024; t++) {
        driveTile[t] = m->roadTest(t) ? 8 : 0;
        for (int z = 0; z < 3; z++) if (t >= low[z] && t <= high[z]) driveTile[t] |= 1 << z;
    }
}

bool Micropolis::tryDrive(const Position &startPos, ZoneType destZone)
{
    // DRIVE. The same steps, stack and random numbers as the original's loop over tryGo(), move() and driveDone().
    static const short DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};                                // north, east, south, west: DIR2_NORTH and rotate90()
    if (!driveTile[ROADS]) driveInit(this);
    int x = startPos.posX, y = startPos.posY, last = -1, goal = 1 << destZone, n[4];
    workLeft -= 4;
#define AROUND { const MapValue *c = &map[x][y]; n[0] = y > 0 ? driveTile[c[-1] & LOMASK] : 0; n[1] = x < WORLD_W - 1 ? driveTile[c[WORLD_H] & LOMASK] : 0; \\
                 n[2] = y < WORLD_H - 1 ? driveTile[c[1] & LOMASK] : 0; n[3] = x > 0 ? driveTile[c[-WORLD_H] & LOMASK] : 0; }
    AROUND
    for (short dist = 0; dist < MAX_TRAFFIC_DISTANCE; dist++) {
        int ways = (n[0] >> 3) + (n[1] >> 3) + (n[2] >> 3) + (n[3] >> 3) - (last >= 0 ? n[last] >> 3 : 0);
        workLeft -= 1;
        if (ways) {
            int d = ways > 1 ? getRandom16() & 3 : 0;
            while (d == last || !(n[d] & 8)) d = (d + 1) & 3;
            x += DX[d]; y += DY[d];
            last = d ^ 2;                                             // rotate180()
            if (dist & 1) pushPos(Position(x, y));
            AROUND
            if ((n[0] | n[1] | n[2] | n[3]) & goal) return true;
        } else if (curMapStackPointer > 0) {                          // dead end; the position stays, as in the original
            curMapStackPointer--;
            dist += 3;
        } else {
            return false;
        }
    }
#undef AROUND
    return false;
}
""" + T["traffic.cpp"][j:]

# The power scan uses a table with a border, one byte per cell. 1 means that the cell conducts and has no power.
replace("power.cpp", "void Micropolis::doPowerScan()", """bool Micropolis::doPowerScan()
{
    // POWER. The same walk, the same order of the directions, the same stack and the same count of steps as the original, on one table: a cell is 1 while it conducts and has no power
    // (testForConductive() of the original). The table has an empty border, so a step off the map finds 0.
    enum { ROW = WORLD_H + 2 };
    static unsigned char open[(WORLD_W + 2) * ROW];
    static const short STEP[4] = { -1, ROW, 1, -ROW };        // north, east, south, west: DIR2_BEGIN and increment90
    static Quad maxPower, numPower;
    static int x, cell, conNum;

    RESUME
    powerGridMap.clear();
    maxPower = coalPowerPop * COAL_POWER_STRENGTH + nuclearPowerPop * NUCLEAR_POWER_STRENGTH;
    numPower = 0;
    for (x = 0; x < WORLD_W; x++) {
        for (int y = 0; y < WORLD_H; y++) open[(x + 1) * ROW + y + 1] = map[x][y] >> 14 & 1;      // CONDBIT
        workLeft -= 10;
        YIELD
    }
    while (powerStackPointer > 0) {
        {
            Position pos = pullPowerStack();
            cell = (pos.posX + 1) * ROW + pos.posY + 1;
        }
        do {
            numPower++;
            if (numPower > maxPower) {
                sendMessage(MESSAGE_NOT_ENOUGH_POWER);
                at = 0;
                return true;
            }
            workLeft -= 1;
            YIELD
            {
                int px = cell / ROW - 1, py = cell % ROW - 1, last = 0;
                powerGridMap.set(px, py, 1);
                open[cell] = 0;
                conNum = 0;
                for (int d = 0; d < 4 && conNum < 2; d++) if (open[cell + STEP[d]]) { conNum++; last = STEP[d]; }
                if (conNum > 1) pushPowerStack(Position(px, py));
                cell += last;
            }
        } while (conNum);
    }
    FINISH;
}
""")
rx("power.cpp", r"/\*\*\n \* Check at position \\a pos for a power-less.*?\n\}\n", ""); rx("micropolis.h", r"    bool testForConductive\([^;]*;\n", "")
sub("scan.cpp", "                            MapByte2 *destMap,\n                            bool ditherFlag)", "                            MapByte2 *destMap,\n                            bool ditherFlag, int from, int to)")
for n, a, b, k in ((1, "tempMap1", "tempMap2", 2), (2, "tempMap2", "tempMap1", 4)):
    sub("micropolis.h", "    void doSmooth%d();" % n, "    bool doSmooth%d();" % n)
    replace("scan.cpp", "void Micropolis::doSmooth%d()" % n, """bool Micropolis::doSmooth%d()
{
    static int x;
    RESUME
    for (x = 0; x < MapByte2::MAP_W; x += 10) {
        workLeft -= 125;
        YIELD
        smoothDitherMap(%s, &%s, false, x, x + 10);       // donDither is always 0 in the game
    }
    FINISH;
}
""" % (n, a, b))
rx("scan.cpp", r"    \} else \{\n        short x, y, z;\n\n        for \(x = 0; x < srcMap\.MAP_W; x\+\+\) \{.*?\n    \}\n\}\n", """    } else {
        // SMOOTH. One column of 50 cells at a time; outside the map counts as 0.
        const int H = MapByte2::MAP_H, W = MapByte2::MAP_W;
        static const Byte none[H] = { 0 };
        const Byte *c = srcMap._mapData + from * H;
        Byte *d = destMap->_mapData + from * H;
        for (int x = from; x < to; x++, c += H, d += H) {
            const Byte *l = x > 0 ? c - H : none, *r = x < W - 1 ? c + H : none;
            int up = 0, here = c[0];
            for (int y = 0; y < H; y++) {
                int down = y < H - 1 ? c[y + 1] : 0, z = (l[y] + r[y] + up + down + here) >> 2;
                d[y] = (Byte)(z > 255 ? 255 : z);
                up = here; here = down;
            }
        }
    }
}
""")
S = "void Micropolis::fireAnalysis()"
inside("scan.cpp", S, [(S, "bool Micropolis::fireAnalysis()"), ("    smoothStationMap(&fireStationMap);\n    smoothStationMap(&fireStationMap);\n    smoothStationMap(&fireStationMap);\n", "    RESUME\n    smoothStationMap(&fireStationMap);\n    smoothStationMap(&fireStationMap);\n    smoothStationMap(&fireStationMap);\n    workLeft -= 250;\n"), ("    newMapFlags[MAP_TYPE_DYNAMIC] = 1;\n", "    newMapFlags[MAP_TYPE_DYNAMIC] = 1;\n    FINISH;\n")])
S = "void Micropolis::populationDensityScan()"
inside("scan.cpp", S, [(S, "bool Micropolis::populationDensityScan()"), ("    tempMap1.clear();\n    Quad Xtot = 0;\n    Quad Ytot = 0;\n    Quad Ztot = 0;\n    for (int x = 0; x < WORLD_W; x++) {\n", "    static Quad Xtot, Ytot, Ztot;\n    static int x;\n\n    RESUME\n    tempMap1.clear();\n    Xtot = Ytot = Ztot = 0;\n    for (x = 0; x < WORLD_W; x++) {\n        workLeft -= 12;\n        YIELD\n"),
    ("    doSmooth1(); // tempMap1 -> tempMap2\n    doSmooth2(); // tempMap2 -> tempMap1\n    doSmooth1(); // tempMap1 -> tempMap2\n", "    while (!doSmooth1()) { workLeft = 0; YIELD } // tempMap1 -> tempMap2\n    while (!doSmooth2()) { workLeft = 0; YIELD } // tempMap2 -> tempMap1\n    while (!doSmooth1()) { workLeft = 0; YIELD } // tempMap1 -> tempMap2\n    workLeft -= 300; YIELD\n"),
    ("    Byte *srcMap = tempMap2.getBase();\n    Byte *destMap = populationDensityMap.getBase();\n    for (int i = 0; i < tempMap2.MAP_W * tempMap2.MAP_H; i++) {\n        destMap[i] = srcMap[i] * 2;\n    }\n", "    for (int i = 0; i < tempMap2.MAP_W * tempMap2.MAP_H; i++) {\n        populationDensityMap._mapData[i] = tempMap2._mapData[i] * 2;\n    }\n"), ("    newMapFlags[MAP_TYPE_DYNAMIC] = 1;\n", "    newMapFlags[MAP_TYPE_DYNAMIC] = 1;\n    FINISH;\n")])
S = "void Micropolis::crimeScan()"
inside("scan.cpp", S, [(S, "bool Micropolis::crimeScan()"), ("    smoothStationMap(&policeStationMap);\n    smoothStationMap(&policeStationMap);\n    smoothStationMap(&policeStationMap);\n\n    Quad totz = 0;\n    int numz = 0;\n    int cmax = 0;\n\n    for (int x = 0; x < WORLD_W; x += crimeRateMap.MAP_BLOCKSIZE) {\n",
    "    static Quad totz;\n    static int numz, cmax, x;\n\n    RESUME\n    smoothStationMap(&policeStationMap);\n    smoothStationMap(&policeStationMap);\n    smoothStationMap(&policeStationMap);\n    workLeft -= 250;\n\n    totz = 0;\n    numz = 0;\n    cmax = 0;\n\n    for (x = 0; x < WORLD_W; x += crimeRateMap.MAP_BLOCKSIZE) {\n        workLeft -= 20;\n        YIELD\n"), ("    newMapFlags[MAP_TYPE_DYNAMIC] = 1;\n", "    newMapFlags[MAP_TYPE_DYNAMIC] = 1;\n    FINISH;\n")])
S = "void Micropolis::pollutionTerrainLandValueScan()"
inside("scan.cpp", S, [(S, "bool Micropolis::pollutionTerrainLandValueScan()"), ("    Quad ptot, LVtot;\n    int x, y, z, dis;\n    int pollutionLevel, loc, worldX, worldY, Mx, My, pnum, LVnum, pmax;\n", "    static Quad ptot, LVtot;\n    static int x, pnum, LVnum, pmax;\n    int y, z, dis;\n    int pollutionLevel, loc, worldX, worldY, Mx, My;\n\n    RESUME\n"),
    ("    for (x = 0; x < landValueMap.MAP_W; x++) {\n", "    for (x = 0; x < landValueMap.MAP_W; x++) {\n        workLeft -= 45;\n        YIELD\n"), ("    doSmooth1(); // tempMap1 -> tempMap2\n    doSmooth2(); // tempMap2 -> tempMap1\n", "    while (!doSmooth1()) { workLeft = 0; YIELD } // tempMap1 -> tempMap2\n    while (!doSmooth2()) { workLeft = 0; YIELD } // tempMap2 -> tempMap1\n"),
    ("    for (x = 0; x < WORLD_W; x += pollutionDensityMap.MAP_BLOCKSIZE) {\n", "    for (x = 0; x < WORLD_W; x += pollutionDensityMap.MAP_BLOCKSIZE) {\n        workLeft -= 8;\n        YIELD\n"), ("    smoothTerrain();\n", "    workLeft -= 300; YIELD\n    smoothTerrain();\n"), ("    newMapFlags[MAP_TYPE_DYNAMIC] = 1;\n", "    newMapFlags[MAP_TYPE_DYNAMIC] = 1;\n    FINISH;\n")])

for f in ("tool.h", "text.h", "generate.h"): T[f] = "#pragma once\n" + T[f]
for f, t in T.items(): open(os.path.join(OUT, f), "w", encoding="utf-8").write(t)
open(os.path.join(OUT, "shim.h"), "w").write('''/* shim.h - what the simulation core needs in place of libc, and the calls it makes into the front end (src/main.cpp). Written by tools/port.py. */
#ifndef SHIM_H
#define SHIM_H
#undef NULL
#define NULL 0
#define assert(x) ((void)0)
extern "C" void *memset(void *, int, __SIZE_TYPE__);
extern "C" void *memcpy(void *, const void *, __SIZE_TYPE__);
static int workLeft = 0x7fffffff;        // the work left in this frame (RESUMABLE in simulate.cpp)
static bool initOpen, tickOpen, phaseOpen;
static int workRound;                    // see dropWork()
static void dropWork() { workRound++; initOpen = tickOpen = phaseOpen = false; }
static short tickSpeed;                  // the speed when the tick began
static int firstSeed = 1;
static void ui_message(int number, int x, int y, bool picture, bool important);
static void ui_sound(const char *name, int x, int y);
static void ui_quake(int strength);
static void ui_lose();
static void ui_budget();
static void ui_status(int category, int density, int value, int crime, int pollution, int growth, int x, int y);
#endif
''')
print("sim/: %d files" % (len(T) + 1))
