/* Keys "u/<name>" (user volume) and "s/<name>" (memory card). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "cart.h"
#include "run.h"
#include "cartdir.h"
#include "datacart.h"
#include "t9.h"
#include "upload.h"
#include "uvol.h"
#include "user_store.h"
#if T9_SD
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "esp_vfs_fat.h"
#endif

static const char *TAG __attribute__((unused)) = "user";
static t9_uvol *uv;
static SemaphoreHandle_t lock;                      /* Protects the volumes, the header buffer and the program table. */
static uint8_t *hdr_buf;
static char sd_base[24];

enum { MAX_PROGRAMS = 32, VOL_USER = 0, VOL_CARD = 1 };
static struct prog { char id[TC_CART_ID_MAX + 1]; char opens[TC_CART_OPENS_MAX + 1]; } *progs;
static int nprogs;

static void *bulk(size_t n) { void *p = heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); return p ? p : calloc(1, n); }
static int setup(void) {
    if (!lock) lock = xSemaphoreCreateMutex();
    if (!hdr_buf) hdr_buf = bulk(TC_STORE_LIST_HDR_MAX);
    if (!progs) progs = bulk(sizeof *progs * MAX_PROGRAMS);
    return lock && hdr_buf && progs ? 0 : -1;
}

int t9_user_mounted(void) { return uv != NULL; }

uint32_t t9_user_id(void) {
    if (!uv) return 0;
    xSemaphoreTake(lock, portMAX_DELAY);
    uint32_t c = tc_crc32_update(0, (const uint8_t *)&uv->n, sizeof uv->n);
    for (int i = 0; i < uv->n; i++) {
        const t9_uvol_file *f = &uv->f[i];
        const uint32_t w[3] = { f->sector, f->len, f->seq };
        c = tc_crc32_update(c, (const uint8_t *)w, sizeof w);
        c = tc_crc32_update(c, (const uint8_t *)f->name, (uint32_t)strlen(f->name));
    }
    xSemaphoreGive(lock);
    return c;
}

int t9_user_mount(void) {
    if (uv) return 0;
    const t9_flash *fl = t9_flash_partition("user");
    if (!fl) return -1;
    t9_uvol *v = setup() ? NULL : bulk(sizeof *v);
    if (!v) { ESP_LOGE(TAG, "no memory for the user volume: the user's files are not shown"); return -1; }
    if (t9_uvol_open(v, fl)) { ESP_LOGW(TAG, "the user volume cannot be read"); free(v); return -1; }
    uv = v;
    return 0;
}

void t9_user_add_volume(char prefix, const char *base) {
    (void)prefix;
    if (setup()) { ESP_LOGE(TAG, "no memory for the memory card's volume: its files are not shown"); return; }
    snprintf(sd_base, sizeof sd_base, "%s", base);
}

static int plain_name(const char *n) { return n[0] && n[0] != '.' && strlen(n) <= T9_UP_NAME_MAX && !strchr(n, '/') && !strchr(n, '\\'); }
static int vol_of(const char *key) {
    if (!key[0] || key[1] != '/' || !plain_name(key + 2)) return -1;
    if (key[0] == 'u') return uv ? VOL_USER : -1;
    if (key[0] == 's') return sd_base[0] ? VOL_CARD : -1;
    return -1;
}
typedef void (*file_fn)(void *ctx, int vol, const char *name, uint32_t size);
static void vol_each(int vol, file_fn fn, void *ctx) {        /* The caller holds the lock. */
    if (vol == VOL_USER) { for (int i = 0; uv && i < uv->n; i++) if (plain_name(uv->f[i].name)) fn(ctx, vol, uv->f[i].name, uv->f[i].len); return; }
#if T9_SD
    if (!sd_base[0]) return;
    DIR *d = opendir(sd_base);
    for (struct dirent *x; d && (x = readdir(d));) {
        char p[300]; struct stat st;
        if (plain_name(x->d_name) && snprintf(p, sizeof p, "%s/%s", sd_base, x->d_name) < (int)sizeof p && !stat(p, &st) && S_ISREG(st.st_mode)) fn(ctx, vol, x->d_name, (uint32_t)st.st_size);
    }
    if (d) closedir(d);
#endif
}
static int vol_size(int vol, const char *name, uint32_t *size) {
    if (vol == VOL_USER) { const int i = t9_uvol_find(uv, name); if (i < 0) return -1; *size = uv->f[i].len; return 0; }
#if T9_SD
    char p[300]; struct stat st;
    if (snprintf(p, sizeof p, "%s/%s", sd_base, name) >= (int)sizeof p || stat(p, &st) || !S_ISREG(st.st_mode)) return -1;
    *size = (uint32_t)st.st_size;
    return 0;
#else
    return -1;
#endif
}
static int32_t vol_read(int vol, const char *name, uint32_t off, void *buf, uint32_t n) {
    if (vol == VOL_USER) { const int i = t9_uvol_find(uv, name); return i < 0 ? -1 : t9_uvol_read(uv, &uv->f[i], off, buf, n); }
#if T9_SD
    char p[300];
    if (snprintf(p, sizeof p, "%s/%s", sd_base, name) >= (int)sizeof p) return -1;
    int fd = open(p, O_RDONLY);
    if (fd < 0) return -1;
    const int32_t r = pread(fd, buf, n, (off_t)off) == (ssize_t)n ? (int32_t)n : -1;
    close(fd);
    return r;
#else
    return -1;
#endif
}

static void add_program(const tc_cart_info *ci) {
    if (ci->type == TC_CART_DATA || !ci->opens.n || nprogs >= MAX_PROGRAMS || ci->opens.n > TC_CART_OPENS_MAX) return;
    for (int i = 0; i < nprogs; i++) if (!strcmp(progs[i].id, ci->id)) return;
    memcpy(progs[nprogs].opens, ci->opens.p, ci->opens.n);
    progs[nprogs].opens[ci->opens.n] = 0;
    memcpy(progs[nprogs].id, ci->id, strlen(ci->id) + 1);
    nprogs++;
}
static void builtin_program(void *ctx, const tc_cart_info *ci) { (void)ctx; add_program(ci); }

static uint32_t file_header(int vol, const char *name, uint32_t size) {
    uint8_t h[12];
    if (size < sizeof h || vol_read(vol, name, 0, h, sizeof h) != (int32_t)sizeof h || memcmp(h, "TCRT", 4)) return 0;
    const uint32_t hl = (uint32_t)h[10] | (uint32_t)h[11] << 8;
    return hl < T9_CART_MIN || hl > TC_STORE_LIST_HDR_MAX || hl > size || vol_read(vol, name, 0, hdr_buf, hl) != (int32_t)hl ? 0 : hl;
}

static void program_of(void *ctx, int vol, const char *name, uint32_t size) {
    (void)ctx;
    const uint32_t hl = file_header(vol, name, size);
    tc_cart_info ci;
    if (hl && !tc_cart_parse_header(hdr_buf, hl, &ci)) add_program(&ci);
}
static void load_programs(void) {                   /* The caller holds the lock. */
    nprogs = 0;
    t9_carts_programs(builtin_program, NULL);
    vol_each(VOL_USER, program_of, NULL);
    vol_each(VOL_CARD, program_of, NULL);
}

static int program_for(const char *ext, char *target) {       /* The caller holds the lock and has loaded the programs. */
    for (int i = 0; i < nprogs; i++) {
        const char *s = progs[i].opens;
        while (*s) {
            const char *e = s;
            while (*e && *e != ' ') e++;
            if ((size_t)(e - s) == strlen(ext) && !memcmp(s, ext, (size_t)(e - s))) { memcpy(target, progs[i].id, strlen(progs[i].id) + 1); return 0; }
            s = *e ? e + 1 : e;
        }
    }
    return -1;
}

int t9_user_program_for_ext(const char *ext, char *target) {
    if (setup()) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    load_programs();
    int r = program_for(ext, target);
    xSemaphoreGive(lock);
    return r;
}

/* ".image" (written by full.sh) lists the files that come with the image. They are reported as builtin 2. */
static char *image_names(void) {
    const int i = uv ? t9_uvol_find(uv, ".image") : -1;
    if (i < 0 || uv->f[i].len > 65536) return NULL;
    char *t = malloc(uv->f[i].len + 2);
    if (!t) return NULL;
    t[0] = '\n';
    if (t9_uvol_read(uv, &uv->f[i], 0, t + 1, uv->f[i].len) < 0) { free(t); return NULL; }
    t[uv->f[i].len + 1] = 0;
    return t;
}
static int from_image(const char *names, const char *name) {
    if (!names) return 0;
    const size_t n = strlen(name);
    for (const char *p = strstr(names, name); p; p = strstr(p + 1, name))
        if (p[-1] == '\n' && (p[n] == '\n' || p[n] == '\r' || !p[n])) return 2;
    return 0;
}

typedef struct { tc_store_item_fn item; char *names; } list_ctx;
static void list_one(void *ctx, int vol, const char *name, uint32_t size) {
    list_ctx *c = ctx;
    char key[TC_STORE_KEY_MAX + 1], ext[16], target[TC_CART_ID_MAX + 1];
    if (snprintf(key, sizeof key, "%c/%s", vol == VOL_USER ? 'u' : 's', name) >= (int)sizeof key) return;
    const int b = vol == VOL_USER ? from_image(c->names, name) : 0;
    uint32_t hl = file_header(vol, name, size);
    if (hl) { c->item(key, b, hdr_buf, hl, size); return; }
    if (t9_up_ext(name, ext) || program_for(ext, target)) return;
    uint8_t h[T9_DC_HDR_MAX];
    hl = (uint32_t)t9_datacart_header(h, name, target, size, tc_board_now()->file_max);
    c->item(key, b, h, hl, hl + size);
}
void t9_user_list(tc_store_item_fn item) {
    if (!lock) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    load_programs();
    list_ctx c = { item, image_names() };
    vol_each(VOL_USER, list_one, &c);
    vol_each(VOL_CARD, list_one, &c);
    free(c.names);
    xSemaphoreGive(lock);
}

typedef struct { void (*fn)(void *ctx, const char *key, uint32_t size, int kind, const char *program, const char *save_key); void *ctx; } each_ctx;
static void each_one(void *ctx, int vol, const char *name, uint32_t size) {
    each_ctx *c = ctx;
    char key[TC_STORE_KEY_MAX + 1], ext[16], target[TC_CART_ID_MAX + 1], save[T9_KEY_MAX + 1] = "";
    if (snprintf(key, sizeof key, "%c/%s", vol == VOL_USER ? 'u' : 's', name) >= (int)sizeof key) return;
    const uint32_t hl = file_header(vol, name, size);
    tc_cart_info ci;
    if (hl && !tc_cart_parse_header(hdr_buf, hl, &ci)) {
        char id[TC_SAVE_ID_MAX + 1];
        if (ci.type == TC_CART_DATA) tc_store_data_key(ci.target, ci.name, id); else snprintf(id, sizeof id, "%s", ci.id);
        snprintf(save, sizeof save, "p/%s", id);
        c->fn(c->ctx, key, size, ci.type == TC_CART_DATA ? T9_USER_DATA : T9_USER_CART, ci.type == TC_CART_DATA ? ci.target : ci.id, save);
    } else if (!t9_up_ext(name, ext) && !program_for(ext, target)) {
        char stem[T9_UP_NAME_MAX + 1], id[TC_SAVE_ID_MAX + 1];
        snprintf(stem, sizeof stem, "%s", name);
        char *dot = strrchr(stem, '.');
        if (dot) *dot = 0;
        tc_store_data_key(target, stem, id);
        snprintf(save, sizeof save, "p/%s", id);
        c->fn(c->ctx, key, size, T9_USER_DATA, target, save);
    } else c->fn(c->ctx, key, size, T9_USER_FILE, "", "");
}
void t9_user_each(void (*fn)(void *ctx, const char *key, uint32_t size, int kind, const char *program, const char *save_key), void *ctx) {
    if (!lock) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    load_programs();
    each_ctx c = { fn, ctx };
    vol_each(VOL_USER, each_one, &c);
    vol_each(VOL_CARD, each_one, &c);
    xSemaphoreGive(lock);
}

/* A cart file is served unchanged (hl = 0). Another file is served as a data cart (header h, then the file). -1: no program opens the file. */
static int wrapped(int vol, const char *name, uint32_t size, uint8_t *h, uint32_t *hl) {
    char ext[16], target[TC_CART_ID_MAX + 1];
    *hl = 0;
    if (file_header(vol, name, size)) return 0;
    load_programs();
    if (t9_up_ext(name, ext) || program_for(ext, target)) return -1;
    *hl = (uint32_t)t9_datacart_header(h, name, target, size, tc_board_now()->file_max);
    return 0;
}

int32_t t9_user_read(const char *key, uint8_t *buf, uint32_t cap) {
    const int vol = vol_of(key);
    uint32_t size, hl;
    uint8_t h[T9_DC_HDR_MAX];
    if (vol < 0) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    int32_t r = -1;
    if (!vol_size(vol, key + 2, &size) && !wrapped(vol, key + 2, size, h, &hl) && hl + size <= cap && vol_read(vol, key + 2, 0, buf + hl, size) == (int32_t)size) {
        if (hl) { memcpy(buf, h, hl); t9_datacart_crc_set(buf, t9_datacart_crc_add(t9_datacart_crc_start(buf, hl), buf + hl, size)); }
        r = (int32_t)(hl + size);
    }
    xSemaphoreGive(lock);
    return r;
}

/* A read that touches the header of a wrapped file reads the whole file once for the header CRC. The CRC of a ranged data cart is 0. */
int32_t t9_user_read_at(const char *key, uint32_t off, uint8_t *buf, uint32_t len) {
    const int vol = vol_of(key);
    uint32_t size, hl;
    uint8_t h[T9_DC_HDR_MAX];
    if (vol < 0) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    int32_t r = -1;
    if (vol_size(vol, key + 2, &size) || wrapped(vol, key + 2, size, h, &hl) || off > hl + size || len > hl + size - off) goto done;
    r = (int32_t)len;
    if (off < hl && !(h[6] & TC_CART_FLAG_RANGED)) {
        uint32_t crc = t9_datacart_crc_start(h, hl);
        uint8_t chunk[512];
        for (uint32_t o = 0; o < size; o += sizeof chunk) {
            const uint32_t k = size - o < sizeof chunk ? size - o : sizeof chunk;
            if (vol_read(vol, key + 2, o, chunk, k) != (int32_t)k) { r = -1; goto done; }
            crc = t9_datacart_crc_add(crc, chunk, k);
        }
        t9_datacart_crc_set(h, crc);
    }
    if (off < hl) {
        const uint32_t k = hl - off < len ? hl - off : len;
        memcpy(buf, h + off, k);
        buf += k; len -= k; off += k;
    }
    if (len && vol_read(vol, key + 2, off - hl, buf, len) != (int32_t)len) r = -1;
done:
    xSemaphoreGive(lock);
    return r;
}

int t9_user_delete(const char *key) {
    const int vol = vol_of(key);
    if (vol < 0) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    int r = -1;
    if (vol == VOL_USER) r = t9_uvol_delete(uv, key + 2);
#if T9_SD
    else { char p[300]; if (snprintf(p, sizeof p, "%s/%s", sd_base, key + 2) < (int)sizeof p) r = unlink(p) == 0 ? 0 : -1; }
#endif
    xSemaphoreGive(lock);
    return r;
}

int t9_user_info(uint64_t *total, uint64_t *free_bytes) {
    if (!uv) return -1;
    uint32_t t, f, largest;
    t9_uvol_space(uv, &t, &f, &largest);
    *total = t; *free_bytes = f;
    return 0;
}

static t9_uvol_writer put_w;
static int put_open;
int t9_user_put_begin(const char *name, uint32_t len, uint32_t *need) {
    if (!uv || put_open || !plain_name(name)) return -2;
    xSemaphoreTake(lock, portMAX_DELAY);
    const int r = t9_uvol_begin(uv, &put_w, name, len, need);
    xSemaphoreGive(lock);
    put_open = r == 0;
    return r;
}
int t9_user_put_write(const void *src, uint32_t n) { return put_open ? t9_uvol_write(&put_w, src, n) : -1; }
int32_t t9_user_put_read(uint32_t off, void *dst, uint32_t n) { return put_open ? t9_uvol_writer_read(&put_w, off, dst, n) : -1; }
int t9_user_put_end(int keep) {
    if (!put_open) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    int r = 0;
    if (!keep || (r = t9_uvol_commit(&put_w))) t9_uvol_abort(&put_w);
    xSemaphoreGive(lock);
    put_open = 0;
    return keep ? r : 0;
}
uint32_t t9_user_put_room(void) {
    if (!uv) return 0;
    uint32_t t, f, largest;
    t9_uvol_space(uv, &t, &f, &largest);
    return largest;
}

int t9_user_file_size(const char *key, uint32_t *size) {
    const int vol = vol_of(key);
    if (vol < 0) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    const int r = vol_size(vol, key + 2, size);
    xSemaphoreGive(lock);
    return r;
}
int32_t t9_user_file_read(const char *key, uint32_t off, void *buf, uint32_t n) {
    const int vol = vol_of(key);
    if (vol < 0) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    const int32_t r = vol_read(vol, key + 2, off, buf, n);
    xSemaphoreGive(lock);
    return r;
}
