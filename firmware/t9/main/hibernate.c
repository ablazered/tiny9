/* Hibernation saves engine statics, heap and arena to the "hib" partition. A wake launches the same cart and copies the snapshot over it. The partition end holds the save image read at launch. */
#include <stdio.h>
#include <string.h>
#include "driver/rtc_io.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hib.h"
#include "user_store.h"
#include "run.h"
#include "arena.h"
#include "fx.h"
#include "store.h"
#include "cart.h"
#include "t9.h"
#include "t9mem.h"

extern uint8_t _t9_s_start[], _t9_s_end[];       /* Bounds of the engine .data and .bss. The linker fragment is made in main/CMakeLists.txt. */
extern uint64_t t9_entropy_last;
void t9_entropy_replay(int on, uint64_t v);
uint32_t t9_carts_id(void);
void __real_tc_host_save_load(uint8_t *buf, int len);

uint32_t t9_clock_offset_ms;
enum { SECTOR = 4096, SAVE_MAX = 65536 };
typedef struct { char key[TC_STORE_KEY_MAX + 1]; uint64_t entropy; uint32_t now_ms, save_len, save_crc; } meta;
_Static_assert(sizeof(meta) <= TC_HIB_USER_MAX, "meta");

static const t9_flash *fl;
static void (*show)(const uint8_t *picture);
static uint8_t *launch_save;
static uint32_t launch_save_len;
static int replaying;
static uint64_t launch_entropy64;

static uint32_t save_off(void) { return fl->size - SECTOR - SAVE_MAX; }

static struct { int64_t look, erase, program, bar, first_er; unsigned erased; } spent;
static uint8_t *buf;
static int er(void *c, uint32_t off, uint32_t n) {
    (void)c;
    for (uint32_t s = off; s < off + n; s += SECTOR) {
        if (s + SECTOR > fl->size) return -1;
        const int64_t t0 = esp_timer_get_time();
        if (fl->read(fl->ctx, s, buf, SECTOR)) return -1;
        int blank = 1;
        for (uint32_t i = 0; i < SECTOR && blank; i += 4) blank = *(uint32_t *)(buf + i) == 0xFFFFFFFFu;
        const int64_t t1 = esp_timer_get_time();
        spent.look += t1 - t0;
        if (blank) continue;
        if (fl->erase(fl->ctx, s, SECTOR)) return -1;
        spent.erase += esp_timer_get_time() - t1;
        spent.erased++;
    }
    return 0;
}
static int rd(void *c, uint32_t off, void *d, uint32_t n) { (void)c; return fl->read(fl->ctx, off, d, n); }
static int wr(void *c, uint32_t off, const void *s, uint32_t n) { (void)c; const int64_t t0 = esp_timer_get_time(); const int e = fl->write(fl->ctx, off, s, n); spent.program += esp_timer_get_time() - t0; return e; }
static int snap_er(void *c, uint32_t off, uint32_t n) { if (!spent.first_er) spent.first_er = esp_timer_get_time(); return off + n > save_off() ? -1 : er(c, off, n); }
static int snap_wr(void *c, uint32_t off, const void *s, uint32_t n) { return off + n > save_off() ? -1 : wr(c, off, s, n); }
static uint8_t *bar_fb;
static uint32_t bar_last_pct = 101;
static void progress(void *c, uint32_t done, uint32_t total) {
    (void)c;
    uint32_t pct = total ? done * 100 / total : 100;
    if (pct == bar_last_pct) return;
    bar_last_pct = pct;
    printf("HIB progress %u%% (%u of %u bytes)\n", (unsigned)pct, (unsigned)done, (unsigned)total);
    if (!show || !bar_fb) return;
    const int64_t t0 = esp_timer_get_time();
    const int w = tc_phys_w(), h = tc_phys_h(), stride = tc_phys_stride(), bw = w - 20 < 100 ? w - 20 : 100, bx = (w - bw) / 2, by = h - 14 < 0 ? 0 : h - 14, fill = (int)(pct * (uint32_t)(bw - 4) / 100);
    for (int y = 0; y < 8 && by + y < h; y++)
        for (int x = 0; x < bw; x++) {
            const int ink = x < 1 || y < 1 || x >= bw - 1 || y >= 7 || (x >= 2 && x < 2 + fill && y >= 2 && y < 6);
            uint8_t *b = &bar_fb[(by + y) * stride + ((bx + x) >> 3)], bit = (uint8_t)(0x80 >> ((bx + x) & 7));
            *b = (ink ^ tc_output_inverted()) ? (uint8_t)(*b | bit) : (uint8_t)(*b & ~bit);
        }
    show(bar_fb);
    spent.bar += esp_timer_get_time() - t0;
}
static tc_hib_io io = { rd, snap_er, snap_wr, progress, NULL, 0 };

static int regions(tc_hib_region *r) {
    size_t hl;
    uint8_t *hb = t9mem_heap(&hl);
    r[0] = (tc_hib_region){ _t9_s_start, (uint32_t)(_t9_s_end - _t9_s_start), TC_HIB_WHOLE };
    r[1] = (tc_hib_region){ hb, (uint32_t)hl, TC_HIB_WHOLE };
    return 2 + tc_arena_state_regions(r + 2);
}

static void make_key(uint8_t key[TC_HIB_KEY]) {
    const esp_app_desc_t *d = esp_app_get_description();
    uint32_t id = tc_crc32_update(0, d->app_elf_sha256, sizeof d->app_elf_sha256), carts = t9_carts_id() ^ t9_user_id();
    uint32_t lim[5] = { (uint32_t)tc_board_now()->heap, (uint32_t)tc_board_now()->pool, (uint32_t)tc_board_now()->file_max, (uint32_t)tc_board_now()->body_max, (uint32_t)tc_board_now()->save };
    uint32_t lc = tc_crc32_update(0, (const uint8_t *)lim, sizeof lim);
    memcpy(key, &id, 4); memcpy(key + 4, &carts, 4); memcpy(key + 8, &lc, 4);
    memcpy(key + 12, d->app_elf_sha256 + 4, 4);
}

void __wrap_tc_host_save_load(uint8_t *buf, int len) {
    if (replaying) {
        memset(buf, 0, (size_t)len);
        memcpy(buf, launch_save, launch_save_len < (uint32_t)len ? launch_save_len : (uint32_t)len);
    } else __real_tc_host_save_load(buf, len);
    uint32_t n = (uint32_t)len;
    while (n && buf[n - 1] == 0) n--;
    if (launch_save && n <= SAVE_MAX) { memcpy(launch_save, buf, n); launch_save_len = n; }
}

int tc_host_can_hibernate(void) { return fl != NULL; }

void tc_host_launched(void) {
    if (fl) launch_entropy64 = t9_entropy_last;
}

int t9_hibernates(void) { return fl != NULL; }

int t9_hibernate_init(void (*present)(const uint8_t *picture)) {
    show = present;
    fl = t9_flash_partition("hib");
    if (!fl) { printf("HIB no 'hib' partition: this image does not hibernate\n"); return -1; }
    /* launch_save must be the first block of the engine area, allocated before the engine runs. Its address is the same in every boot. */
    launch_save = t9_malloc(SAVE_MAX);
    buf = heap_caps_malloc(SECTOR, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!launch_save || !buf) { fl = NULL; ESP_LOGE("hib", "no memory for the hibernation buffers: this boot does not hibernate"); return -1; }
    io.limit = save_off();
    printf("HIB on: partition of %u KB\n", (unsigned)(fl->size / 1024));
    return 0;
}

static void save_meta_blob(void) {
    uint8_t head[12];
    uint32_t crc = tc_crc32_update(0, launch_save, launch_save_len), n = launch_save_len;
    memcpy(head, "T9SV", 4); memcpy(head + 4, &n, 4); memcpy(head + 8, &crc, 4);
    er(NULL, save_off(), (12 + n + SECTOR - 1) / SECTOR * SECTOR);
    wr(NULL, save_off(), head, 12);
    if (n) wr(NULL, save_off() + 16, launch_save, n);
}

static int load_launch_save(uint32_t crc_want, uint32_t len_want) {
    uint8_t head[12];
    uint32_t n, crc;
    if (rd(NULL, save_off(), head, 12) || memcmp(head, "T9SV", 4)) return -1;
    memcpy(&n, head + 4, 4); memcpy(&crc, head + 8, 4);
    if (n > SAVE_MAX || n != len_want || crc != crc_want) return -1;
    if (n && rd(NULL, save_off() + 16, launch_save, n)) return -1;
    launch_save_len = n;
    return tc_crc32_update(0, launch_save, n) == crc ? 0 : -1;
}

static void state_line(const char *tag) {
    printf("%s frame=%u picture_crc=%08x music_pos=%d music_playing=%d program=%s heap_used=%u\n", tag, (unsigned)tc_frame(),
           (unsigned)tc_crc32_update(0, tc_screen(), (uint32_t)tc_phys_bytes()), tc_music_pos(), tc_music_playing(), tc_program_id() ? tc_program_id() : "-", (unsigned)tc_lua_heap_used());
}

void t9_hib_memcrc(void) {
    tc_hib_region r[TC_HIB_REGIONS_MAX];
    int n = regions(r);
    printf("MEMCRC");
    for (int i = 0; i < n; i++) printf(" r%d=%08x/%u", i, (unsigned)tc_crc32_update(0, r[i].base, r[i].len), (unsigned)r[i].len);
    const tc_blocks *b = tc_arena_blocks();
    printf(" pool=%08x file=%08x scratch=%08x data=%08x\n", (unsigned)tc_crc32_update(0, b->pool, tc_board_now()->pool), (unsigned)tc_crc32_update(0, b->file, tc_board_now()->file_max),
           (unsigned)tc_crc32_update(0, b->scratch, tc_board_now()->body_max), (unsigned)tc_crc32_update(0, b->data, tc_board_now()->body_max));
}

void t9_hib_blkcrc(int which, unsigned blk, unsigned from, unsigned count) {
    tc_hib_region r[TC_HIB_REGIONS_MAX];
    int n = regions(r);
    const tc_blocks *b = tc_arena_blocks();
    const tc_board *bd = tc_board_now();
    uint8_t *base; uint32_t len;
    if (which < n) { base = r[which].base; len = r[which].len; }
    else if (which == n) { base = b->file; len = (uint32_t)bd->file_max; }
    else { base = b->data; len = (uint32_t)bd->body_max; }
    printf("BLKCRC r%d base=%p len=%u blk=%u\n", which, (void *)base, (unsigned)len, blk);
    for (uint32_t o = from; o < len && (!count || o < from + count); o += blk) {
        const uint32_t k = len - o < blk ? len - o : blk;
        printf("%x:%08x\n", (unsigned)(o / blk), (unsigned)tc_crc32_update(0, base + o, k));
    }
}

void t9_hibernate(void) {
    const int shell = !strcmp(tc_program_id() ? tc_program_id() : "", "launcher");
    if (!fl || (!shell && !tc_launched_key()[0])) { printf("HIB not possible here (no partition, or no cart launched by key)\n"); return; }
    int64_t t0 = esp_timer_get_time();
    memset(&spent, 0, sizeof spent);
    tc_save_flush();
    while (!t9_saves_idle()) vTaskDelay(1);
    state_line("HIB state");
    meta m;
    memset(&m, 0, sizeof m);
    snprintf(m.key, sizeof m.key, "%s", shell ? "" : tc_launched_key());
    m.entropy = launch_entropy64;
    m.now_ms = t9_last_now;
    m.save_len = launch_save_len;
    m.save_crc = tc_crc32_update(0, launch_save, launch_save_len);
    tc_hib_region r[TC_HIB_REGIONS_MAX];
    int n = regions(r);
    uint8_t key[TC_HIB_KEY];
    make_key(key);
    const int pb = tc_phys_bytes();
    bar_fb = heap_caps_malloc((size_t)pb, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (bar_fb) memcpy(bar_fb, tc_screen(), (size_t)pb);
    bar_last_pct = 101;
    tc_hib_invalidate(&io);
    save_meta_blob();
    tc_hib_stats st;
    const int64_t ts = esp_timer_get_time();
    spent.first_er = 0;
    int e = tc_hib_save(&io, r, n, NULL, key, &m, sizeof m, &st);
    int64_t us = esp_timer_get_time() - t0;
    if (e) {
        if (e == TC_HIB_TOO_BIG) printf("HIB the snapshot needs %u bytes and the partition holds %u: not turned off, the game goes on (its own saves are kept)\n", (unsigned)st.bytes, (unsigned)io.limit);
        else printf("HIB save failed (%d) after %u ms: the game goes on\n", e, (unsigned)(us / 1000));
        if (e == TC_HIB_TOO_BIG) tc_hibernate_refused();
        heap_caps_free(bar_fb);
        bar_fb = NULL;
        t9_saves_erase_ahead(fl);
        return;
    }
    printf("HIB saved: %u bytes (%s, %u of %u pages, %u bytes before coding) in %u ms; regions: statics %u, heap %u, save %u, leases %u, pool %u bytes\n", (unsigned)st.bytes, st.codec == TC_HIB_DEFLATE ? "deflate" : "LZ4", (unsigned)st.pages_saved, (unsigned)st.pages_total, (unsigned)st.raw_bytes, (unsigned)(us / 1000),
           (unsigned)r[0].len, (unsigned)r[1].len, (unsigned)r[2].len, (unsigned)r[3].len, (unsigned)r[4].len);
    printf("HIB time: before %u ms, sizing pass %u ms, blank check %u ms, erase %u ms (%u sectors), program %u ms, bar %u ms, the rest is coding\n", (unsigned)((ts - t0) / 1000), (unsigned)((spent.first_er - ts) / 1000),
           (unsigned)(spent.look / 1000), (unsigned)(spent.erase / 1000), spent.erased, (unsigned)(spent.program / 1000), (unsigned)(spent.bar / 1000));
#ifdef T9_WAKE_GPIO
    rtc_gpio_pullup_en(T9_WAKE_GPIO);
    esp_sleep_enable_ext0_wakeup(T9_WAKE_GPIO, T9_WAKE_LEVEL);
    printf("HIB sleeping: wake on GPIO%d level %d\n", T9_WAKE_GPIO, T9_WAKE_LEVEL);
#else
    printf("HIB sleeping: this board has no wake pin; the debug build wakes on RESET\n");
#endif
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(50));
#ifdef T9_PMIC_AXP2101
    if (!t9_pmic_power_off()) {                                    /* The power chip cuts every rail. The power key starts the board again, and try_wake finds the snapshot. */
        printf("HIB power off sent to the power chip\n");
        vTaskDelay(pdMS_TO_TICKS(1000));
        printf("HIB the board still has power (USB?): deep sleep instead\n");
    }
#endif
    esp_deep_sleep_start();
}

static int try_wake(void) {
    int64_t t0 = esp_timer_get_time();
    uint8_t key[TC_HIB_KEY];
    make_key(key);
    meta m;
    uint8_t raw[TC_HIB_USER_MAX];
    uint32_t ml = 0;
    tc_hib_region r[TC_HIB_REGIONS_MAX];
    int n = regions(r);
    const int e0 = tc_hib_peek(&io, key, raw, &ml);
    if (e0 == TC_HIB_NONE) return 0;
    if (e0 == TC_HIB_KEY_MISMATCH) { printf("HIB the snapshot is of another image or cart set: discarded, cold start\n"); tc_hib_invalidate(&io); return 0; }
    if (e0 || ml != sizeof m) return 0;
    memcpy(&m, raw, sizeof m);
    if (load_launch_save(m.save_crc, m.save_len)) { printf("HIB the launch's save image is gone: cold start\n"); tc_hib_invalidate(&io); return 0; }
    replaying = 1;
    t9_entropy_replay(1, m.entropy);
    int64_t t1 = esp_timer_get_time();
    int lr = m.key[0] ? tc_relaunch(m.key) : t9_shell_start();
    t9_entropy_replay(0, 0);
    replaying = 0;
    int64_t t2 = esp_timer_get_time();
    if (lr) { printf("HIB the cart '%s' does not launch: cold start\n", m.key); tc_hib_invalidate(&io); return 0; }
    n = regions(r);
    const int e = tc_hib_load(&io, r, n, NULL, key, NULL, NULL);
    int64_t t3 = esp_timer_get_time();
    if (e) { printf("HIB restore refused (%d): cold start; regions now: statics %u, heap %u, save %u, leases %u, pool %u bytes\n", e, (unsigned)r[0].len, (unsigned)r[1].len, (unsigned)r[2].len, (unsigned)r[3].len, (unsigned)r[4].len); tc_hib_invalidate(&io); return 0; }
    t9_aot_woken();
    tc_hib_invalidate(&io);
    t9_clock_offset_ms = m.now_ms - (uint32_t)(esp_timer_get_time() / 1000);
    t9_last_now = m.now_ms;
    launch_save_len = m.save_len;
    launch_entropy64 = m.entropy;
    printf("HIB restored in %u ms (check %u ms, relaunch of '%s' %u ms, restore %u ms)\n", (unsigned)((t3 - t0) / 1000), (unsigned)((t1 - t0) / 1000), m.key, (unsigned)((t2 - t1) / 1000), (unsigned)((t3 - t2) / 1000));
    state_line("HIB state");
    return 1;
}

int t9_try_wake(void) {
    const int woke = try_wake();
    t9_saves_erase_ahead(fl);
    return woke;
}

void t9_hib_limit(unsigned kb) {
    io.limit = kb && kb * 1024u < save_off() ? kb * 1024u : save_off();
    printf("HIB limit %u bytes\n", (unsigned)io.limit);
}

uint32_t t9_hibernate_snapshot_bytes(void) { return fl ? tc_hib_size(&io) : 0; }
int t9_hibernate_discard(void) {
    if (!fl || tc_hib_invalidate(&io)) return -1;
    t9_saves_erase_ahead(fl);
    return 0;
}
