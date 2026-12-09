# avr-sensor-monitor

Bare-metal temperature monitor firmware for the ATmega328P (the microcontroller on an
Arduino Uno), written in C against the chip's registers, without the Arduino core.

It samples an NTC thermistor through the ADC, smooths the reading with a fixed-point moving
average, drives an over-temperature alarm LED with hysteresis, streams telemetry over an
interrupt-driven UART, and accepts commands on the same serial port. Between events the CPU
sleeps; a watchdog resets the chip if the main loop ever stalls, and the next boot reports why
it restarted.

Output of the firmware booting in the simavr simulator in CI (the simulator has no sensor
attached, so its ADC reads 0 and the firmware reports a sensor fault and raises the alarm):

```
ATmega328P temperature monitor
boot: power-on
type help for commands
t=27 raw=0 sensor=fault alarm=1
t=1022 raw=0 sensor=fault alarm=1
t=2022 raw=0 sensor=fault alarm=1
```

**Size:** 6.2 KB of flash (19% of 32 KB) and 712 bytes of RAM (35% of 2 KB), built with
`avr-gcc -Os`.

## Hardware

| Signal | Pin | Notes |
|---|---|---|
| NTC thermistor module (10 kΩ, β = 3950) | A0 | 5 V divider; 10-bit ADC, AVcc reference |
| Alarm LED | D13 (PB5) | the Uno's on-board LED |
| Serial | D0/D1 (USART0) | 9600 baud, 8N1 |

The same circuit is described in `diagram.json` for the [Wokwi](https://wokwi.com) simulator.

## Design

- **UART driver** (`src/uart.c`): receive and transmit run from interrupts (`USART_RX`,
  `USART_UDRE`) through two lock-free single-producer/single-consumer ring buffers
  (`src/ring.c`), so the main loop never blocks on the serial port. Dropped input bytes are
  counted and reported by `status`.
- **Timekeeping** (`src/board.c`): Timer1 in CTC mode raises a 1 ms tick. The 32-bit
  millisecond counter is read inside an atomic block, because an 8-bit CPU reads it in several
  instructions and the interrupt could change it halfway. Sample scheduling uses a signed
  difference, so it keeps working when the counter wraps after 49 days.
- **ADC**: 125 kHz conversion clock (16 MHz / 128), four conversions averaged per sample, digital
  input buffer disabled on the analog pin.
- **Signal processing** (`src/sensor.c`): the Beta equation converts the divider reading to
  hundredths of a degree; readings at either rail are reported as an open or shorted sensor and
  raise the alarm (fail safe). An 8-sample moving average in integer arithmetic smooths the
  signal. The alarm turns on at the high limit and off only at the low limit, so noise near a
  threshold cannot make it flicker.
- **Power and reliability**: the CPU sleeps in idle mode between interrupts; the watchdog
  (1 s) resets the chip if the loop stalls. Reset flags are captured in `.init3`, before the C
  runtime starts, and the watchdog is stopped there so a watchdog reset cannot loop.
- **Commands** (`src/command.c`): a small line parser with range checks.

| Command | Effect |
|---|---|
| `status` | current average, alarm state, limits, rate, LED mode, dropped bytes |
| `rate <ms>` | sampling period, 100–10000 ms |
| `alarm <high> <low>` | alarm limits in °C, low below high |
| `led auto\|on\|off` | LED follows the alarm, or is forced |
| `help` | list commands |

## Build, test, simulate

```
make test        # host unit tests (ring buffer, conversion, filter, alarm, parser) with ASan/UBSan
make firmware    # needs avr-gcc and avr-libc; writes build/firmware.elf and .hex
simavr -m atmega328p -f 16000000 build/firmware.elf   # run the firmware in the simavr simulator
```

The hardware-independent modules are plain C and are tested on the host; the drivers touch
only the ATmega328P's registers. CI runs the unit tests with gcc and clang, cross-compiles the
firmware with avr-gcc, and boots it in simavr, checking the startup banner and that a
disconnected sensor (the simulator's ADC reads 0) is reported as a fault with the alarm raised.

To try it interactively, open the project in Wokwi for VS Code (it reads `wokwi.toml` and
`diagram.json`), start the simulation, drag the thermistor's temperature slider and type
commands into the serial monitor.

Flash it to a real Uno with `avrdude -p m328p -c arduino -P <port> -b 115200 -U flash:w:build/firmware.hex`.
