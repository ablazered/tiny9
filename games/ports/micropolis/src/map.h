/* The map image is built a few columns per frame and cached. */
enum { L_CITY, L_POWER, L_TRAFFIC, L_POLLUTION, L_CRIME, L_VALUE, LAYERS };
static const char *const LAYER_NAME[LAYERS] = {"City", "Power", "Traffic", "Pollution", "Crime", "Land value"};
enum { MAP_BYTES = WORLD_W * 2 / 8, MAP_PX_H = WORLD_H * 2 };
static u8 mapbits[MAP_BYTES * MAP_PX_H]; static int map_x, map_filled; static u8 layer;
static u8 shade(int x, int y, int level) { static const u8 S[5][2] = {{0, 0}, {8, 0}, {9, 6}, {14, 11}, {15, 15}}; return S[level][(x + y) & 1]; }
static u8 map_cell(int x, int y, int v) {
    int t = v & LOMASK; u8 land = MAPCELL[t];
    if (layer == L_CITY) return land;
    if (layer == L_POWER) return v & ZONEBIT || v & CONDBIT ? (v & PWRBIT || (link_on && linked[x][y]) || is_plant(t) ? 15 : (x + y) & 1 ? 0 : 9) : t >= RIVER && t <= LASTRIVEDGE ? 8 : 0;
    const MapByte2 &m = layer == L_TRAFFIC ? sim.trafficDensityMap : layer == L_POLLUTION ? sim.pollutionDensityMap : layer == L_CRIME ? sim.crimeRateMap : sim.landValueMap;
    int d = m._mapData[(x >> 1) * MapByte2::MAP_H + (y >> 1)], l = d == 0 ? 0 : 1 + (d >> 6);
    if (layer == L_TRAFFIC && !(t >= ROADBASE && t <= LASTROAD)) l = 0; else if (layer == L_TRAFFIC && l == 0) l = 1;
    return l ? shade(x, y, l) : t >= RIVER && t <= LASTRIVEDGE ? (y & 1 ? 0 : 8) : 0;
}
static void map_begin() { map_x = 0; map_filled = 0; }
static void map_run(int groups) {                                       /* a group: 4 columns, one byte of every row */
    while (groups-- > 0) {
        u8 *p = mapbits + map_x / 4;
        for (int y = 0; y < WORLD_H; y++, p += 2 * MAP_BYTES) {
            int a = map_cell(map_x, y, sim.map[map_x][y]), b = map_cell(map_x + 1, y, sim.map[map_x + 1][y]), c = map_cell(map_x + 2, y, sim.map[map_x + 2][y]), d = map_cell(map_x + 3, y, sim.map[map_x + 3][y]);
            p[0] = (u8)((a >> 2) << 6 | (b >> 2) << 4 | (c >> 2) << 2 | d >> 2); p[MAP_BYTES] = (u8)((a & 3) << 6 | (b & 3) << 4 | (c & 3) << 2 | (d & 3));
        }
        map_x += 4; if (map_filled < WORLD_W) map_filled += 4; if (map_x == WORLD_W) map_x = 0;
    }
}
static void map_draw(int x, int y) { blit(mapbits, WORLD_W * 2, MAP_PX_H, x, y, 0); }
