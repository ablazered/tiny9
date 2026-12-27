/* ibxm_tc.c - includes ibxm.c (its patches: third_party/README.md) as a system header, so the core's -Wall -Wextra -Werror does not apply to it, and without
 * the undefined-behavior sanitizer (core/audio.c): ibxm shifts negative numbers left, which every target defines as two's complement. */
#pragma GCC system_header
#pragma clang attribute push(__attribute__((no_sanitize("undefined"))), apply_to = function)
#include "ibxm.c"
#pragma clang attribute pop
