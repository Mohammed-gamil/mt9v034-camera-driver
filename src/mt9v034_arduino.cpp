/**
 * @file mt9v034_arduino.cpp
 * @brief Arduino Wire (TwoWire) & GPIO HAL adapter implementation.
 */

#include "mt9v034_arduino.h"

static int arduino_i2c_write(void *user_ctx, uint8_t addr7,
                             const uint8_t *data, size_t len)
{
    mt9v034_arduino_ctx_t *ctx = (mt9v034_arduino_ctx_t *)user_ctx;
    if (ctx == NULL || ctx->wire == NULL || data == NULL || len == 0U) {
        return -1;
    }

    ctx->wire->beginTransmission(addr7);
    size_t written = ctx->wire->write(data, len);
    if (written != len) {
        (void)ctx->wire->endTransmission(true);
        return -1;
    }
    return (ctx->wire->endTransmission(true) == 0) ? 0 : -1;
}

static int arduino_i2c_write_read(void *user_ctx, uint8_t addr7,
                                  const uint8_t *tx, size_t tx_len,
                                  uint8_t *rx, size_t rx_len)
{
    mt9v034_arduino_ctx_t *ctx = (mt9v034_arduino_ctx_t *)user_ctx;
    if (ctx == NULL || ctx->wire == NULL || tx == NULL || rx == NULL ||
        tx_len == 0U || rx_len == 0U) {
        return -1;
    }

    ctx->wire->beginTransmission(addr7);
    if (ctx->wire->write(tx, tx_len) != tx_len) {
        (void)ctx->wire->endTransmission(true);
        return -1;
    }
    /* Issue repeated START (sendStop = false) per MT9V034 Figure 10 */
    if (ctx->wire->endTransmission(false) != 0) {
        return -1;
    }

    uint8_t got = ctx->wire->requestFrom((uint8_t)addr7, (uint8_t)rx_len,
                                         (uint8_t)true);
    if (got != rx_len) {
        while (ctx->wire->available() > 0) {
            (void)ctx->wire->read();
        }
        return -1;
    }
    for (size_t i = 0U; i < rx_len; i++) {
        int b = ctx->wire->read();
        if (b < 0) {
            return -1;
        }
        rx[i] = (uint8_t)b;
    }
    return 0;
}

static void arduino_set_reset_bar(void *user_ctx, bool high)
{
    mt9v034_arduino_ctx_t *ctx = (mt9v034_arduino_ctx_t *)user_ctx;
    if (ctx != NULL && ctx->reset_bar_pin >= 0) {
        digitalWrite((uint8_t)ctx->reset_bar_pin, high ? HIGH : LOW);
    }
}

static void arduino_set_standby(void *user_ctx, bool high)
{
    mt9v034_arduino_ctx_t *ctx = (mt9v034_arduino_ctx_t *)user_ctx;
    if (ctx != NULL && ctx->standby_pin >= 0) {
        digitalWrite((uint8_t)ctx->standby_pin, high ? HIGH : LOW);
    }
}

static void arduino_set_oe(void *user_ctx, bool high)
{
    mt9v034_arduino_ctx_t *ctx = (mt9v034_arduino_ctx_t *)user_ctx;
    if (ctx != NULL && ctx->oe_pin >= 0) {
        digitalWrite((uint8_t)ctx->oe_pin, high ? HIGH : LOW);
    }
}

static void arduino_set_exposure_pin(void *user_ctx, bool high)
{
    mt9v034_arduino_ctx_t *ctx = (mt9v034_arduino_ctx_t *)user_ctx;
    if (ctx != NULL && ctx->exposure_pin >= 0) {
        digitalWrite((uint8_t)ctx->exposure_pin, high ? HIGH : LOW);
    }
}

static void arduino_delay_us(void *user_ctx, uint32_t us)
{
    (void)user_ctx;
    while (us > 16000UL) {
        delay(16UL);
        us -= 16000UL;
    }
    if (us > 0UL) {
        delayMicroseconds((unsigned int)us);
    }
}

mt9v034_hal_t mt9v034_arduino_hal_init(mt9v034_arduino_ctx_t *ctx,
                                       TwoWire *wire,
                                       int8_t reset_bar_pin,
                                       int8_t standby_pin,
                                       int8_t oe_pin,
                                       int8_t exposure_pin)
{
    ctx->wire = wire;
    ctx->reset_bar_pin = reset_bar_pin;
    ctx->standby_pin = standby_pin;
    ctx->oe_pin = oe_pin;
    ctx->exposure_pin = exposure_pin;

    if (reset_bar_pin >= 0) {
        pinMode((uint8_t)reset_bar_pin, OUTPUT);
        digitalWrite((uint8_t)reset_bar_pin, HIGH);
    }
    if (standby_pin >= 0) {
        pinMode((uint8_t)standby_pin, OUTPUT);
        digitalWrite((uint8_t)standby_pin, LOW);
    }
    if (oe_pin >= 0) {
        pinMode((uint8_t)oe_pin, OUTPUT);
        digitalWrite((uint8_t)oe_pin, HIGH);
    }
    if (exposure_pin >= 0) {
        pinMode((uint8_t)exposure_pin, OUTPUT);
        digitalWrite((uint8_t)exposure_pin, LOW);
    }

    mt9v034_hal_t hal;
    memset(&hal, 0, sizeof(hal));
    hal.i2c_write = arduino_i2c_write;
    hal.i2c_write_read = arduino_i2c_write_read;
    hal.set_reset_bar = (reset_bar_pin >= 0) ? arduino_set_reset_bar : NULL;
    hal.set_standby = (standby_pin >= 0) ? arduino_set_standby : NULL;
    hal.set_oe = (oe_pin >= 0) ? arduino_set_oe : NULL;
    hal.set_exposure_pin = (exposure_pin >= 0) ? arduino_set_exposure_pin : NULL;
    hal.delay_us = arduino_delay_us;
    hal.user_ctx = ctx;
    return hal;
}

void mt9v034_arduino_print_status(Stream &out,
                                  const char *label,
                                  mt9v034_status_t st)
{
    out.print(label);
    out.print(F(": "));
    out.print(mt9v034_status_str(st));
    out.print(F(" ("));
    out.print((int)st);
    out.println(F(")"));
}
