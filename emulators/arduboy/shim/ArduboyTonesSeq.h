#ifndef ARDUBOY_TONES_SEQ_H
#define ARDUBOY_TONES_SEQ_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void ab_tones_advance(uint64_t now_us);
void ab_playtune_advance(uint64_t now_us);
#ifdef __cplusplus
}
#endif
#endif
