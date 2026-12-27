/* The shim does not support sketches that access PORTx, DDRx or TCNTx directly. */
#ifndef AVR_IO_H
#define AVR_IO_H
#include <stdint.h>
#define TXLED0 ((void)0)
#define TXLED1 ((void)0)
#define RXLED0 ((void)0)
#define RXLED1 ((void)0)
/* ADC stub for sketches that use ADC noise as a random seed. */
static uint16_t ADC;
static uint8_t ADCSRA, ADMUX, ADCL, ADCH, ADCSRB;
#define ADSC 6
#define ADEN 7
#define REFS0 6
#define bit_is_set(sfr, b) ((sfr) & (1 << (b)))
#define bit_is_clear(sfr, b) (!((sfr) & (1 << (b))))
#define loop_until_bit_is_clear(sfr, b) ((void)0)
#endif
