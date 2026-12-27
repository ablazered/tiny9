/* aot_api.c - the engine API as one table of C functions for the machine code of a cart (engine/aot/tc_aot.h): the n_* functions generated from tools/api.def, the same implementation the page's native path uses (web/wasm_native.c). */
#include <stdlib.h>
#include <string.h>
#include "tc.h"
#include "run.h"
#include "p8_c.h"
#include "fx.h"
#include "cart.h"
#define NATIVE_EXPORT(n)
#include "api_native.inc"
#include "tc_aot.h"
const tc_aot_api t9_aot_api = TC_AOT_API_FILL;
