/* With RENAME, include before tlcs.c to build a second, renamed processor. Without RENAME, this header declares that processor. */
#ifdef RENAME
#define cpu9 slow_cpu9
#define rd_page slow_rd_page
#define wr_page slow_wr_page
#define irq_look slow_irq_look
#define cpu_cycles slow_cpu_cycles
#define cpu_end slow_cpu_end
#define io_rd slow_io_rd
#define io_wr slow_io_wr
#define io_page slow_io_page
#define io_swi1 slow_io_swi1
#define io_irq slow_io_irq
#define tlcs_reset slow_tlcs_reset
#define tlcs_run slow_tlcs_run
#define tlcs_interrupt slow_tlcs_interrupt
#define tlcs_rd32 slow_tlcs_rd32
#define tlcs_rd8 slow_tlcs_rd8
#define tlcs_rd16 slow_tlcs_rd16
#define tlcs_wr8 slow_tlcs_wr8
#define tlcs_wr16 slow_tlcs_wr16
#define tlcs_wr32 slow_tlcs_wr32
#define tlcs_count slow_tlcs_count
#define tlcs_unknown slow_tlcs_unknown
#define tlcs_unknown_at slow_tlcs_unknown_at
#else
extern tlcs_t slow_cpu9;
extern const uint8_t *slow_rd_page[PAGES];
extern uint8_t *slow_wr_page[PAGES], slow_irq_look;
extern int32_t slow_cpu_cycles, slow_cpu_end;
extern uint32_t tlcs_count, slow_tlcs_count;
void slow_tlcs_reset(void);
void slow_tlcs_run(void);
void slow_tlcs_interrupt(uint32_t vector, int level);
#endif
