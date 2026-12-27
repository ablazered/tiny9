/* ABI between the firmware's loader and a cart's machine code, a position-independent Xtensa shared object with no undefined symbols. */
#ifndef TC_AOT_CART_H
#define TC_AOT_CART_H
#include <stddef.h>
#include <stdint.h>
#include "../core/aot.h"
#include "api_host.h"

typedef struct tc_aot_host {
    uint32_t abi, api_count;                          /* A cart built for a longer API table than the host's does not run. */
    void *(*mem_alloc)(size_t bytes);                 /* Returns zeroed, byte-accessible memory. Used for the program's memory (at its initial size) and table. */
    void *(*mem_grow)(void *p, size_t old, size_t bytes);   /* The new bytes are zero and p can move. Returns NULL (p unchanged) if the board's budget or heap has no room, and memory.grow gives -1. */
    void (*mem_free)(void *p);
    void (*trap)(int code);                           /* Does not return: the host jumps out of the running call. Codes 1..11 are wasm2c trap codes, 99 means the time budget is exceeded. */
    tc_aot_api api;                                   /* Must be the last member: the table is longer in newer engine versions, so no member can follow it. */
} tc_aot_host;

typedef struct tc_aot_prog {
    uint32_t abi;
    int (*call)(int what);                            /* 0 init, 1 update (or the continuation of `run`), 2 draw, 3 sleep (0 when the program has no such export) */
    int (*cart_file)(int kind);                       /* NULL when the program has no such export */
    uint32_t (*cart_buffer)(uint32_t len);
    int (*cart_start)(uint32_t len);
    uint8_t *(*memory)(uint32_t *size);
    int32_t *fuel;                                    /* the host sets *fuel before every call */
} tc_aot_prog;
#define TC_AOT_FUEL 1000000                           /* loop iterations per call */
#endif
