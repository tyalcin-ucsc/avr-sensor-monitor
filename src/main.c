/*
 * Temperature monitor firmware for the ATmega328P (Arduino Uno), bare metal.
 *
 * Every `rate` ms the main loop samples an NTC thermistor on A0, converts it to
 * hundredths of a degree, smooths it with a moving average, updates a
 * hysteresis alarm that drives the LED on D13, and prints one line of CSV-style
 * telemetry. Commands arrive on the same serial port (see command.h). Between
 * events the CPU sleeps; the 1 ms timer interrupt wakes it. A watchdog resets
 * the chip if the loop ever stalls for a second, and the next boot reports it.
 */
#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/sleep.h>
#include <avr/wdt.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "board.h"
#include "command.h"
#include "sensor.h"
#include "uart.h"

#define BAUD 9600UL
#define LINE_MAX 40

/* MCUSR survives a reset and says why it happened. It must be read and the
 * watchdog stopped before main(): after a watchdog reset the watchdog stays
 * armed, and the startup code is slow enough to trigger it again. */
uint8_t reset_flags __attribute__((section(".noinit")));
void early_init(void) __attribute__((naked, used, section(".init3")));
void early_init(void) {
    reset_flags = MCUSR;
    MCUSR = 0;
    wdt_disable();
}

static uint16_t rate_ms = 1000;
static LedMode led_mode = LED_AUTO;
static Filter filter;
static Alarm alarm;
static int16_t last_avg;
static bool have_reading;

static void put_u32(uint32_t v) {
    char buf[11];
    ultoa(v, buf, 10);
    uart_puts(buf);
}

static void put_temp(int16_t centi) {
    char buf[8];
    format_centi(centi, buf);
    uart_puts(buf);
}

static const char *led_mode_name(LedMode m) {
    return m == LED_ON ? "on" : m == LED_OFF ? "off" : "auto";
}

static void sample(void) {
    uint16_t raw = adc_read_a0();
    int16_t centi;
    uart_puts("t=");
    put_u32(millis());
    uart_puts(" raw=");
    put_u32(raw);
    if (ntc_to_centi_c(raw, &centi)) {
        last_avg = filter_add(&filter, centi);
        have_reading = true;
        bool active = alarm_update(&alarm, last_avg);
        uart_puts(" temp=");
        put_temp(centi);
        uart_puts(" avg=");
        put_temp(last_avg);
        uart_puts(active ? " alarm=1" : " alarm=0");
    } else {
        /* An open or shorted sensor is treated as unsafe: raise the alarm. */
        alarm.active = true;
        uart_puts(" sensor=fault alarm=1");
    }
    uart_puts("\r\n");
    led_set(led_should_light(led_mode, alarm.active));
}

static void print_status(void) {
    uart_puts("status: avg=");
    if (have_reading) put_temp(last_avg);
    else uart_puts("none");
    uart_puts(" alarm=");
    uart_puts(alarm.active ? "1" : "0");
    uart_puts(" high=");
    put_temp(alarm.high);
    uart_puts(" low=");
    put_temp(alarm.low);
    uart_puts(" rate=");
    put_u32(rate_ms);
    uart_puts("ms led=");
    uart_puts(led_mode_name(led_mode));
    uart_puts(" rx_dropped=");
    put_u32(uart_rx_overflows());
    uart_puts("\r\n");
}

static void handle_line(const char *line) {
    Command c = command_parse(line);
    switch (c.kind) {
        case CMD_NONE:
            return;
        case CMD_HELP:
            uart_puts("commands: status | rate <ms> | alarm <high> <low> | led auto|on|off\r\n");
            return;
        case CMD_STATUS:
            print_status();
            return;
        case CMD_RATE:
            rate_ms = (uint16_t)c.a;
            break;
        case CMD_ALARM:
            alarm_set_limits(&alarm, (int16_t)(c.a * 100), (int16_t)(c.b * 100));
            if (have_reading) alarm_update(&alarm, last_avg);
            break;
        case CMD_LED:
            led_mode = (LedMode)c.a;
            led_set(led_should_light(led_mode, alarm.active));
            break;
        case CMD_ERROR:
            uart_puts("error: ");
            uart_puts(c.error);
            uart_puts("\r\n");
            return;
    }
    uart_puts("ok\r\n");
}

int main(void) {
    led_init();
    adc_init();
    clock_init();
    uart_init(BAUD);
    filter_init(&filter);
    alarm_init(&alarm, 3000, 2800); /* on at 30.00 C, off at 28.00 C */
    set_sleep_mode(SLEEP_MODE_IDLE);
    sei();
    wdt_enable(WDTO_1S);

    uart_puts("\r\nATmega328P temperature monitor\r\nboot: ");
    if (reset_flags & _BV(WDRF)) uart_puts("watchdog reset");
    else if (reset_flags & _BV(BORF)) uart_puts("brown-out reset");
    else if (reset_flags & _BV(EXTRF)) uart_puts("external reset");
    else uart_puts("power-on");
    uart_puts("\r\ntype help for commands\r\n");

    char line[LINE_MAX + 1];
    uint8_t len = 0;
    bool overlong = false;
    uint32_t next_sample = millis();

    for (;;) {
        wdt_reset();

        char ch;
        while (uart_getc(&ch)) {
            if (ch == '\r' || ch == '\n') {
                line[len] = '\0';
                if (overlong) uart_puts("error: line too long\r\n");
                else handle_line(line);
                len = 0;
                overlong = false;
            } else if (len < LINE_MAX) {
                line[len++] = ch;
            } else {
                overlong = true;
            }
        }

        /* Signed difference handles the counter wrapping after 49 days. */
        if ((int32_t)(millis() - next_sample) >= 0) {
            next_sample += rate_ms;
            sample();
        }

        /* Sleep until the next interrupt (the 1 ms tick or a serial byte). */
        cli();
        if (!uart_rx_pending()) {
            sleep_enable();
            sei();
            sleep_cpu();
            sleep_disable();
        }
        sei();
    }
}
