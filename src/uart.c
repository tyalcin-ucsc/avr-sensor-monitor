/* Interrupt-driven UART0 driver for the ATmega328P (bare metal, no Arduino core). */
#include "uart.h"

#include <avr/interrupt.h>
#include <avr/io.h>

#include "ring.h"

static Ring rx, tx;
static volatile uint8_t rx_overflows;

void uart_init(uint32_t baud) {
    ring_init(&rx);
    ring_init(&tx);
    /* Double-speed mode halves the baud error at 16 MHz (9600 -> 0.2%). */
    uint16_t ubrr = (uint16_t)(F_CPU / (8UL * baud) - 1UL);
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)ubrr;
    UCSR0A = _BV(U2X0);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0) | _BV(RXCIE0); /* RX interrupt on; TX enabled on demand */
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);             /* 8 data bits, no parity, 1 stop bit */
}

/* A byte arrived: queue it for the main loop. */
ISR(USART_RX_vect) {
    uint8_t byte = UDR0;
    if (!ring_push(&rx, byte)) rx_overflows++;
}

/* The transmit register is empty: send the next queued byte, or stop. */
ISR(USART_UDRE_vect) {
    uint8_t byte;
    if (ring_pop(&tx, &byte)) UDR0 = byte;
    else UCSR0B &= (uint8_t)~_BV(UDRIE0);
}

void uart_putc(char c) {
    /* Wait for room; the UDRE interrupt keeps draining the queue meanwhile. */
    while (!ring_push(&tx, (uint8_t)c)) {
    }
    UCSR0B |= _BV(UDRIE0);
}

void uart_puts(const char *s) {
    while (*s) uart_putc(*s++);
}

bool uart_getc(char *c) {
    uint8_t byte;
    if (!ring_pop(&rx, &byte)) return false;
    *c = (char)byte;
    return true;
}

bool uart_rx_pending(void) {
    return !ring_empty(&rx);
}

uint8_t uart_rx_overflows(void) {
    return rx_overflows;
}

void uart_flush(void) {
    while (!ring_empty(&tx)) {
    }
}
