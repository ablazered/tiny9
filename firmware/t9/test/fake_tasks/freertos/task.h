#pragma once
typedef void *TaskHandle_t;
int xTaskCreatePinnedToCore(void (*fn)(void *), const char *name, uint32_t stack, void *arg, int prio, TaskHandle_t *out, int core);
void xTaskNotifyGive(TaskHandle_t t);
uint32_t ulTaskNotifyTake(int clear, uint32_t ticks);
void vTaskDelay(uint32_t ticks);
