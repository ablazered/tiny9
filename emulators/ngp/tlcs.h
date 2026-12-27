/* TLCS-900/H CPU core. Unmapped 16 KB pages go through the io_ functions. A code page is followed by 16 bytes of the next page. */
#ifndef TLCS_H
#define TLCS_H
#include <stdint.h>

enum { TF_C = 1, TF_N = 2, TF_V = 4, TF_H = 16, TF_Z = 64, TF_S = 128, TF_ALL = 0xD7 };
enum { XWA, XBC, XDE, XHL, XIX, XIY, XIZ, XSP };
enum { PAGE_BITS = 14, PAGE = 1 << PAGE_BITS, PAGES = 1 << (24 - PAGE_BITS) };

typedef struct {
    uint32_t r[8];                      /* XWA XBC XDE XHL of the current bank, then XIX XIY XIZ XSP. */
    uint32_t bank[4][4];                /* Other register banks. The row of the current bank is stale. */
    uint32_t pc;
    uint8_t f, f2, iff, rfp, halted;
    uint8_t dmam[4];
    uint32_t dmas[4], dmad[4];
    uint16_t dmac[4], intnest;
} tlcs_t;

extern tlcs_t cpu9;
extern const uint8_t *rd_page[PAGES];
extern uint8_t *wr_page[PAGES];
extern uint8_t irq_look;                /* Set by the machine when an interrupt may be due. The CPU checks for it before the next instruction. */
extern int32_t cpu_cycles;              /* Time in cycles. The machine may read or increase this value in an io_ call. */
extern int32_t cpu_end;                 /* tlcs_run stops at this cycle count. An io_ call may lower the value. */

uint8_t io_rd(uint32_t a);
void io_wr(uint32_t a, uint8_t v);
void io_swi1(void);
int io_irq(void);

void tlcs_reset(void);
const uint8_t *io_page(uint32_t page);  /* Returns the memory of a page where code starts to run, or 0 for an empty page. The memory stays valid until the next call. */
void tlcs_run(void);
void tlcs_interrupt(uint32_t vector, int level);   /* Pushes PC and SR, jumps to the address at 0xFFFF00 + vector and raises the interrupt mask up to level. */
uint32_t tlcs_rd32(uint32_t a);
uint8_t tlcs_rd8(uint32_t a);
uint16_t tlcs_rd16(uint32_t a);
void tlcs_wr8(uint32_t a, uint8_t v);
void tlcs_wr16(uint32_t a, uint16_t v);
void tlcs_wr32(uint32_t a, uint32_t v);
#endif
