#ifndef HAL_H
#define HAL_H

#include <stdint.h>
#include <stdbool.h>

void     hal_init(void);
uint32_t hal_millis(void);
void     hal_delay_ms(uint32_t ms);

/* Averaged AD8307 outputs in mV */
void     hal_read_detectors(float *fwd_mV, float *ref_mV);

/* Shift the 16-bit relay word into the 74HC595 chain and latch it */
void     hal_set_relays(uint16_t word);

bool     hal_tune_button(void);
void     hal_leds(bool green, bool red);
void     hal_uart_write(const char *s);

#endif
