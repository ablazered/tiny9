#ifndef AVR_PGMSPACE_H
#define AVR_PGMSPACE_H
#include <stdint.h>
#include <string.h>
#define PROGMEM
#define PSTR(s) (s)
#define PGM_P const char *
#define PGM_VOID_P const void *
typedef const char *prog_char;
#define pgm_read_byte(a) (*(const uint8_t *)(a))
#define pgm_read_dword(a) (*(const uint32_t *)(a))
#define pgm_read_float(a) (*(const float *)(a))
#define pgm_read_ptr(a) (*(void *const *)(a))
#define pgm_read_word(a) (pgm_read_word_of(a))
#define pgm_read_byte_near pgm_read_byte
#define pgm_read_word_near pgm_read_word
#define pgm_read_dword_near pgm_read_dword
#define pgm_read_byte_far pgm_read_byte
#define pgm_read_word_far pgm_read_word
#define pgm_get_far_address(x) ((uint32_t)(uintptr_t)&(x))
typedef uint32_t uint_farptr_t;
#define strnlen_P strnlen
#define strlen_PF strlen
#define strcpy_PF strcpy
#define memcpy_PF memcpy
#define memcpy_P memcpy
#define strcpy_P strcpy
#define strncpy_P strncpy
#define strlen_P strlen
#define strcmp_P strcmp
#define strncmp_P strncmp
#define strcat_P strcat
#define memcmp_P memcmp
#define sprintf_P sprintf
#define snprintf_P snprintf
#ifdef __cplusplus
/* AVR pointers are 16 bits and wasm32 pointers are 32 bits. A read from a table of pointers therefore returns the whole pointer. */
static inline uint16_t pgm_read_word_of(const void *p) { return *(const uint16_t *)p; }
template <typename T> static inline T *pgm_read_word_of(T *const *p) { return *p; }
class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper *>(PSTR(s)))
#endif
#endif
