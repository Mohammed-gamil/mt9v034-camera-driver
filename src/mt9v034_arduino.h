/**
 * @file mt9v034_arduino.h
 * @brief Arduino Wire (TwoWire) & GPIO HAL adapter for the MT9V034 C99 driver.
 *
 * Compatible with Arduino Uno/Mega (AVR), ESP32, RP2040, STM32duino, Teensy,
 * and SAMD boards. Use -1 for any optional GPIO pin not connected to the MCU.
 */

#ifndef MT9V034_ARDUINO_H
#define MT9V034_ARDUINO_H

#include <Arduino.h>
#include <Wire.h>

#include "mt9v034.h"

typedef struct {
    TwoWire *wire;
    int8_t reset_bar_pin; /* -1 if wired to external RC reset */
    int8_t standby_pin;   /* -1 if tied to DGND */
    int8_t oe_pin;        /* -1 if tied to VDD */
    int8_t exposure_pin;  /* -1 if unused (used in snapshot/slave modes) */
} mt9v034_arduino_ctx_t;

/**
 * Configure optional GPIO pins and populate an `mt9v034_hal_t` backed by
 * Arduino `Wire` and `delayMicroseconds()`.
 *
 * Note: `ctx` must remain alive for the lifetime of `dev` (e.g. static/global).
 */
mt9v034_hal_t mt9v034_arduino_hal_init(mt9v034_arduino_ctx_t *ctx,
                                       TwoWire *wire,
                                       int8_t reset_bar_pin,
                                       int8_t standby_pin,
                                       int8_t oe_pin,
                                       int8_t exposure_pin);

/**
 * Print human-readable MT9V034 status/error and halt or return status.
 */
void mt9v034_arduino_print_status(Stream &out,
                                  const char *label,
                                  mt9v034_status_t st);

#endif /* MT9V034_ARDUINO_H */
