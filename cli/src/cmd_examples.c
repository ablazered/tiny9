/* tiny9 examples: source code of finished games and of the examples, embedded by gen_examples.py. */
#include <stdlib.h>
#include <string.h>
#include "cli.h"

static int put_file(const Example *e, const char *dir) {
    char path[600];
    snprintf(path, sizeof path, "%s/%s/%s", dir, e->group, e->path);
    for (char *c = path + strlen(dir) + 1; *c; c++) if (*c == '/') { *c = 0; int bad = make_dir(path); *c = '/'; if (bad) { fprintf(stderr, "tiny9 examples: cannot create a folder for %s\n", path); return 2; } }
    uint8_t *text = malloc(e->len + 1);
    tc_inflate_res r;
    int bad = !text || tc_inflate(e->z, (uint32_t)e->zlen, text, (uint32_t)e->len, &r) || r.out_len != e->len || file_write(path, text, e->len);
    free(text);
    if (bad) { fprintf(stderr, "tiny9 examples: cannot write %s\n", path); return 2; }
    puts(path);
    return 0;
}
int cmd_examples(int argc, char **argv) {
    const char *want = NULL, *dir = ".";
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "--out") && i + 1 < argc) dir = argv[++i];
        else if (argv[i][0] != '-' && !want) want = argv[i];
        else { fprintf(stderr, "usage: tiny9 examples [NAME|all] [--out DIR]\n"); return 2; }
    }
    int found = 0;
    if (want && make_dir(dir)) { fprintf(stderr, "tiny9 examples: cannot create %s\n", dir); return 2; }
    for (const Example *e = examples_all; e->group; e++) {
        if (!want) { printf("%s/%s  %zu bytes\n", e->group, e->path, e->len); continue; }
        if (strcmp(want, "all") && strcmp(want, e->group)) continue;
        found = 1;
        if (put_file(e, dir)) return 2;
    }
    if (!want) { puts("\nWrite one of them into a folder: tiny9 examples NAME [--out DIR]"); return 0; }
    if (!found) { fprintf(stderr, "tiny9 examples: no example '%s' (`tiny9 examples` prints the list)\n", want); return 2; }
    return 0;
}
