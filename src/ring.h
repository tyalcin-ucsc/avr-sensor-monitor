#ifndef RING_H
#define RING_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Single-producer, single-consumer byte queue used between the UART interrupt
 * handlers and the main loop. The size is a power of two so indices wrap with a
 * mask; one slot stays empty to tell "full" from "empty". head is written only
 * by the producer and tail only by the consumer, and each is one byte, so no
 * lock is needed on an 8-bit CPU.
 */
#define RING_SIZE 64u
#define RING_MASK (RING_SIZE - 1u)

typedef struct {
    volatile uint8_t head; /* next slot to write */
    volatile uint8_t tail; /* next slot to read */
    uint8_t data[RING_SIZE];
} Ring;

void ring_init(Ring *r);
bool ring_push(Ring *r, uint8_t byte); /* false when full (byte dropped) */
bool ring_pop(Ring *r, uint8_t *byte); /* false when empty */
uint8_t ring_count(const Ring *r);
bool ring_empty(const Ring *r);

#endif
