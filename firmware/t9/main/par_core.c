/* Core 1 worker for part 1 of a column render (col_cores > 1 only). Its priority 4 is above the saves writer and below the engine task. */
#include "t9.h"
#include "cols.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"

enum { PAR_STACK = 8 * 1024, PAR_PRIORITY = 4, PAR_CORE = 1 };

static SemaphoreHandle_t go, done;
static TaskHandle_t task;
static struct { tc_par_fn fn; void *ctx; int part; } job;

static void worker(void *arg) {
    (void)arg;
    for (;;) {
        xSemaphoreTake(go, portMAX_DELAY);
        job.fn(job.ctx, job.part);
        xSemaphoreGive(done);
    }
}

void tc_host_parallel(tc_par_fn fn, void *ctx, int parts) {
    if (!task) { for (int i = 0; i < parts; i++) fn(ctx, i); return; }
    for (int i = 1; i < parts; i++) {
        job.fn = fn; job.ctx = ctx; job.part = i;
        xSemaphoreGive(go);
    }
    fn(ctx, 0);
    for (int i = 1; i < parts; i++) xSemaphoreTake(done, portMAX_DELAY);
}

int t9_par_start(const tc_board *b) {
    if (b->col_cores < 2 || portNUM_PROCESSORS < 2 || task) return 0;
    go = xSemaphoreCreateBinary();
    done = xSemaphoreCreateBinary();
    if (go && done) {
#ifdef T9_FIXED_MEM
        StackType_t *stack = heap_caps_malloc(PAR_STACK, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        StaticTask_t *tcb = heap_caps_malloc(sizeof *tcb, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (stack && tcb) task = xTaskCreateStaticPinnedToCore(worker, "cols", PAR_STACK / sizeof(StackType_t), NULL, PAR_PRIORITY, stack, tcb, PAR_CORE);
#else
        if (xTaskCreatePinnedToCore(worker, "cols", PAR_STACK, NULL, PAR_PRIORITY, &task, PAR_CORE) != pdPASS) task = NULL;
#endif
    }
    if (!task) ESP_LOGE("cols", "no memory for the column worker: the column renderers run on one core");
    return task != NULL;
}

uint32_t t9_par_stack_free(void) { return task ? uxTaskGetStackHighWaterMark(task) : 0; }
