/* Call stack_paint(), the tested function and stack_used() in this order and from the same function. */
#ifndef STACK_MARK_H
#define STACK_MARK_H
#include <stddef.h>

enum { STACK_MARK_BYTES = 32768 };
static volatile unsigned char *stack_mark_lo;
static void __attribute__((noinline)) stack_paint(void) {
    volatile unsigned char pad[STACK_MARK_BYTES];
    for (int i = 0; i < STACK_MARK_BYTES; i++) pad[i] = 0xA5;
    stack_mark_lo = pad;
}
static size_t stack_used(void) {
    size_t n = 0;
    while (n < STACK_MARK_BYTES && stack_mark_lo[n] == 0xA5) n++;
    return STACK_MARK_BYTES - n;
}
#endif
