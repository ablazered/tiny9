/* Board lookup by id or JSON: a variant object, alone or in {"variants": [...]}. FILE:ID selects a variant, otherwise the first one is used. */
#ifndef TINY9_BOARD_JSON_H
#define TINY9_BOARD_JSON_H
#include <stddef.h>
#include "tc.h"

#define BOARD_DEFAULT "esp32s3-ls027b7dh01-400x240"

/* Two slots are used in turn: a third call overwrites the first board. NULL on error, with the reason in err. JSON keys must not repeat. */
const tc_board *board_from_json(const char *text, size_t n, const char *id, char *err, size_t errn);
/* Copy of base at w x h with no panel bus (transfer takes no time). base must not be a loaded board. NULL if the copy does not fit this build. */
const tc_board *board_resized(const tc_board *base, int w, int h);
const tc_board *board_lookup(const char *id);
int board_is_loaded(const tc_board *b);
void board_list(void (*line)(const char *text, void *ctx), void *ctx);
#endif
