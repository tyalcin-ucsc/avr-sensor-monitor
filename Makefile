# Firmware for the ATmega328P (Arduino Uno) and host-side unit tests.

MCU      = atmega328p
F_CPU    = 16000000UL
AVR_CC   = avr-gcc
AVR_FLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -std=c11 -Os -Wall -Wextra -Werror \
            -ffunction-sections -fdata-sections -Wl,--gc-sections
FW_SRC   = src/main.c src/uart.c src/board.c src/ring.c src/sensor.c src/command.c

HOST_CC  ?= cc
HOST_FLAGS = -std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -Isrc \
             -fsanitize=address,undefined -fno-omit-frame-pointer
HOST_SRC = src/ring.c src/sensor.c src/command.c

all: firmware

firmware: build/firmware.hex

build/firmware.elf: $(FW_SRC) src/*.h | build
	$(AVR_CC) $(AVR_FLAGS) $(FW_SRC) -o $@ -lm
	avr-size --mcu=$(MCU) -C $@ 2>/dev/null || avr-size $@

build/firmware.hex: build/firmware.elf
	avr-objcopy -O ihex -R .eeprom $< $@

test: build/test
	./build/test

build/test: tests/test.c $(HOST_SRC) src/*.h | build
	$(HOST_CC) $(HOST_FLAGS) tests/test.c $(HOST_SRC) -o $@ -lm

build:
	mkdir -p build

clean:
	rm -rf build

.PHONY: all firmware test clean
