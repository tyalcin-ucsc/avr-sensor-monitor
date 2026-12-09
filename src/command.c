#include "command.h"

#include <stdbool.h>
#include <stddef.h>

#include "sensor.h"

static const char *skip_spaces(const char *s) {
    while (*s == ' ' || *s == '\t') s++;
    return s;
}

static char lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

/* Matches a whole word at s (case-insensitive); returns the text after it. */
static const char *match_word(const char *s, const char *word) {
    while (*word) {
        if (lower(*s) != *word) return NULL;
        s++;
        word++;
    }
    if (*s != '\0' && *s != ' ' && *s != '\t') return NULL;
    return s;
}

/* Parses an optionally negative decimal integer word. */
static const char *parse_int(const char *s, int32_t *out) {
    s = skip_spaces(s);
    bool neg = false;
    if (*s == '-') {
        neg = true;
        s++;
    }
    if (*s < '0' || *s > '9') return NULL;
    int32_t v = 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        if (v > 100000) return NULL; /* far outside any valid argument */
        s++;
    }
    if (*s != '\0' && *s != ' ' && *s != '\t') return NULL;
    *out = neg ? -v : v;
    return s;
}

static Command error(const char *msg) {
    Command c = {CMD_ERROR, 0, 0, msg};
    return c;
}

static bool at_end(const char *s) {
    return *skip_spaces(s) == '\0';
}

Command command_parse(const char *line) {
    Command c = {CMD_NONE, 0, 0, NULL};
    const char *s = skip_spaces(line);
    const char *rest;
    if (*s == '\0') return c;

    if ((rest = match_word(s, "help")) && at_end(rest)) {
        c.kind = CMD_HELP;
        return c;
    }
    if ((rest = match_word(s, "status")) && at_end(rest)) {
        c.kind = CMD_STATUS;
        return c;
    }
    if ((rest = match_word(s, "rate"))) {
        rest = parse_int(rest, &c.a);
        if (!rest || !at_end(rest)) return error("usage: rate <ms>");
        if (c.a < RATE_MIN_MS || c.a > RATE_MAX_MS) return error("rate must be 100..10000 ms");
        c.kind = CMD_RATE;
        return c;
    }
    if ((rest = match_word(s, "alarm"))) {
        rest = parse_int(rest, &c.a);
        if (rest) rest = parse_int(rest, &c.b);
        if (!rest || !at_end(rest)) return error("usage: alarm <high> <low>");
        if (c.a < -40 || c.a > 125 || c.b < -40 || c.b > 125) return error("limits must be -40..125 C");
        if (c.b >= c.a) return error("low must be below high");
        c.kind = CMD_ALARM;
        return c;
    }
    if ((rest = match_word(s, "led"))) {
        rest = skip_spaces(rest);
        const char *end;
        if ((end = match_word(rest, "auto")) && at_end(end)) c.a = LED_AUTO;
        else if ((end = match_word(rest, "on")) && at_end(end)) c.a = LED_ON;
        else if ((end = match_word(rest, "off")) && at_end(end)) c.a = LED_OFF;
        else return error("usage: led auto|on|off");
        c.kind = CMD_LED;
        return c;
    }
    return error("unknown command; type help");
}
