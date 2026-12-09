#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

/* Timer1 in CTC mode raises a 1 ms tick. */
void clock_init(void);
uint32_t millis(void);

/* 10-bit ADC on A0 with AVcc reference; returns the average of 4 conversions. */
void adc_init(void);
uint16_t adc_read_a0(void);

/* Status LED on D13 (PB5). */
void led_init(void);
void led_set(bool on);

#endif
