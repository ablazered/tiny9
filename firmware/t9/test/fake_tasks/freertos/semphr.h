#pragma once
typedef struct fake_mutex { int held; } *SemaphoreHandle_t;
SemaphoreHandle_t xSemaphoreCreateMutex(void);
int xSemaphoreTake(SemaphoreHandle_t m, uint32_t ticks);
int xSemaphoreGive(SemaphoreHandle_t m);
