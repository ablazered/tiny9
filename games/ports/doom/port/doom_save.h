/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef DOOM_SAVE_H
#define DOOM_SAVE_H
#include <stdint.h>
int doom_save_get(int slot, uint8_t *dst, int cap);       /* Reads at most cap bytes of slot 0..5. Returns -1 for an empty slot. */
int doom_save_put(int slot, const uint8_t *src, int n);   /* Returns 0, or -1 when the new save does not fit. On failure, the slot keeps the old save. */
int doom_save_size(int slot);                             /* Returns -1 for an empty slot. */
int doom_save_used(void);
int doom_settings_get(uint8_t *dst, int n);               /* Returns 0, or -1 when no settings are saved. */
void doom_settings_put(const uint8_t *src, int n);        /* Writes the settings only when they differ from the saved ones. */
#endif
