/* Host test stand-in for the FreeRTOS calls in saves.c. Two tasks switch only at points set by the test. */
#pragma once
#include <stdint.h>
#define portMAX_DELAY 0xFFFFFFFFu
#define pdTRUE 1
#define pdPASS 1
#define portNUM_PROCESSORS 2
