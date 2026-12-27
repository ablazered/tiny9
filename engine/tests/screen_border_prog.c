#include "../include/tc_api.h"

TC_EXPORT("init") void init(void) { screen(300, 200, 7); }
TC_EXPORT("update") void update(void) {}
TC_EXPORT("draw") void draw(void) { cls(0); }
