/* Musashi set up as a plain 68000. The machine fills m68k_rd/m68k_wr (16 KB pages, words in host byte order) and implements bus_ functions. */
#ifndef M68KCONF__HEADER
#define M68KCONF__HEADER
#include <stdint.h>

#define M68K_OPT_OFF 0
#define M68K_OPT_ON 1
#define M68K_OPT_SPECIFY_HANDLER 2
#define M68K_COMPILE_FOR_MAME OPT_OFF
#define M68K_EMULATE_010 0
#define M68K_EMULATE_EC020 0
#define M68K_EMULATE_020 0
#define M68K_EMULATE_030 0
#define M68K_EMULATE_040 0
#define M68K_SEPARATE_READS 0
#define M68K_SIMULATE_PD_WRITES 0
#define M68K_EMULATE_INT_ACK M68K_OPT_SPECIFY_HANDLER
int md_int_ack(int level);
#define M68K_INT_ACK_CALLBACK(level) md_int_ack(level)
#define M68K_EMULATE_BKPT_ACK 0
#define M68K_EMULATE_TRACE 0
#define M68K_EMULATE_RESET 0
#define M68K_CMPILD_HAS_CALLBACK 0
#define M68K_RTE_HAS_CALLBACK 0
#define M68K_TAS_HAS_CALLBACK 0
#define M68K_ILLG_HAS_CALLBACK M68K_OPT_SPECIFY_HANDLER
int md_illegal(int opcode);
#define M68K_ILLG_CALLBACK(opcode) md_illegal(opcode)
#define M68K_TRAP_HAS_CALLBACK 0
#define M68K_EMULATE_FC 0
#define M68K_MONITOR_PC 0
#define M68K_INSTRUCTION_HOOK 0
#define M68K_EMULATE_PREFETCH 0
#define M68K_EMULATE_ADDRESS_ERROR 0
#define M68K_LOG_ENABLE 0
#define M68K_LOG_1010_1111 0
#define M68K_LOG_TRAP 0
#define M68K_EMULATE_PMMU 0
#define M68K_USE_64_BIT 0

typedef int32_t int32;
typedef int16_t int16;
typedef int8_t int8;
typedef int jmp_buf;
#define setjmp(b) 0
#define longjmp(b, v) ((void)0)
#define assert(x) ((void)0)
#define fprintf(...) ((void)0)

enum { M68K_PAGE_BITS = 14, M68K_PAGES = 1 << (24 - M68K_PAGE_BITS), M68K_PAGE_MASK = (1 << M68K_PAGE_BITS) - 1 };
extern const uint8_t *m68k_rd[M68K_PAGES];
extern uint8_t *m68k_wr[M68K_PAGES];
unsigned bus_read8(unsigned a);
unsigned bus_read16(unsigned a);
void bus_write8(unsigned a, unsigned v);
void bus_write16(unsigned a, unsigned v);

/* Only the word read is inline. Inlining all accessors makes the compiled code too large for the code pool of a board (768 KB). */
#define M68K_CALL static __attribute__((noinline, unused))
M68K_CALL unsigned m68k_r8(unsigned a) { const uint8_t *p = m68k_rd[a >> M68K_PAGE_BITS]; return p ? p[(a & M68K_PAGE_MASK) ^ 1] : bus_read8(a); }
static inline unsigned m68k_r16(unsigned a) { const uint8_t *p = m68k_rd[a >> M68K_PAGE_BITS]; return p ? *(const uint16_t *)(p + (a & (M68K_PAGE_MASK - 1))) : bus_read16(a & ~1u); }
M68K_CALL unsigned m68k_r32(unsigned a) { return m68k_r16(a) << 16 | m68k_r16((a + 2) & 0xFFFFFF); }
M68K_CALL void m68k_w8(unsigned a, unsigned v) { uint8_t *p = m68k_wr[a >> M68K_PAGE_BITS]; if (p) p[(a & M68K_PAGE_MASK) ^ 1] = (uint8_t)v; else bus_write8(a, v & 255); }
M68K_CALL void m68k_w16(unsigned a, unsigned v) { uint8_t *p = m68k_wr[a >> M68K_PAGE_BITS]; if (p) *(uint16_t *)(p + (a & (M68K_PAGE_MASK - 1))) = (uint16_t)v; else bus_write16(a & ~1u, v & 0xFFFF); }
M68K_CALL void m68k_w32(unsigned a, unsigned v) { m68k_w16(a, v >> 16); m68k_w16((a + 2) & 0xFFFFFF, v); }
#define m68k_read_memory_8 m68k_r8
#define m68k_read_memory_16 m68k_r16
#define m68k_read_memory_32 m68k_r32
#define m68k_read_immediate_16 m68k_r16
#define m68k_read_immediate_32 m68k_r32
#define m68k_read_pcrelative_8 m68k_r8
#define m68k_read_pcrelative_16 m68k_r16
#define m68k_read_pcrelative_32 m68k_r32
#define m68k_write_memory_8 m68k_w8
#define m68k_write_memory_16 m68k_w16
#define m68k_write_memory_32 m68k_w32
#endif
