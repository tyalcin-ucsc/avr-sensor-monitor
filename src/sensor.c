#include "sensor.h"

#include <math.h>

#define NTC_BETA 3950.0
#define KELVIN_25C 298.15

bool ntc_to_centi_c(uint16_t adc, int16_t *centi_c) {
    if (adc == 0 || adc >= 1023) return false; /* rail: open or short circuit */
    /* Voltage divider ratio -> thermistor resistance relative to R25,
     * then the Beta equation: 1/T = ln(R/R25)/B + 1/T25. */
    double ratio = 1.0 / (1023.0 / (double)adc - 1.0);
    double kelvin = 1.0 / (log(ratio) / NTC_BETA + 1.0 / KELVIN_25C);
    double celsius = kelvin - 273.15;
    if (celsius < -55.0 || celsius > 150.0) return false; /* outside the part's range */
    double scaled = celsius * 100.0;
    *centi_c = (int16_t)(scaled < 0 ? scaled - 0.5 : scaled + 0.5);
    return true;
}

void filter_init(Filter *f) {
    for (uint8_t i = 0; i < FILTER_WINDOW; i++) f->samples[i] = 0;
    f->sum = 0;
    f->next = 0;
    f->count = 0;
}

int16_t filter_add(Filter *f, int16_t sample) {
    if (f->count == FILTER_WINDOW) f->sum -= f->samples[f->next];
    else f->count++;
    f->samples[f->next] = sample;
    f->sum += sample;
    f->next = (uint8_t)((f->next + 1u) % FILTER_WINDOW);
    /* Round half away from zero. */
    int32_t half = f->count / 2;
    int32_t avg = f->sum >= 0 ? (f->sum + half) / f->count : (f->sum - half) / f->count;
    return (int16_t)avg;
}

void alarm_init(Alarm *a, int16_t high, int16_t low) {
    a->high = high;
    a->low = low;
    a->active = false;
}

bool alarm_set_limits(Alarm *a, int16_t high, int16_t low) {
    if (low >= high) return false;
    a->high = high;
    a->low = low;
    return true;
}

bool alarm_update(Alarm *a, int16_t value) {
    if (!a->active && value >= a->high) a->active = true;
    else if (a->active && value <= a->low) a->active = false;
    return a->active;
}

bool led_should_light(LedMode mode, bool alarm_active) {
    if (mode == LED_ON) return true;
    if (mode == LED_OFF) return false;
    return alarm_active;
}

uint8_t format_centi(int16_t centi, char *out) {
    uint8_t n = 0;
    int32_t v = centi;
    if (v < 0) {
        out[n++] = '-';
        v = -v;
    }
    int32_t whole = v / 100, frac = v % 100;
    char digits[6];
    uint8_t d = 0;
    do {
        digits[d++] = (char)('0' + whole % 10);
        whole /= 10;
    } while (whole > 0);
    while (d > 0) out[n++] = digits[--d];
    out[n++] = '.';
    out[n++] = (char)('0' + frac / 10);
    out[n++] = (char)('0' + frac % 10);
    out[n] = '\0';
    return n;
}
