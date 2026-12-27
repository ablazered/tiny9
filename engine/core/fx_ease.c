/* The easing functions of easings.net, with the formulas of that page. Only exact C math library functions are used, so a curve has the same bits on every target. */
#include <math.h>
#include <string.h>
#include "algo.h"
#include "fx.h"

enum { F_LINEAR, F_SINE, F_QUAD, F_CUBIC, F_QUART, F_QUINT, F_EXPO, F_CIRC, F_BACK, F_ELASTIC, F_BOUNCE, FAMILIES };
enum { D_IN, D_OUT, D_INOUT };
static const char *const FAMILY[] = { "linear", "sine", "quad", "cubic", "quart", "quint", "expo", "circ", "back", "elastic", "bounce" };

static float p2(float x) { return x * x; }
static float p3(float x) { return x * x * x; }
static float p4(float x) { return p2(x * x); }
static float p5(float x) { return p4(x) * x; }
static float sine(float turns) { return -tc_turn_sin(turns); }          /* tc_turn_sin returns an inverted sine. */

/* x must be in the range -126 to 127. A whole x gives the exact power of two. */
static float exp2_(float x) {
    const float n = rintf(x), f = x - n;
    union { uint32_t u; float f; } p = { (uint32_t)((int)n + 127) << 23 };
    return p.f * (1.0f + f * (0.693147181f + f * (0.240226507f + f * (0.0555041087f + f * (0.00961812911f + f * (0.00133335581f + f * 0.000154035304f))))));
}

static float out_bounce(float x) {
    const float n1 = 7.5625f, d1 = 2.75f;
    if (x < 1 / d1) return n1 * x * x;
    if (x < 2 / d1) { x -= 1.5f / d1; return n1 * x * x + 0.75f; }
    if (x < 2.5f / d1) { x -= 2.25f / d1; return n1 * x * x + 0.9375f; }
    x -= 2.625f / d1;
    return n1 * x * x + 0.984375f;
}

/* The "in" curves are the easings.net easeIn formulas, and out and in-out derive from them as that page writes them for every family but back, elastic and bounce, which have their own. */
static float in_curve(int f, float x) {
    const float c1 = 1.70158f, c3 = c1 + 1;
    switch (f) {
    case F_SINE: return 1 - tc_turn_cos(x / 4);
    case F_QUAD: return x * x;
    case F_CUBIC: return x * x * x;
    case F_QUART: return x * x * x * x;
    case F_QUINT: return x * x * x * x * x;
    case F_EXPO: return x == 0 ? 0 : exp2_(10 * x - 10);
    case F_CIRC: return 1 - sqrtf(1 - x * x);
    case F_BACK: return c3 * x * x * x - c1 * x * x;
    case F_ELASTIC: return x == 0 ? 0 : x == 1 ? 1 : -exp2_(10 * x - 10) * sine((x * 10 - 10.75f) / 3);
    case F_BOUNCE: return 1 - out_bounce(1 - x);
    default: return x;
    }
}

static float in_out(int f, float x) {
    const float c2 = 1.70158f * 1.525f;
    switch (f) {
    case F_SINE: return (1 - tc_turn_cos(x / 2)) / 2;
    case F_QUAD: return x < 0.5f ? 2 * x * x : 1 - p2(-2 * x + 2) / 2;
    case F_CUBIC: return x < 0.5f ? 4 * x * x * x : 1 - p3(-2 * x + 2) / 2;
    case F_QUART: return x < 0.5f ? 8 * x * x * x * x : 1 - p4(-2 * x + 2) / 2;
    case F_QUINT: return x < 0.5f ? 16 * x * x * x * x * x : 1 - p5(-2 * x + 2) / 2;
    case F_EXPO: return x == 0 ? 0 : x == 1 ? 1 : x < 0.5f ? exp2_(20 * x - 10) / 2 : (2 - exp2_(-20 * x + 10)) / 2;
    case F_CIRC: return x < 0.5f ? (1 - sqrtf(1 - p2(2 * x))) / 2 : (sqrtf(1 - p2(-2 * x + 2)) + 1) / 2;
    case F_BACK: return x < 0.5f ? p2(2 * x) * ((c2 + 1) * 2 * x - c2) / 2 : (p2(2 * x - 2) * ((c2 + 1) * (x * 2 - 2) + c2) + 2) / 2;
    case F_ELASTIC:
        return x == 0 ? 0 : x == 1 ? 1 : x < 0.5f ? -(exp2_(20 * x - 10) * sine((20 * x - 11.125f) / 4.5f)) / 2
                                                    : exp2_(-20 * x + 10) * sine((20 * x - 11.125f) / 4.5f) / 2 + 1;
    case F_BOUNCE: return x < 0.5f ? (1 - out_bounce(1 - 2 * x)) / 2 : (1 + out_bounce(2 * x - 1)) / 2;
    default: return x;
    }
}

static float out_curve(int f, float x) {
    switch (f) {
    case F_SINE: return sine(x / 4);
    case F_QUAD: return 1 - (1 - x) * (1 - x);
    case F_CUBIC: return 1 - p3(1 - x);
    case F_QUART: return 1 - p4(1 - x);
    case F_QUINT: return 1 - p5(1 - x);
    case F_EXPO: return x == 1 ? 1 : 1 - exp2_(-10 * x);
    case F_CIRC: return sqrtf(1 - p2(x - 1));
    case F_BACK: return 1 + (1.70158f + 1) * p3(x - 1) + 1.70158f * p2(x - 1);
    case F_ELASTIC: return x == 0 ? 0 : x == 1 ? 1 : exp2_(-10 * x) * sine((x * 10 - 0.75f) / 3) + 1;
    case F_BOUNCE: return out_bounce(x);
    default: return x;
    }
}

float tc_ease_at(int id, float t) {
    if (id <= 0) return t < 0 ? 0 : t > 1 ? 1 : t;
    int f = (id - 1) / 3 + 1, d = (id - 1) % 3;
    if (t <= 0) return 0;
    if (t >= 1) return 1;
    return d == D_IN ? in_curve(f, t) : d == D_OUT ? out_curve(f, t) : in_out(f, t);
}

int tc_ease_id(const char *name) {
    char s[40];
    int n = 0;
    for (; name && *name && n < 39; name++) {
        char c = *name;
        if (c == '_' || c == '-' || c == ' ' || c == '.') continue;
        s[n++] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    }
    s[n] = 0;
    const char *p = s;
    if (!strncmp(p, "ease", 4) && p[4]) p += 4;
    if (!strcmp(p, "linear") || !strcmp(p, "none") || !strcmp(p, "lerp")) return 0;
    int d = -1;
    static const char *const DIR[] = { "inout", "in", "out" };   /* Longest first, because "in" is a prefix of "inout". */
    static const int DIRID[] = { D_INOUT, D_IN, D_OUT };
    for (int i = 0; i < 3; i++) {
        size_t k = strlen(DIR[i]);
        if (!strncmp(p, DIR[i], k)) { d = DIRID[i]; p += k; break; }
    }
    int len = (int)strlen(p);
    if (d < 0)
        for (int i = 0; i < 3 && d < 0; i++) {
            size_t k = strlen(DIR[i]);
            if ((size_t)len > k && !strcmp(p + len - k, DIR[i])) { d = DIRID[i]; len -= (int)k; }
        }
    if (d < 0) d = D_INOUT;
    for (int f = 1; f < FAMILIES; f++)
        if ((int)strlen(FAMILY[f]) == len && !strncmp(p, FAMILY[f], (size_t)len)) return (f - 1) * 3 + d + 1;
    return -1;
}
