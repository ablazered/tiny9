#pragma once
extern int fake_log_errors;
#define ESP_LOGE(tag, ...) (fake_log_errors++)
#ifndef ESP_LOGW
#define ESP_LOGW(tag, ...) ((void)0)
#define ESP_LOGI(tag, ...) ((void)0)
#endif
const char *esp_err_to_name(int e);
