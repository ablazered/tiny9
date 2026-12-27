#include <stdio.h>
#include "t9.h"
#include "t9mem.h"

static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

int main(void) {
    const size_t heap = T9_BOARDS[0].heap;
    CHECK(t9mem_promise_ok(heap, heap));
    CHECK(t9mem_promise_ok(heap + 1, heap));
    CHECK(!t9mem_promise_ok(heap - 1, heap));
    CHECK(!t9mem_promise_ok(0, heap));
    CHECK(T9_PSRAM_RESERVE_KB == 2 * T9_BOARDS[0].save / 1024 + 8 + 120);
    if (!fails) printf("t9mem: ALL PASSED\n");
    return fails != 0;
}
