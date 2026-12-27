#ifndef T9_DEBUG_SHELL_H
#define T9_DEBUG_SHELL_H
#include <stdint.h>
void debug_shell_init(void);                              /* Prints BENCHREADY. Call from the engine task after the shell starts. */
void debug_shell_poll(void);                              /* Call from the engine loop, so that the tc_* calls of a command run on the engine task. */
void debug_shell_frame(int64_t start_us, int ran);
uint32_t debug_shell_buttons(uint32_t frame);
extern volatile int t9_dbg_hold;                          /* 1: the engine loop does not advance the game. `play N` advances it in exact frame steps. */
#endif
