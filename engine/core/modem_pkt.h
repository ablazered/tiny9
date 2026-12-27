#ifndef TC_MODEM_PKT_H
#define TC_MODEM_PKT_H
#include <stdint.h>

#define TC_PKT_HDR 9              /* sid u16, K u16, idx u16, len u24 */
#define TC_PKT_MAX 255
#define TC_SEG_SYMS 6

typedef struct {
    uint16_t sid, k, idx;
    uint32_t len;                 /* object length: cart bytes + 4 */
    uint16_t dl;
    const uint8_t *data;          /* points into the codeword passed to parse/decode */
} tc_pkt;

/* Parity code pc is 0..7: P = 16*(pc+1), DL = min(200, 244-P), packet = 9 + DL + 2 + P bytes. Returns -1 if pc is invalid. */
int tc_pkt_parity(int pc);
int tc_pkt_dl(int pc);
int tc_pkt_len(int pc);

/* cw: RS-corrected packet of tc_pkt_len(pc) bytes. Returns 0 if CRC16 matches and K == ceil(len/DL), else -1. */
int tc_pkt_parse(const uint8_t *cw, int pc, tc_pkt *out);

/* Tries RS with 0, P/2, then P-4 bytes of lowest rel erased. rel NULL: first try only. Returns 0, or -1 with cw unchanged. */
int tc_pkt_decode(uint8_t *cw, int pc, const uint8_t *rel, tc_pkt *out);

typedef struct { uint8_t profile, pc, np, segno; } tc_seg_hdr;   /* profile 0 = F (file), 1 = A (air) */

/* Parses 3 header bytes into h. Returns 0 if CRC8 matches and the reserved bit is 0, else -1. */
int tc_seg_hdr_parse(const uint8_t w[3], tc_seg_hdr *h);
int tc_seg_bsym(int profile);                       /* Data bytes per OFDM symbol: F 26, A 51. Returns -1 if the profile is invalid. */
int tc_seg_groups(int profile, int pc, int np);

/* sym[m*bsym + q] is byte q of symbol m (m < 6). out gets 6*bsym bytes in transmission order. Also valid for reliabilities. */
void tc_grp_deinterleave(const uint8_t *sym, uint8_t *out, int bsym);
/* XORs the group's whitening (PCG32 seed 0x5CA, seq 55, 4 LE bytes per output) into grp. The program's random state does not change. */
void tc_grp_dewhiten(uint8_t *grp, int gbytes, int group);
#endif
