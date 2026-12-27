#pragma once
typedef int *SemaphoreHandle_t;
static inline SemaphoreHandle_t xSemaphoreCreateMutex(void) { static int m; return &m; }
#define xSemaphoreTake(m, t) ((void)(m), (void)(t), 1)
#define xSemaphoreGive(m) ((void)(m), 1)
