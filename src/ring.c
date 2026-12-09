#include "ring.h"

void ring_init(Ring *r) {
    r->head = 0;
    r->tail = 0;
}

bool ring_push(Ring *r, uint8_t byte) {
    uint8_t next = (uint8_t)((r->head + 1u) & RING_MASK);
    if (next == r->tail) return false; /* full */
    r->data[r->head] = byte;
    r->head = next; /* publish only after the byte is stored */
    return true;
}

bool ring_pop(Ring *r, uint8_t *byte) {
    if (r->tail == r->head) return false; /* empty */
    *byte = r->data[r->tail];
    r->tail = (uint8_t)((r->tail + 1u) & RING_MASK);
    return true;
}

uint8_t ring_count(const Ring *r) {
    return (uint8_t)((r->head - r->tail) & RING_MASK);
}

bool ring_empty(const Ring *r) {
    return r->head == r->tail;
}
