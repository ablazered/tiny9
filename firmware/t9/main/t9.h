#ifndef T9_IMAGE_H
#define T9_IMAGE_H
#include <stdint.h>
#include "tc.h"
#include "cart.h"
#include "slots.h"
#include "t9_pins.h"
#include "t9_board.h"

const t9_flash *t9_flash_partition(const char *name);

int t9_carts_init(void);
uint8_t *t9_cart_load(const char *key, uint32_t *len);
int t9_carts_size(const char *key, uint32_t *len);
void t9_carts_entries(void (*fn)(void *ctx, const char *key, uint32_t bytes), void *ctx, uint32_t *partition_bytes);   /* Skips the shell cart. *partition_bytes is set to the size of the carts partition. */
void t9_carts_programs(void (*fn)(void *ctx, const tc_cart_info *ci), void *ctx);   /* Calls fn only for program carts (type 1 or 2). */

/* A separate task writes the saves. */
int t9_saves_init(uint32_t max_save);
int t9_saves_each(void (*fn)(void *ctx, const char *key, uint32_t bytes), void *ctx);
int t9_saves_delete(const char *key);                      /* Deletes the save with key "p/<id>" and retries a save that found no room. Returns 0, or -1. */
int t9_saves_refused(void);                                /* Returns 1 once after a save found no room in the partition. */
/* Erases the whole partition in the background. Call t9_saves_idle before writing: it stops the erase and returns 1 when the writer is idle. */
void t9_saves_erase_ahead(const t9_flash *fl);
int t9_saves_idle(void);

void t9_buttons_init(void);
uint32_t t9_buttons_mask(void);

/* Stubs on boards without these chips. Initialize the expander before the panel (panel reset). t9_pmic_power_off: 0 = sent, -1 = no chip. */
void t9_sd_mount(void);
void t9_expander_init(void);
void t9_pmic_init(void);
int t9_pmic_power_off(void);

#ifdef T9_RECEIVER_IMAGE
/* t9_receive_claim_boot erases otadata, so the next boot is always the normal image. t9_receive_leave does not return. */
void t9_receive_claim_boot(void);
void t9_receive_run(void);
void t9_receive_leave(void);
#endif
int t9_user_mount(void);

int t9_shell_start(void);

/* t9_hibernate_init: 0 = can hibernate. t9_try_wake: 1 = resumed. t9_hibernate does not return on sleep. Add t9_clock_offset_ms in tc_advance. */
int t9_hibernate_init(void (*present)(const uint8_t *picture));
void t9_aot_woken(void);                            /* Makes the machine code restored by a wake visible to the instruction cache. */
int t9_hibernates(void);
int t9_try_wake(void);
void t9_hibernate(void);
int t9_par_start(const tc_board *b);              /* Starts the column renderer task on the second core when the board's col_cores is 2. Returns 1 when the task is running. */
uint32_t t9_par_stack_free(void);
uint32_t t9_hibernate_snapshot_bytes(void);
int t9_hibernate_discard(void);
extern uint32_t t9_last_now;                                     /* The clock value of the last tc_advance call. A snapshot continues from this value. */
#ifdef T9_FIXED_MEM
extern uint32_t t9_clock_offset_ms;
#else
#define t9_clock_offset_ms 0u                                    /* No hibernation without PSRAM. */
#endif
#endif
