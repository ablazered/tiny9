/* Generated data. Lengths are in 1/10 m. House x, z: front left corner. s, c: rightward direction, House in 1/10000, Prop in 1/1000. */
typedef struct { short x, z, s, c, w, d, h, front, base, u; } House;
typedef struct { short kind, x, z, s, c; } Prop;
typedef struct { short what, x, z, s, c, a, b, ways; } Thing;
enum { K_LAMP, K_CAR };
enum { G_BARR, G_LORRY, G_STOP, G_PHONE, G_WASH, G_TREE, G_LANTERN, G_STEAM, G_WIRE, G_SIGN, G_ORIENT, G_ARROWS, G_SKIP, G_OBELISK, G_FOUNT, G_PYLON, G_CRANE, G_SHIP, G_OPEN };
enum { MAX_HOUSE = 1100, MAX_PROP = 560, MAX_THING = 620, MAX_PIECE = 720, MAX_JUNC = 64 };
