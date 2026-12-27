/* tests/test_file.py builds and runs this test. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tinyk.h"

static int failures;
#define CHECK(c) do { if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static Report make(int interpreter, uint32_t over, uint32_t worst_us) {
    static char src[] = "function _draw() end";
    Report r;
    memset(&r, 0, sizeof r);
    r.src = src; r.len = sizeof src - 1; r.profile = "board"; r.log = ""; r.interpreter = interpreter;
    r.run.frames_run = 1600; r.run.timed_frames = 1600; r.run.over_budget = r.run.over_surely = over; r.run.us_max = worst_us; r.run.budget_us = 16000;
    r.run.ink_max = 100; r.run.distinct = 50; r.run.bbox[2] = 399; r.run.bbox[3] = 239; r.run.w = 400; r.run.h = 240; r.run.fps = 60;
    return r;
}
static int has(const Buf *b, const char *s) { return b->p && strstr((const char *)b->p, s) != NULL; }

static void dense_source(void) {
    enum { PAIRS = 300000 };
    static const char tail[] = " rect(0, 0, 399, 239, 7)\n";
    size_t n = 4 + 2 * PAIRS + sizeof tail - 1;
    char *s = malloc(n + 1);
    memcpy(s, "t={\n", 4);
    for (size_t i = 0; i < PAIRS; i++) memcpy(s + 4 + 2 * i, "1,", 2);
    memcpy(s + 4 + 2 * PAIRS, tail, sizeof tail);
    LayoutLits l;
    memset(&l, 0, sizeof l);
    layout_literals(s, n, "dense.lua", &l);
    CHECK(l.count == 1 && l.last_line == 2);
    free(s);
}

int main(void) {
    dense_source();
    int counts[2];
    struct { int interp; uint32_t over, worst; int note, problem; } cases[] = {
        { 1, 1600, 400000, 1, 0 },
        { 0, 1600, 400000, 0, 1 },
        { 1, 1600, 20000, 0, 1 },
        { 1, 700, 400000, 0, 1 },
        { 1, 10, 400000, 0, 0 },
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
        Report r = make(cases[i].interp, cases[i].over, cases[i].worst);
        Buf o = {0};
        report_issues(&r, &o, counts);
        CHECK(has(&o, "needs a faster execution path on this board") == cases[i].note);
        CHECK(has(&o, "too slow") == cases[i].problem);
        CHECK(has(&o, "RESULT: PASS") == !cases[i].problem);
        CHECK(counts[0] == cases[i].problem);
        buf_free(&o);
    }
    {
        for (int sure = 0; sure < 2; sure++) {
            Report r = make(1, 1600, 400000);
            r.run.estimated = 1; r.run.over_surely = sure ? 1600 : 0;
            Buf o = {0};
            report_issues(&r, &o, counts);
            CHECK(has(&o, "too slow") == sure && has(&o, "RESULT: PASS") == !sure && has(&o, "an estimate") == !sure);
            CHECK(!has(&o, "needs a faster execution path"));
            buf_free(&o);
        }
    }
    {
        Report r = make(0, 0, 1000);
        Buf o = {0};
        r.log = "[tiny9] _init stopped: prog:3: sheet 0 does not exist\n[tiny9]   line 3: target(0)\n";
        report_issues(&r, &o, counts);
        CHECK(has(&o, "_init stopped: prog:3: sheet 0 does not exist"));
        CHECK(has(&o, "RESULT: FAIL") && counts[0] == 1);
        buf_free(&o);
    }
    printf(failures ? "test_report: %d FAILED\n" : "test_report: all passed\n", failures);
    return failures != 0;
}
int syntax_error(const char *src, size_t n, char *out, size_t cap) { (void)src; (void)n; if (cap) out[0] = 0; return 0; }
