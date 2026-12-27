/* Reader for MOD/XM/S3M modules in memory. Key: 1..96 (C-0 = 1), 97 = off, 254 = cut. Volume column: 0x10..0x50 = 0..64. S3M effect A = 0x81. Notes and effects are in the form the engine's module player (third_party/ibxm) stores them. */
#ifndef MUS_MOD_H
#define MUS_MOD_H
#include <stdint.h>

enum { MM_MOD = 1, MM_XM = 2, MM_S3M = 3 };
enum { MM_CH_MAX = 32, MM_ROWS_MAX = 256, MM_PAT_MAX = 256, MM_SEQ_MAX = 256, MM_INS_MAX = 128, MM_NAME = 32 };
enum { MM_KEY_OFF = 97, MM_KEY_CUT = 254 };

typedef struct { uint8_t key, ins, vol, fx, param; } mm_cell;

typedef struct {
    const uint8_t *b;                     /* File data, not copied. */
    uint32_t len;
    int format, channels, patterns, seq_len, instruments, speed, tempo;
    char title[MM_NAME + 1], tracker[24];
    uint8_t seq[MM_SEQ_MAX];
    uint32_t pat_off[MM_PAT_MAX];          /* File offset of the data of each pattern (XM: the packed data, S3M: after the length word). */
    uint16_t pat_rows[MM_PAT_MAX], pat_bytes[MM_PAT_MAX];
    uint8_t s3m_map[32];                   /* S3M: file channel -> shown channel, 255 = not used */
    uint8_t ins_vol[MM_INS_MAX + 1];
    char ins_name[MM_INS_MAX + 1][MM_NAME + 1];
} mm_module;

/* Returns 0, or -1 if the bytes are not a supported module. mm_error() gives the reason. */
int mm_open(mm_module *m, const uint8_t *b, uint32_t len);
const char *mm_error(void);
/* Writes the notes of pattern p to out, row major (rows x channels, at most MM_ROWS_MAX * MM_CH_MAX cells). Returns the number of rows. */
int mm_pattern(const mm_module *m, int p, mm_cell *out);
/* Text for the pattern view: note 3, instrument 2, volume column 2, effect 3 characters, no terminator. */
void mm_text_key(int key, char *o);
void mm_text_ins(int ins, char *o);
void mm_text_vol(int vol, char *o);
void mm_text_fx(const mm_module *m, int fx, int param, char *o);
#endif
