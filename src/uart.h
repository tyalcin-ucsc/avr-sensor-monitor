#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <stdint.h>

void uart_init(uint32_t baud);
void uart_putc(char c);
void uart_puts(const char *s);
bool uart_getc(char *c);          /* false when no byte is waiting */
bool uart_rx_pending(void);       /* a received byte is waiting */
uint8_t uart_rx_overflows(void);  /* bytes dropped because the RX queue was full */
void uart_flush(void);            /* wait until queued output has been sent */

#endif
