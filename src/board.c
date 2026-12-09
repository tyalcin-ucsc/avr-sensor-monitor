/* Timer, ADC and GPIO drivers for the ATmega328P, written against the registers. */
#include "board.h"

#include <avr/interrupt.h>
#include <avr/io.h>
#include <util/atomic.h>

static volatile uint32_t ticks_ms;

void clock_init(void) {
    /* 16 MHz / 64 = 250 kHz; compare match every 250 counts = 1 kHz. */
    TCCR1A = 0;
    TCCR1B = _BV(WGM12) | _BV(CS11) | _BV(CS10); /* CTC mode, prescaler 64 */
    OCR1A = 249;
    TIMSK1 = _BV(OCIE1A);
}

ISR(TIMER1_COMPA_vect) {
    ticks_ms++;
}

uint32_t millis(void) {
    uint32_t t;
    /* A 32-bit read takes several instructions on an 8-bit CPU; block the tick
     * interrupt so it cannot change the value halfway through. */
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { t = ticks_ms; }
    return t;
}

void adc_init(void) {
    ADMUX = _BV(REFS0);                                  /* AVcc reference, channel 0 (A0) */
    ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0); /* enable, 16 MHz / 128 = 125 kHz */
    DIDR0 = _BV(ADC0D);                                  /* disable the digital input buffer on A0 */
}

uint16_t adc_read_a0(void) {
    uint16_t sum = 0;
    for (uint8_t i = 0; i < 4; i++) {
        ADCSRA |= _BV(ADSC);
        while (ADCSRA & _BV(ADSC)) {
        }
        sum += ADC;
    }
    return (uint16_t)((sum + 2u) / 4u);
}

void led_init(void) {
    DDRB |= _BV(DDB5);
    PORTB &= (uint8_t)~_BV(PORTB5);
}

void led_set(bool on) {
    if (on) PORTB |= _BV(PORTB5);
    else PORTB &= (uint8_t)~_BV(PORTB5);
}
