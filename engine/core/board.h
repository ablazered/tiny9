#ifndef TC_BOARD_H
#define TC_BOARD_H
#include <stdint.h>
#include "../../boards/generated/t9_board_type.h"

#define TC_KB(n) ((uint32_t)(n) * 1024u)
#define TC_MB(n) ((uint32_t)(n) * 1024u * 1024u)

#ifndef TC_BOARD_MAX_SCREEN
#include "../../boards/generated/t9_catalog.h"
#endif

/* For big static blocks: a host short of internal RAM defines this first to place them in external RAM. */
#ifndef TC_BIG_BSS
#define TC_BIG_BSS
#endif

/* Required on engine variables with a non-zero initial value that change at run time, or hibernation (hib.h) does not save them. */
#ifndef TC_STATE
#define TC_STATE
#endif

/* Overrides the board's launcher: TC_SHELL_LUA, TC_SHELL_C (for heaps too small for the Lua launcher) or -1 for the board's default. */
enum { TC_SHELL_LUA = 0, TC_SHELL_C = 1 };
void tc_shell_force(int kind);
int tc_shell_kind(void);

extern const tc_board *tc_board_cur;
static inline const tc_board *tc_board_now(void) { return tc_board_cur; }
static inline int tc_board_stride(void) { return (tc_board_now()->w + 7) / 8; }
static inline int tc_board_bytes(void) { return tc_board_stride() * tc_board_now()->h; }

static inline int tc_fit_scale(int pw, int ph, int w, int h) {
    if (w < 1 || h < 1 || w > pw || h > ph) return 0;
    int kx = pw / w, ky = ph / h;
    return kx < ky ? kx : ky;
}

/* Returns 0, or -1 and changes nothing if b does not fit the build or the host's block is unavailable. b is not copied and must outlive its use. */
int tc_board_set(const tc_board *b);
/* NULL if b fits this build, else a one-line reason (static storage). Call before tc_board_set for a user-supplied board. */
const char *tc_board_why_not(const tc_board *b);
#endif
