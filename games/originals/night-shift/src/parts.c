enum { ENGINE, TIRES, NITRO, WEIGHT, PARTS, HALF = 3, GRADES = 6 };        /* Grades up to HALF make a SPORT car. Later grades make a SUPERCAR and are sold after HALF rivals are beaten. */
/* Share of a part's gain at each grade, per car. In each row, the first 1 is the SPORT level and the second 1 is the SUPERCAR level. */
static const float SHARE[NTUNE][GRADES + 1] = {{0.02f, 0.40f, 0.72f, 1, 0.39f, 0.69f, 1}, {0.12f, 0.53f, 0.80f, 1, 0.35f, 0.70f, 1}, {0.03f, 0.35f, 0.67f, 1, 0.23f, 0.50f, 1}};
static float grade(int model, float lo, float hi, int g) { return g > HALF ? 1 + (hi - 1) * SHARE[model][g] : lo + (1 - lo) * SHARE[model][g]; }
static Tune tune_parts(int model, const u8 *p) {
#define PART_(lo, hi, i) grade(model, lo, hi, p[i])
#define UP(what, other) (LEVEL[SUPER].what / (other))
    Tune t = TUNE[model]; t.power *= PART_(0.76f, UP(power, 1.20f), ENGINE) * PART_(0.80f, 1.20f, WEIGHT); t.top *= PART_(0.88f, UP(top, 1), ENGINE); t.grip *= PART_(0.87f, UP(grip, 1.05f), TIRES) * PART_(0.95f, 1.05f, WEIGHT); t.aero *= PART_(0.5f, UP(aero, 1), TIRES);
    t.brake *= PART_(model == 1 ? 0.80f : 0.62f, UP(brake, 1.05f), TIRES) * PART_(0.95f, 1.05f, WEIGHT); t.boost *= PART_(0.30f, UP(boost, 1), NITRO); t.tank *= PART_(0.35f, 1, NITRO); return t;
}
static const char *const PART[PARTS] = {"ENGINE", "TIRES, BRAKES", "NITRO", "WEIGHT"};
static const short PRICE[PARTS][GRADES] = {{1200, 2000, 3000, 3200, 5800, 8400}, {1200, 2000, 3000, 3200, 5800, 8400}, {700, 1100, 1700, 1800, 3200, 4700}, {1000, 1700, 2500, 2700, 4900, 7100}}; static const u8 PRICE_OF[NTUNE] = {70, 85, 100};
enum { KIT_PRICE = 500, BODY_PRICE = 2000, NEON_PRICE = 600 };
enum { EVENTS = 6 }; static const char *const EVENT[EVENTS] = {"STREET", "CLUB", "PRO", "SPORT", "SUPER", "ELITE"}; static const short PAY_PLACE[EVENTS][4] = {{500, 300, 180, 120}, {800, 480, 290, 190}, {1200, 720, 430, 290}, {5600, 3700, 2350, 1550}, {5900, 3900, 2500, 1650}, {6200, 4100, 2600, 1750}}, PAY_MEDAL[4] = {0, 300, 180, 80}; enum { PAY_CLEAN = 5, PAY_LOST = 150, PAY_LOST2 = 1000 };        /* PAY_LOST and PAY_LOST2: pay for a lost challenge in the first and the second half. */
static const char *const LOCAL_NAME[3] = {"NIGHT NURSE", "BAKER", "CABBIE"};
static const Skill LOCAL[3] = {{.grip = 0.78f, .brake = 0.80f, .sway = 0.8f, .err = 0.2f, .start = 0.3f, .nerve = 0.4f, .late = 6}, {.grip = 0.81f, .brake = 0.83f, .sway = 0.6f, .err = 0.12f, .start = 0.4f, .nerve = 0.4f, .late = 5}, {.grip = 0.84f, .brake = 0.86f, .sway = 0.5f, .err = 0.08f, .start = 0.4f, .nerve = 0.4f, .late = 5, .nitro = 1}};
enum { W_BACKSTREETS, W_SKYLINE, W_RING, W_END }; static const u8 WAY_OPENS[4] = {W_BACKSTREETS, W_RING, W_SKYLINE, W_END};        /* The first way is open from the start. Each win opens the next way. */
typedef struct { const char *name, *about, *weak, *gift; Skill sk; short pay, lap[2]; u8 model, p[PARTS], kit, neon, way, back; } Rival; enum { RIVALS = 6 };       /* lap: the rival's best lap on each side, in 1/10 s. way, back: where the rival races and in which direction. */
static const Rival RIVAL[RIVALS] = {
    {"DUKE", "QUICK, BUT NOT CAREFUL", "BRAKES TOO LATE AT TIMES", "HIS NEON", {.grip = 0.83f, .brake = 0.87f, .sway = 0.8f, .err = 0.25f, .start = 0.5f, .nerve = 0.6f, .late = 5}, 600, {1029, 1028}, 0, {0, 0, 0, 0}, 0, 1, W_BACKSTREETS, 0},
    {"TESSA", "SLIDES THROUGH EVERY BEND", "SLOW OUT OF TIGHT ONES", "HER TIRES II", {.grip = 0.82f, .brake = 0.82f, .sway = 0.4f, .err = 0.05f, .start = 0.4f, .nerve = 0.3f, .late = 4, .nitro = 2, .slide = 1}, 1200, {538, 561}, 1, {1, 1, 1, 1}, 1, 0, W_RING, 0},
    {"BIG LEE", "KING OF STRAIGHTS", "WIDE AND LATE IN BENDS", "HIS BODY KIT", {.grip = 0.94f, .brake = 0.92f, .sway = 0.5f, .err = 0.07f, .start = 0.3f, .block = 0.7f, .nerve = 0.4f, .late = 4, .nitro = 1}, 6000, {932, 928}, 2, {2, 2, 2, 2}, 1, 1, W_END, 0},
    {"MINA", "LATE ON THE BRAKES", "BURNS HER NITRO EARLY", "HER NITRO V", {.grip = 0.86f, .brake = 0.93f, .sway = 0.4f, .err = 0.06f, .start = 0.5f, .nerve = 0.4f, .late = 4, .nitro = 0}, 4000, {638, 763}, 0, {4, 4, 4, 4}, 2, 0, W_SKYLINE, 0},
    {"FALK", "A STRONGER ENGINE", "WANDERS OVER THE ROAD", "HIS BODY", {.grip = 0.92f, .brake = 0.86f, .sway = 1.6f, .err = 0.05f, .start = 0.4f, .nerve = 0.5f, .late = 4, .nitro = 1}, 5000, {759, 766}, 1, {6, 5, 5, 5}, 2, 1, W_END, 0},
    {"VARGA", "NO WEAK PART IN HIS CAR", "KEEPS NITRO FOR THE END", "THE CITY", {.grip = 0.95f, .brake = 0.86f, .sway = 0.3f, .err = 0.03f, .start = 0.6f, .block = 0.5f, .nerve = 0.5f, .late = 4, .nitro = 1}, 9000, {425, 461}, 2, {6, 6, 6, 6}, 2, 1, W_RING, 0},
};
