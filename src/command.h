#ifndef COMMAND_H
#define COMMAND_H

#include <stdint.h>

/*
 * Line-based control protocol over the serial port:
 *   help                 list commands
 *   status               current reading, limits, rate and LED mode
 *   rate <ms>            sampling period, 100..10000 ms
 *   alarm <high> <low>   alarm limits in whole degrees C, low < high
 *   led auto|on|off      LED follows the alarm, or is forced on/off
 */
typedef enum {
    CMD_NONE,    /* empty line */
    CMD_HELP,
    CMD_STATUS,
    CMD_RATE,
    CMD_ALARM,
    CMD_LED,
    CMD_ERROR,   /* unknown command or bad argument; `error` says why */
} CommandKind;

typedef struct {
    CommandKind kind;
    int32_t a, b;      /* arguments: rate ms; alarm high, low; led mode */
    const char *error; /* static message for CMD_ERROR */
} Command;

#define RATE_MIN_MS 100
#define RATE_MAX_MS 10000

/* Parses one line (without the newline). Case-insensitive, extra spaces ok. */
Command command_parse(const char *line);

#endif
