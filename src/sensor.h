#ifndef SENSOR_H
#define SENSOR_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Hardware-independent signal processing for the temperature channel.
 * Temperatures are fixed-point hundredths of a degree Celsius (2341 = 23.41 C)
 * so the main loop never needs floating-point formatting.
 */

/* NTC thermistor module (10 kOhm, Beta 3950) read by a 10-bit ADC.
 * Returns false for a reading at either rail: an open or shorted sensor. */
bool ntc_to_centi_c(uint16_t adc, int16_t *centi_c);

/* Moving average over the last FILTER_WINDOW samples. */
#define FILTER_WINDOW 8u
typedef struct {
    int16_t samples[FILTER_WINDOW];
    int32_t sum;
    uint8_t next;
    uint8_t count;
} Filter;

void filter_init(Filter *f);
int16_t filter_add(Filter *f, int16_t sample); /* returns the new average */

/* Over-temperature alarm with hysteresis: turns on at or above `high`,
 * turns off only at or below `low`, so a noisy reading near one threshold
 * cannot make the alarm flicker. */
typedef enum { LED_AUTO = 0, LED_ON = 1, LED_OFF = 2 } LedMode;

typedef struct {
    int16_t high;
    int16_t low;
    bool active;
} Alarm;

void alarm_init(Alarm *a, int16_t high, int16_t low);
bool alarm_set_limits(Alarm *a, int16_t high, int16_t low); /* false if low >= high */
bool alarm_update(Alarm *a, int16_t value);                 /* returns active */
bool led_should_light(LedMode mode, bool alarm_active);

/* Writes "-12.34" style text for a centi-degree value. Returns length. */
uint8_t format_centi(int16_t centi, char *out);

#endif
