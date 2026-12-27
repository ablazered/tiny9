/* Test fake of the FAT file system API: a folder replaces the mounted volume. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"
typedef int wl_handle_t;
#define WL_INVALID_HANDLE (-1)
typedef struct { int format_if_mount_failed; int max_files; size_t allocation_unit_size; } esp_vfs_fat_mount_config_t;
esp_err_t esp_vfs_fat_spiflash_mount_rw_wl(const char *base, const char *label, const esp_vfs_fat_mount_config_t *cfg, wl_handle_t *wl);
esp_err_t esp_vfs_fat_info(const char *base, uint64_t *total, uint64_t *free_bytes);
