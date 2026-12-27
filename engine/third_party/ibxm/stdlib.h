/* shim: ibxm.c includes "stdlib.h"; core/audio_mod.inc routes calloc and free to its own heap with macros, so nothing is declared here
 * (the core also builds without a libc: wasm32-freestanding). */
