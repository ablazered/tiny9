/* Program saves and host settings on flash, for a device with no power button (a slide switch cuts the battery at once). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "run.h"
#include "cover.h"
#include "t9.h"

static const char *TAG __attribute__((unused)) = "saves";
#ifdef T9_DEBUG_SHELL
volatile int64_t t9_save_store_us, t9_save_done_us;
volatile uint32_t t9_save_used;
volatile uint32_t t9_save_writes, t9_save_errors;
struct { int64_t us; char what; } t9_ev[96];          /* event log: s queued, w/d write begin/done, t/e trim begin/done */
volatile uint32_t t9_ev_n;
#define EV(c) do { if (t9_ev_n < 96) { t9_ev[t9_ev_n].us = esp_timer_get_time(); t9_ev[t9_ev_n].what = (c); t9_ev_n++; } } while (0)
#else
#define EV(c) ((void)0)
#endif
enum { SECTOR = 4096, SETTINGS_BYTES = SECTOR - T9_SLOT_HDR };
static t9_slots save_slots;
static t9_slots set_slots;
static int have_saves, have_settings;
static volatile int refused, refused_news;     /* refused: the queued image found no room and waits for a delete. refused_news: the player has not been told yet. */
static volatile int side_set;                  /* While a refused image keeps `pending`, the save of another program waits in `working`. */
static uint32_t side_len;
static char side_key[T9_KEY_MAX + 1];
static uint8_t *pending, *working;
static uint32_t pending_len, max_len;
static char pending_key[T9_KEY_MAX + 1];
static volatile int pending_set, settings_dirty;
static SemaphoreHandle_t lock, io;            /* lock guards the queue (pending, settings). io guards the slot tables and is held for a whole write or read. */
static TaskHandle_t writer;
static char *settings_text, *settings_copy;               /* "key=value\n" lines. The buffers are on the heap because static memory is scarce on a chip without PSRAM. */

static void key_of_program(char *key) { snprintf(key, T9_KEY_MAX + 1, "p/%s", tc_program_id() ? tc_program_id() : ""); }

void tc_host_save_load(uint8_t *buf, int len) {
    char key[T9_KEY_MAX + 1];
    key_of_program(key);
    memset(buf, 0, (size_t)len);
    if (!have_saves) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (pending_set && !strcmp(key, pending_key)) {
        memcpy(buf, pending, pending_len < (uint32_t)len ? pending_len : (uint32_t)len);
        xSemaphoreGive(lock);
        return;
    }
    if (side_set && !strcmp(key, side_key)) {
        memcpy(buf, working, side_len < (uint32_t)len ? side_len : (uint32_t)len);
        xSemaphoreGive(lock);
        return;
    }
    xSemaphoreGive(lock);
    xSemaphoreTake(io, portMAX_DELAY);                       /* The writer takes io before it clears pending_set, so this also waits for an image that is already off the queue. */
    t9_slots_read(&save_slots, key, buf, (uint32_t)len);
    xSemaphoreGive(io);
}

static uint32_t used_length(const uint8_t *b, uint32_t n) {
    for (; n >= 4; n -= 4) { uint32_t w; memcpy(&w, b + n - 4, 4); if (w) break; }
    while (n && !b[n - 1]) n--;
    return n;
}

void tc_host_save_store(const uint8_t *buf, int len) {
    if (!have_saves || len < 0 || (uint32_t)len > max_len) return;
    const uint32_t used = used_length(buf, (uint32_t)len);
#ifdef T9_DEBUG_SHELL
    t9_save_store_us = esp_timer_get_time();
    t9_save_used = used;
#endif
    char key[T9_KEY_MAX + 1];
    key_of_program(key);
    xSemaphoreTake(lock, portMAX_DELAY);
    while ((pending_set && !refused && strcmp(key, pending_key)) || (side_set && strcmp(key, side_key))) {        /* Wait until the last save of the previous program is written. */
        xSemaphoreGive(lock);
        vTaskDelay(1);
        xSemaphoreTake(lock, portMAX_DELAY);
    }
    if (pending_set && refused && strcmp(key, pending_key)) {
        xSemaphoreTake(io, portMAX_DELAY);
        memcpy(working, buf, used);
        side_len = used;
        memcpy(side_key, key, sizeof key);
        side_set = 1;
        xSemaphoreGive(io);
    } else {
        memcpy(pending, buf, used);
        pending_len = used;
        memcpy(pending_key, key, sizeof key);
        refused = 0;
        pending_set = 1;
    }
    xSemaphoreGive(lock);
    EV('s');
    xTaskNotifyGive(writer);
}

static int queued(void) { return (pending_set && !refused) || side_set || settings_dirty; }

static void write_settings(void) {
    xSemaphoreTake(lock, portMAX_DELAY);
    xSemaphoreTake(io, portMAX_DELAY);                       /* Take io before clearing the flag. With io held and the flag clear, no write is in progress. */
    char *copy = settings_copy;
    size_t n = strlen(settings_text);
    memcpy(copy, settings_text, n);
    settings_dirty = 0;
    xSemaphoreGive(lock);
    if (have_settings && t9_slots_write(&set_slots, "settings", copy, (uint32_t)n)) ESP_LOGE(TAG, "settings were not written");
    xSemaphoreGive(io);
}

/* The writer task alone also erases the "hib" partition ahead of use, with io held. */
static const t9_flash *ahead_fl;
static uint32_t ahead_at;
static volatile uint32_t ahead_end;
static uint8_t *ahead_buf;
void t9_saves_erase_ahead(const t9_flash *fl) {
    if (!writer || !ahead_buf) return;
    ahead_fl = fl; ahead_at = 0; ahead_end = fl->size;
    xTaskNotifyGive(writer);
}
static int ahead_step(void) {
    while (ahead_at < ahead_end) {
        const uint32_t at = ahead_at;
        ahead_at += SECTOR;
        if (ahead_fl->read(ahead_fl->ctx, at, ahead_buf, SECTOR)) { ahead_end = 0; return 0; }
        int blank = 1;
        for (uint32_t i = 0; i < SECTOR && blank; i += 4) blank = *(uint32_t *)(ahead_buf + i) == 0xFFFFFFFFu;
        if (blank) continue;
        if (ahead_fl->erase(ahead_fl->ctx, at, SECTOR)) { ahead_end = 0; return 0; }
        return ahead_at < ahead_end;
    }
    return 0;
}
int t9_saves_idle(void) {
    ahead_end = 0;
    xSemaphoreTake(io, portMAX_DELAY);
    const int idle = !queued();
    xSemaphoreGive(io);
    return idle;
}
int t9_saves_refused(void) { const int r = refused_news; refused_news = 0; return r; }

/* When idle, erase stale slots one sector at a time, releasing io between, so that the next save only programs. */
static void trim_slots(void) {
    for (int more = 1; more && !queued();) {
        xSemaphoreTake(io, portMAX_DELAY);
        EV('t');
        more = (have_saves ? t9_slots_trim_step(&save_slots) : 0) | (have_settings ? t9_slots_trim_step(&set_slots) : 0) | ahead_step();
        EV('e');
        xSemaphoreGive(io);
    }
}

static void writer_task(void *arg) {
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        while (queued()) {
            if (settings_dirty) write_settings();
            if (!side_set && (!pending_set || refused)) continue;
            char key[T9_KEY_MAX + 1];
            xSemaphoreTake(lock, portMAX_DELAY);
            if (!side_set && (!pending_set || refused)) { xSemaphoreGive(lock); continue; }
            xSemaphoreTake(io, portMAX_DELAY);
            uint8_t *t;
            uint32_t n;
            if (side_set) {                                              /* The side save goes first because it is in the buffer that the swap below takes. */
                n = side_len;
                memcpy(key, side_key, sizeof key);
                side_set = 0;
            } else {
                t = working; working = pending; pending = t;
                n = pending_len;
                memcpy(key, pending_key, sizeof key);
                pending_set = 0;
            }
            xSemaphoreGive(lock);
            EV('w');
            const int werr = t9_slots_write(&save_slots, key, working, n);
            if (werr) ESP_LOGE(TAG, "save of %s was not written", key);
            EV('d');
#ifdef T9_DEBUG_SHELL
            t9_save_done_us = esp_timer_get_time();
            t9_save_writes++;
            if (werr) t9_save_errors++;
#endif
            xSemaphoreGive(io);
            if (werr == T9_SLOTS_FULL) {
                xSemaphoreTake(lock, portMAX_DELAY);
                /* Requeue until there is room. The launcher's save never replaces the refused save of a game. */
                if (!side_set && (!pending_set || (refused && strcmp(key, "p/launcher")))) {
                    t = working; working = pending; pending = t;
                    pending_len = n;
                    memcpy(pending_key, key, sizeof key);
                    refused = pending_set = 1;
                }
                refused_news = 1;
                xSemaphoreGive(lock);
            }
        }
        trim_slots();
    }
}

#ifdef T9_DEBUG_SHELL
int t9_save_peek(const char *program_id, void *dst, uint32_t cap) {
    char key[T9_KEY_MAX + 1];
    snprintf(key, sizeof key, "p/%s", program_id);
    if (!have_saves) return -1;
    xSemaphoreTake(io, portMAX_DELAY);
    int n = (int)t9_slots_read(&save_slots, key, dst, cap);
    xSemaphoreGive(io);
    return n;
}
#endif

static const char *find_line(const char *key, size_t kn) {
    for (const char *p = settings_text; *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : p + strlen(p))
        if (!strncmp(p, key, kn) && p[kn] == '=') return p;
    return NULL;
}

static int setting_get(const char *key, int max) {
    if (!settings_text) return -1;
    const char *l = find_line(key, strlen(key));
    if (!l) return -1;
    int v = atoi(l + strlen(key) + 1);
    return v < 0 || v > max ? -1 : v;
}

static void setting_set(const char *key, int v) {
    if (!settings_text) return;
    char line[T9_KEY_MAX + 16];
    size_t kn = strlen(key);
    int n = snprintf(line, sizeof line, "%s=%d\n", key, v);
    xSemaphoreTake(lock, portMAX_DELAY);
    const char *old = find_line(key, kn);
    if (old && !strncmp(old, line, (size_t)n)) { xSemaphoreGive(lock); return; }     /* Same value: no write. Holding MENU+DOWN at volume 0 stores 0 eight times a second. */
    if (old) {
        const char *e = strchr(old, '\n');
        memmove((char *)old, e ? e + 1 : old + strlen(old), strlen(e ? e + 1 : old + strlen(old)) + 1);
    }
    if (strlen(settings_text) + (size_t)n <= SETTINGS_BYTES) { strcat(settings_text, line); settings_dirty = 1; }
    else ESP_LOGE(TAG, "settings are full: %s is not kept", key);
    xSemaphoreGive(lock);
    if (settings_dirty) xTaskNotifyGive(writer);
}

int tc_host_setting_load(const char *key, int max) { return setting_get(key, max); }
void tc_host_setting_store(const char *key, int v) { setting_set(key, v); }
int tc_host_volume_load(void) { return setting_get("volume", 10); }
void tc_host_volume_store(int v) { setting_set("volume", v); }
int tc_host_invert_load(void) { return setting_get("invert", 1); }
void tc_host_invert_store(int on) { setting_set("invert", on); }
int tc_host_chip_load(void) { return setting_get("chip", TC_CHIP_ENFORCE); }
void tc_host_chip_store(int mode) { setting_set("chip", mode); }

static void *bulk(size_t n) {
    void *p = heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : heap_caps_calloc(1, n, MALLOC_CAP_8BIT);
}

int t9_saves_init(uint32_t max_save) {
    max_len = max_save;
    lock = xSemaphoreCreateMutex();
    io = xSemaphoreCreateMutex();
    pending = bulk(max_save);
    working = bulk(max_save);
    settings_text = bulk(SETTINGS_BYTES + 1);
    settings_copy = bulk(SETTINGS_BYTES + 1);
    ahead_buf = bulk(SECTOR);
    const t9_flash *sv = t9_flash_partition("saves"), *st = t9_flash_partition("settings");
    if (!lock || !io || !pending || !working || !settings_text || !settings_copy) return -1;
    t9_sector *svt = sv ? bulk(sv->size / SECTOR * sizeof *svt) : NULL, *stt = st ? bulk(st->size / SECTOR * sizeof *stt) : NULL;
    have_saves = svt && t9_slots_open(&save_slots, sv, svt, sv->size / SECTOR) == 0;
    have_settings = stt && t9_slots_open(&set_slots, st, stt, st->size / SECTOR) == 0;
    if (!have_saves) ESP_LOGE(TAG, "no usable saves partition: saves are not kept");
    if (!have_settings) ESP_LOGE(TAG, "no usable settings partition: the volume and the other settings are not kept");
    if (have_settings) {
        int32_t n = t9_slots_read(&set_slots, "settings", settings_text, SETTINGS_BYTES);
        settings_text[n < 0 ? 0 : n > SETTINGS_BYTES ? SETTINGS_BYTES : n] = 0;
    }
    xTaskCreatePinnedToCore(writer_task, "saves", 4096, NULL, 2, &writer, portNUM_PROCESSORS > 1 ? 1 : 0);       /* core 1, so that writes do not delay the engine (core 0) */
    ESP_LOGI(TAG, "saves: %u sectors, settings: %s", (unsigned)save_slots.nsec, have_settings ? "ok" : "none");
    if (!writer) have_saves = have_settings = 0;
    if (writer) xTaskNotifyGive(writer);
    return writer ? 0 : -1;
}

int t9_saves_each(void (*fn)(void *ctx, const char *key, uint32_t bytes), void *ctx) {
    if (!have_saves) return -1;
    xSemaphoreTake(io, portMAX_DELAY);
    t9_slots_each(&save_slots, fn, ctx);
    xSemaphoreGive(io);
    return 0;
}

int t9_saves_delete(const char *key) {
    if (!have_saves) return -1;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (pending_set && !strcmp(key, pending_key)) pending_set = refused = 0;
    if (side_set && !strcmp(key, side_key)) side_set = 0;
    xSemaphoreTake(io, portMAX_DELAY);
    const int r = t9_slots_delete(&save_slots, key);
    refused = 0;
    xSemaphoreGive(io);
    xSemaphoreGive(lock);
    if (writer) xTaskNotifyGive(writer);
    return r;
}
