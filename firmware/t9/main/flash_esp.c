/* Read with esp_partition_read, not mmap: a mapping makes each erase or write stall the engine. Erase and write only from the saves task. */
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "esp_partition.h"
#include "t9.h"

typedef struct region { const esp_partition_t *p; t9_flash fl; struct region *next; } region;
static region *regions;

static int rd(void *c, uint32_t off, void *d, size_t n) {
    const region *r = c;
    return esp_partition_read(r->p, off, d, n) == ESP_OK ? 0 : -1;
}
static int er(void *c, uint32_t off, size_t n) { return esp_partition_erase_range(((region *)c)->p, off, n) == ESP_OK ? 0 : -1; }
static int wr(void *c, uint32_t off, const void *s, size_t n) { return esp_partition_write(((region *)c)->p, off, s, n) == ESP_OK ? 0 : -1; }

const t9_flash *t9_flash_partition(const char *name) {
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, name);
    if (!p) return NULL;
    for (region *r = regions; r; r = r->next) if (r->p == p) return &r->fl;
    region *r = malloc(sizeof *r);
    if (!r) { ESP_LOGE("flash", "no memory to open partition '%s'", name); return NULL; }
    *r = (region){ p, { rd, er, wr, r, p->size, p->erase_size }, regions };
    regions = r;
    return &r->fl;
}
