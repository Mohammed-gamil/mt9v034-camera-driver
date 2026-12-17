/**
 * @file mock_mt9v034_hal.h
 * @brief Behavioral MT9V034 sensor & I2C/GPIO HAL mock for unit testing.
 */

#ifndef MOCK_MT9V034_HAL_H
#define MOCK_MT9V034_HAL_H

#include "mt9v034.h"

typedef struct {
    uint8_t i2c_addr_7bit;
    uint16_t regs[256];

    /* Bytewise 8-bit staging latch */
    bool has_pending_msb;
    uint8_t pending_reg;
    uint8_t pending_msb;

    /* Simulated GPIO & power state */
    bool reset_bar_high;
    bool standby_high;
    bool oe_high;
    bool exposure_high;
    bool force_i2c_error;

    /* Call counters & timing telemetry */
    uint32_t i2c_write_calls;
    uint32_t i2c_read_calls;
    uint32_t reset_pulses;
    uint64_t total_delay_us;
} mock_mt9v034_t;

void mock_mt9v034_init(mock_mt9v034_t *mock,
                       uint8_t addr7,
                       uint16_t chip_version,
                       bool is_rgb_bayer);

mt9v034_hal_t mock_mt9v034_get_hal(mock_mt9v034_t *mock);

#endif /* MOCK_MT9V034_HAL_H */
