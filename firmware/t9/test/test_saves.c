/* Engine and writer task run as two contexts that switch only at locks, waits and (optionally) mid-program, so runs are deterministic. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "../main/saves.c"

int fake_log_errors;
static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static ucontext_t engine, writer_ctx;
static int in_writer, notified, started, stop_in_program;
static void (*writer_fn)(void *);
static void other(void) {
    if (in_writer) { in_writer = 0; swapcontext(&writer_ctx, &engine); }
    else if (started) { in_writer = 1; swapcontext(&engine, &writer_ctx); }
    else { printf("FAIL: the engine waits and there is no writer\n"); exit(1); }
}
static void entry(void) { writer_fn(NULL); }
int xTaskCreatePinnedToCore(void (*fn)(void *), const char *name, uint32_t stack, void *arg, int prio, TaskHandle_t *out, int core) {
    (void)name; (void)stack; (void)arg; (void)prio; (void)core;
    enum { STACK = 256 * 1024 };
    getcontext(&writer_ctx);
    writer_ctx.uc_stack.ss_sp = malloc(STACK); writer_ctx.uc_stack.ss_size = STACK; writer_ctx.uc_link = NULL;
    writer_fn = fn;
    makecontext(&writer_ctx, entry, 0);
    notified = 0; started = 1;
    *out = &writer_ctx;
    return pdPASS;
}
void xTaskNotifyGive(TaskHandle_t t) { (void)t; notified = 1; }
uint32_t ulTaskNotifyTake(int clear, uint32_t ticks) { (void)clear; (void)ticks; while (!notified) other(); notified = 0; return 1; }
void vTaskDelay(uint32_t ticks) { (void)ticks; other(); }
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return calloc(1, sizeof(struct fake_mutex)); }
int xSemaphoreTake(SemaphoreHandle_t m, uint32_t ticks) { (void)ticks; while (m->held) other(); m->held = 1; return 1; }
int xSemaphoreGive(SemaphoreHandle_t m) { m->held = 0; return 1; }
static void run_writer(void) { while (notified) other(); }

enum { SAVES = 32 * SECTOR, SETTINGS = 8 * SECTOR };
static uint8_t saves_mem[SAVES], settings_mem[SETTINGS];
static int f_read(void *c, uint32_t off, void *d, size_t n) { memcpy(d, (uint8_t *)c + off, n); return 0; }
static int f_erase(void *c, uint32_t off, size_t n) { memset((uint8_t *)c + off, 0xFF, n); return 0; }
static int f_write(void *c, uint32_t off, const void *s, size_t n) {
    if (stop_in_program && in_writer) { stop_in_program = 0; other(); }
    for (size_t i = 0; i < n; i++) ((uint8_t *)c)[off + i] &= ((const uint8_t *)s)[i];
    return 0;
}
static const t9_flash SV = { f_read, f_erase, f_write, saves_mem, SAVES, SECTOR }, ST = { f_read, f_erase, f_write, settings_mem, SETTINGS, SECTOR };
const t9_flash *t9_flash_partition(const char *name) { return !strcmp(name, "saves") ? &SV : &ST; }

static const char *program = "a";
const char *tc_program_id(void) { return program; }

enum { MAX_SAVE = 4096 };
static uint8_t img[MAX_SAVE];
static void store(const char *id, int tag, int len) { program = id; memset(img, 0, sizeof img); memset(img, tag, (size_t)len); tc_host_save_store(img, sizeof img); }
static int holds(const char *id, int tag, int len) {
    program = id;
    memset(img, 0x55, sizeof img);
    tc_host_save_load(img, sizeof img);
    for (int i = 0; i < MAX_SAVE; i++) if (img[i] != (i < len ? tag : 0)) return 0;
    return 1;
}
static void restart(void) { pending_set = side_set = settings_dirty = refused = refused_news = 0; CHECK(t9_saves_init(MAX_SAVE) == 0); run_writer(); }
static void fresh(void) { memset(saves_mem, 0xFF, sizeof saves_mem); memset(settings_mem, 0xFF, sizeof settings_mem); restart(); }

static void test_two_programs(void) {
    fresh();
    store("a", 1, 100);
    store("b", 2, 200);
    CHECK(holds("b", 2, 200));
    run_writer();
    restart();
    CHECK(holds("a", 1, 100) && holds("b", 2, 200));
    store("a", 3, 100); store("a", 4, 50);
    run_writer();
    restart();
    CHECK(holds("a", 4, 50));
}

static void test_idle_waits(void) {
    fresh();
    tc_host_volume_store(7);
    stop_in_program = 1;
    other();
    while (!t9_saves_idle()) vTaskDelay(1);
    started = 0;
    restart();
    CHECK(tc_host_volume_load() == 7);
    store("a", 5, 300);
    stop_in_program = 1;
    other();
    while (!t9_saves_idle()) vTaskDelay(1);
    started = 0;
    restart();
    CHECK(holds("a", 5, 300));
}

static int count;
static void on_each(void *ctx, const char *key, uint32_t bytes) { (void)ctx; (void)key; CHECK(bytes % SECTOR == 0); count++; }
static void test_no_room(void) {
    fresh();
    char id[8];
    int n = 0;
    for (; n < 40; n++) {
        snprintf(id, sizeof id, "g%d", n);
        store(id, n + 1, 100);
        run_writer();
        if (t9_saves_refused()) break;
    }
    CHECK(n == 31 && !t9_saves_refused());   /* One of the 32 sectors stays free for the next write. */
    CHECK(t9_saves_idle());
    CHECK(holds(id, n + 1, 100));
    for (int i = 0; i < n; i++) { char k[8]; snprintf(k, sizeof k, "g%d", i); CHECK(holds(k, i + 1, 100)); }
    store("g3", 77, 100); run_writer();
    CHECK(!t9_saves_refused() && holds("g3", 77, 100));
    store(id, n + 1, 100); run_writer();
    CHECK(t9_saves_refused());
    CHECK(t9_saves_delete("p/g5") == 0);
    run_writer();
    restart();
    CHECK(holds(id, n + 1, 100) && holds("g5", 0, 0) && holds("g3", 77, 100));
    count = 0; t9_saves_each(on_each, NULL); CHECK(count == 31);
}

static void fill(int launcher_has_one) {
    fresh();
    char id[8];
    if (launcher_has_one) { store("launcher", 9, 20); run_writer(); }
    for (int i = 0; i < 31 - launcher_has_one; i++) { snprintf(id, sizeof id, "g%d", i); store(id, i + 1, 100); run_writer(); }
    CHECK(!t9_saves_refused());
}
static void test_refused_then_launcher(void) {
    for (int has = 0; has < 2; has++) {
        fill(has);
        store("new", 50, MAX_SAVE - 200); run_writer();
        CHECK(t9_saves_refused());
        store("launcher", 10, 30);
        CHECK(holds("launcher", 10, 30) && holds("new", 50, MAX_SAVE - 200));
        run_writer();
        CHECK(holds("new", 50, MAX_SAVE - 200) && (!has || holds("launcher", 10, 30)));
        store("g2", 60, 100); store("launcher", 11, 30); run_writer();
        CHECK(t9_saves_delete("p/g7") == 0);
        run_writer();
        restart();
        CHECK(holds("new", 50, MAX_SAVE - 200) && holds("g2", 60, 100) && holds("g7", 0, 0) && (!has || holds("launcher", 11, 30)));
    }
    fill(0);
    store("x", 51, 100); run_writer(); store("y", 52, 100); run_writer();
    CHECK(t9_saves_delete("p/g1") == 0); run_writer(); restart();
    CHECK(holds("y", 52, 100) && holds("x", 0, 0));
}

int main(void) {
    test_two_programs();
    test_idle_waits();
    if (!getenv("OLD_SLOTS")) { test_no_room(); test_refused_then_launcher(); }
    printf(fails ? "test_saves: %d FAILED\n" : "test_saves: all passed\n", fails);
    return fails != 0;
}
