/* Test input script (`tiny9 run --input` format), read into held[frame]: bit i = button i of the engine's btn() (LEFT 0 .. SELECT 9). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static unsigned *script_read(const char *path, int frames)
{
    static const char *const NAMES[] = { "left", "right", "up", "down", "a", "b", "x", "y", "start", "select" };
    unsigned *held = calloc((size_t)frames + 1, sizeof *held);
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "script: cannot open %s\n", path); exit(2); }
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char *c = strchr(line, '#'); if (c) *c = 0;
        for (char *e = strtok(line, ";\n"); e; e = strtok(NULL, ";\n")) {
            int a, b; char *p = e;
            while (*p == ' ' || *p == '\t') p++;
            if (!*p) continue;
            a = (int)strtol(p, &p, 10); b = a;
            if (*p == '-') { p++; b = (*p >= '0' && *p <= '9') ? (int)strtol(p, &p, 10) : frames; }
            unsigned m = 0;
            for (char *t = p; *t;) {
                while (*t == ' ' || *t == '+' || *t == ',') t++;
                if (!*t) break;
                size_t n = strcspn(t, " +,\t\r");
                int k = -1;
                for (int i = 0; i < 10; i++) if (strlen(NAMES[i]) == n && !strncasecmp(t, NAMES[i], n)) k = i;
                if (k < 0 && !(n == 4 && !strncasecmp(t, "none", 4))) { fprintf(stderr, "script: no button %.*s\n", (int)n, t); exit(2); }
                if (k >= 0) m |= 1u << k;
                t += n;
            }
            for (int i = a; i <= b && i <= frames; i++) if (i >= 0) held[i] |= m;
        }
    }
    fclose(f);
    return held;
}
