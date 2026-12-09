/* Host-side unit tests for the hardware-independent modules (run on a PC). */
#include <stdio.h>
#include <string.h>

#include "command.h"
#include "ring.h"
#include "sensor.h"

static int failures = 0, checks = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        checks++;                                                           \
        if (!(cond)) {                                                      \
            failures++;                                                     \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                   \
    } while (0)

static void test_ring(void) {
    Ring r;
    ring_init(&r);
    uint8_t b;
    CHECK(ring_empty(&r) && !ring_pop(&r, &b));
    int pushed = 0;
    while (ring_push(&r, (uint8_t)pushed)) pushed++;
    CHECK(pushed == (int)RING_SIZE - 1); /* one slot stays free */
    CHECK(ring_count(&r) == RING_SIZE - 1);
    int in_order = 1;
    for (int i = 0; i < pushed; i++) in_order &= ring_pop(&r, &b) && b == (uint8_t)i;
    CHECK(in_order);
    CHECK(ring_empty(&r));
    /* Wrap around the end of the buffer many times. */
    int ok = 1;
    for (int i = 0; i < 1000; i++) {
        ok &= ring_push(&r, (uint8_t)i) && ring_push(&r, (uint8_t)(i + 1));
        ok &= ring_pop(&r, &b) && b == (uint8_t)i;
        ok &= ring_pop(&r, &b) && b == (uint8_t)(i + 1);
    }
    CHECK(ok && ring_empty(&r));
}

static void test_ntc(void) {
    int16_t c;
    CHECK(!ntc_to_centi_c(0, &c));      /* shorted */
    CHECK(!ntc_to_centi_c(1023, &c));   /* open */
    CHECK(ntc_to_centi_c(512, &c));     /* divider midpoint = R25 = 25 C */
    CHECK(c >= 2490 && c <= 2510);
    /* In this circuit a higher reading means a colder sensor. */
    int16_t prev;
    int monotonic = ntc_to_centi_c(100, &prev);
    for (uint16_t adc = 101; adc <= 950 && monotonic; adc++) {
        int16_t now;
        monotonic = ntc_to_centi_c(adc, &now) && now <= prev;
        prev = now;
    }
    CHECK(monotonic);
    CHECK(!ntc_to_centi_c(1, &c) || c <= 15000); /* clamp to the part's range */
}

static void test_filter(void) {
    Filter f;
    filter_init(&f);
    CHECK(filter_add(&f, 1000) == 1000);
    CHECK(filter_add(&f, 2000) == 1500);
    for (int i = 0; i < 20; i++) filter_add(&f, 3000);
    CHECK(filter_add(&f, 3000) == 3000); /* old samples have left the window */
    filter_init(&f);
    CHECK(filter_add(&f, -101) == -101);
    CHECK(filter_add(&f, -100) == -101); /* -100.5 rounds away from zero */
}

static void test_alarm(void) {
    Alarm a;
    alarm_init(&a, 3000, 2800);
    CHECK(!alarm_update(&a, 2999));
    CHECK(alarm_update(&a, 3000));  /* on at the high limit */
    CHECK(alarm_update(&a, 2900));  /* stays on inside the band */
    CHECK(alarm_update(&a, 2999));
    CHECK(!alarm_update(&a, 2800)); /* off only at the low limit */
    CHECK(!alarm_update(&a, 2950)); /* stays off inside the band */
    CHECK(!alarm_set_limits(&a, 2000, 2000));
    CHECK(alarm_set_limits(&a, 2500, 2000));
    CHECK(alarm_update(&a, 2600));

    CHECK(led_should_light(LED_AUTO, true) && !led_should_light(LED_AUTO, false));
    CHECK(led_should_light(LED_ON, false) && !led_should_light(LED_OFF, true));
}

static void test_format(void) {
    char buf[12];
    format_centi(2341, buf);
    CHECK(strcmp(buf, "23.41") == 0);
    format_centi(5, buf);
    CHECK(strcmp(buf, "0.05") == 0);
    format_centi(-5, buf);
    CHECK(strcmp(buf, "-0.05") == 0);
    format_centi(-1234, buf);
    CHECK(strcmp(buf, "-12.34") == 0);
    CHECK(format_centi(32767, buf) == 6 && strcmp(buf, "327.67") == 0);
    format_centi(-32768, buf);
    CHECK(strcmp(buf, "-327.68") == 0);
}

static void test_commands(void) {
    Command c;
    CHECK(command_parse("").kind == CMD_NONE);
    CHECK(command_parse("   ").kind == CMD_NONE);
    CHECK(command_parse("help").kind == CMD_HELP);
    CHECK(command_parse("  STATUS ").kind == CMD_STATUS);
    CHECK(command_parse("statusx").kind == CMD_ERROR);
    CHECK(command_parse("status now").kind == CMD_ERROR);

    c = command_parse("rate 500");
    CHECK(c.kind == CMD_RATE && c.a == 500);
    CHECK(command_parse("rate 99").kind == CMD_ERROR);
    CHECK(command_parse("rate 10001").kind == CMD_ERROR);
    CHECK(command_parse("rate").kind == CMD_ERROR);
    CHECK(command_parse("rate 5x").kind == CMD_ERROR);
    CHECK(command_parse("rate 9999999999").kind == CMD_ERROR);

    c = command_parse("alarm 30 28");
    CHECK(c.kind == CMD_ALARM && c.a == 30 && c.b == 28);
    c = command_parse("ALARM -5 -10");
    CHECK(c.kind == CMD_ALARM && c.a == -5 && c.b == -10);
    CHECK(command_parse("alarm 28 30").kind == CMD_ERROR);
    CHECK(command_parse("alarm 30").kind == CMD_ERROR);
    CHECK(command_parse("alarm 200 10").kind == CMD_ERROR);

    c = command_parse("led on");
    CHECK(c.kind == CMD_LED && c.a == LED_ON);
    c = command_parse("LED  Auto");
    CHECK(c.kind == CMD_LED && c.a == LED_AUTO);
    CHECK(command_parse("led blink").kind == CMD_ERROR);
    c = command_parse("reboot");
    CHECK(c.kind == CMD_ERROR && c.error != NULL);
}

int main(void) {
    test_ring();
    test_ntc();
    test_filter();
    test_alarm();
    test_format();
    test_commands();
    if (failures) {
        fprintf(stderr, "%d of %d checks failed\n", failures, checks);
        return 1;
    }
    printf("all %d checks passed\n", checks);
    return 0;
}
