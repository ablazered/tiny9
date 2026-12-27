#ifndef T9_DBG_RX_H
#define T9_DBG_RX_H
#include <stdint.h>
void t9_dbg_rx_start(void);                 /* Call once, before the first command is expected. */
int t9_dbg_rx_getc(void);                   /* the next received byte, -1 when the ring is empty */
uint32_t t9_dbg_rx_overflows(void);         /* UART receive FIFO overflows since start (bytes lost before the task read them). */
uint32_t t9_dbg_rx_dropped(void);           /* Bytes lost because the ring was full. */
#endif
