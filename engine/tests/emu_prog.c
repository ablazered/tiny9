#include "../include/tc_api.h"

static int rec[5];

TC_EXPORT("init") void init(void) { rec[0] = set_fps(50); rec[2] = clock(); }
TC_EXPORT("update") void update(void) { rec[1]++; if (late() > rec[3]) rec[3] = late(); }
TC_EXPORT("draw") void draw(void) { if (late() > rec[4]) rec[4] = late(); save_put(0, rec, sizeof rec); }
