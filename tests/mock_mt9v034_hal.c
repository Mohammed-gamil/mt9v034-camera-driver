/**
 * @file mock_mt9v034_hal.c
 * @brief Behavioral MT9V034 sensor & I2C/GPIO HAL mock implementation.
 */

#include "mock_mt9v034_hal.h"

#include <string.h>

static void load_power_on_defaults(mock_mt9v034_t *m,
                                   uint16_t chip_version,
                                   bool is_rgb_bayer)
{
    memset(m->regs, 0, sizeof(m->regs));

    m->regs[MT9V034_REG_CHIP_VERSION] = chip_version;
    m->regs[MT9V034_REG_CFA_ID] = is_rgb_bayer ? 0x0C04U : 0x0004U;

    /* Realistic defaults + non-zero unspecified bits to verify RMW safety. */
    m->regs[MT9V034_REG_CHIP_CONTROL] = 0x0388U; /* [9]=1 DPC ON, [8:3] reserved */
    m->regs[MT9V034_REG_RESERVED_20] = 0x01C1U;
    m->regs[MT9V034_REG_RESERVED_24] = 0x0010U;
    m->regs[MT9V034_REG_RESERVED_2B] = 0x0004U;
    m->regs[MT9V034_REG_ADC_VREF] = 0xA504U; /* Upper bits set to test RMW */
    m->regs[MT9V034_REG_RESERVED_2F] = 0x0004U;
    m->regs[MT9V034_REG_REG_LOCK] = MT9V034_LOCK_UNLOCK_ALL;

    m->regs[MT9V034_REG_COL_START_A] = 0x0004U;
    m->regs[MT9V034_REG_ROW_START_A] = 0x0004U;
    m->regs[MT9V034_REG_WIN_HEIGHT_A] = MT9V034_DEFAULT_HEIGHT;
    m->regs[MT9V034_REG_WIN_WIDTH_A] = MT9V034_DEFAULT_WIDTH;
    m->regs[MT9V034_REG_HBLANK_A] = MT9V034_DEFAULT_HBLANK;
    m->regs[MT9V034_REG_VBLANK_A] = MT9V034_DEFAULT_VBLANK;
    m->regs[MT9V034_REG_SW_CTRL_A] = MT9V034_SW_CTRL_AUTO_KNEE | 0x0064U;
    m->regs[MT9V034_REG_READ_MODE_A] = 0xFF00U; /* Upper bits set to test RMW */
    m->regs[MT9V034_REG_READ_MODE_B] = 0xFFC0U;
    m->regs[MT9V034_REG_HDR_COLOR_CTRL] = 0xEE00U;
    m->regs[MT9V034_REG_ADC_RES_CTRL] = 0x5454U; /* [9:8]=0, [1:0]=0 */
    m->regs[MT9V034_REG_ANALOG_GAIN_A] = 0x0010U;
    m->regs[MT9V034_REG_ANALOG_GAIN_B] = 0x0010U;
    m->regs[MT9V034_REG_RNC_CTRL_1] = 0xA8A8U; /* [9:8]=0, [1:0]=0 */
    m->regs[MT9V034_REG_PIXCLK_LV_CTRL] = 0x5500U;
    m->regs[MT9V034_REG_AEC_AGC_ENABLE] = 0xCC03U; /* [9:8]=0, [1:0]=3 */

    m->regs[MT9V034_REG_COL_START_B] = 0x0004U;
    m->regs[MT9V034_REG_ROW_START_B] = 0x0004U;
    m->regs[MT9V034_REG_WIN_HEIGHT_B] = MT9V034_DEFAULT_HEIGHT;
    m->regs[MT9V034_REG_WIN_WIDTH_B] = MT9V034_DEFAULT_WIDTH;
    m->regs[MT9V034_REG_HBLANK_B] = MT9V034_DEFAULT_HBLANK;
    m->regs[MT9V034_REG_VBLANK_B] = MT9V034_DEFAULT_VBLANK;

    m->regs[MT9V034_REG_BLC_STEP_SIZE] = 0x0002U;
    m->regs[MT9V034_REG_AGC_MAX_GAIN] = 0x0040U;
    m->regs[MT9V034_REG_CUR_AGC_GAIN] = 0x0018U; /* 1.5x */
    m->regs[MT9V034_REG_CUR_AEC_EXP] = 0x0100U;
    m->regs[MT9V034_REG_CUR_BIN] = 0x002AU;
}

static void commit_register(mock_mt9v034_t *m, uint8_t reg, uint16_t val)
{
    /* Read-only registers ignore writes. */
    if (reg == MT9V034_REG_CHIP_VERSION || reg == MT9V034_REG_CFA_ID ||
        reg == MT9V034_REG_BLC_FRAME_DARK_AVG || reg == MT9V034_REG_CUR_AGC_GAIN ||
        reg == MT9V034_REG_CUR_AEC_EXP || reg == MT9V034_REG_CUR_BIN) {
        return;
    }

    /* Hardware register lock enforcement (ACKs on bus, drops commit). */
    uint16_t lock = m->regs[MT9V034_REG_REG_LOCK];
    if (reg != MT9V034_REG_REG_LOCK) {
        if (lock == MT9V034_LOCK_ALL) {
            return;
        }
        if (lock == MT9V034_LOCK_READ_MODE &&
            (reg == MT9V034_REG_READ_MODE_A || reg == MT9V034_REG_READ_MODE_B)) {
            return;
        }
    }

    if (reg == MT9V034_REG_SOFT_RESET) {
        /* Self-clearing reset register. */
        if ((val & MT9V034_SOFT_RESET_LOGIC) != 0U) {
            uint16_t ver = m->regs[MT9V034_REG_CHIP_VERSION];
            uint16_t cfa = m->regs[MT9V034_REG_CFA_ID];
            load_power_on_defaults(m, ver, (cfa & 0x0E00U) == 0x0C00U);
        }
        m->regs[MT9V034_REG_SOFT_RESET] = 0U;
        return;
    }

    m->regs[reg] = val;
}

static int mock_i2c_write(void *ctx, uint8_t addr7, const uint8_t *data,
                          size_t len)
{
    mock_mt9v034_t *m = (mock_mt9v034_t *)ctx;
    m->i2c_write_calls++;
    if (m->force_i2c_error || addr7 != m->i2c_addr_7bit || m->standby_high) {
        return -1;
    }
    if (len == 3U) {
        uint16_t val = (uint16_t)(((uint16_t)data[1] << 8U) | data[2]);
        commit_register(m, data[0], val);
        m->has_pending_msb = false;
        return 0;
    }
    if (len == 2U) {
        if (data[0] == MT9V034_REG_BYTEWISE_ADDR && m->has_pending_msb) {
            uint16_t val = (uint16_t)(((uint16_t)m->pending_msb << 8U) | data[1]);
            commit_register(m, m->pending_reg, val);
            m->has_pending_msb = false;
        } else {
            m->pending_reg = data[0];
            m->pending_msb = data[1];
            m->has_pending_msb = true;
        }
        return 0;
    }
    return -1;
}

static int mock_i2c_write_read(void *ctx, uint8_t addr7,
                               const uint8_t *tx, size_t tx_len,
                               uint8_t *rx, size_t rx_len)
{
    mock_mt9v034_t *m = (mock_mt9v034_t *)ctx;
    m->i2c_read_calls++;
    if (m->force_i2c_error || addr7 != m->i2c_addr_7bit || m->standby_high) {
        return -1;
    }
    if (tx_len != 1U) {
        return -1;
    }
    if (rx_len == 2U) {
        uint16_t val = m->regs[tx[0]];
        rx[0] = (uint8_t)(val >> 8U);
        rx[1] = (uint8_t)(val & 0x00FFU);
        return 0;
    }
    if (rx_len == 1U) {
        if (tx[0] == MT9V034_REG_BYTEWISE_ADDR) {
            rx[0] = (uint8_t)(m->regs[m->pending_reg] & 0x00FFU);
        } else {
            m->pending_reg = tx[0];
            rx[0] = (uint8_t)(m->regs[tx[0]] >> 8U);
        }
        return 0;
    }
    return -1;
}

static void mock_set_reset_bar(void *ctx, bool high)
{
    mock_mt9v034_t *m = (mock_mt9v034_t *)ctx;
    if (m->reset_bar_high && !high) {
        m->reset_pulses++;
    }
    if (!high) {
        uint16_t ver = m->regs[MT9V034_REG_CHIP_VERSION];
        uint16_t cfa = m->regs[MT9V034_REG_CFA_ID];
        load_power_on_defaults(m, ver, (cfa & 0x0E00U) == 0x0C00U);
    }
    m->reset_bar_high = high;
}

static void mock_set_standby(void *ctx, bool high)
{
    mock_mt9v034_t *m = (mock_mt9v034_t *)ctx;
    m->standby_high = high;
}

static void mock_set_oe(void *ctx, bool high)
{
    mock_mt9v034_t *m = (mock_mt9v034_t *)ctx;
    m->oe_high = high;
}

static void mock_set_exposure_pin(void *ctx, bool high)
{
    mock_mt9v034_t *m = (mock_mt9v034_t *)ctx;
    m->exposure_high = high;
}

static void mock_delay_us(void *ctx, uint32_t us)
{
    mock_mt9v034_t *m = (mock_mt9v034_t *)ctx;
    m->total_delay_us += us;
}

void mock_mt9v034_init(mock_mt9v034_t *mock,
                       uint8_t addr7,
                       uint16_t chip_version,
                       bool is_rgb_bayer)
{
    memset(mock, 0, sizeof(*mock));
    mock->i2c_addr_7bit = addr7;
    mock->reset_bar_high = true;
    load_power_on_defaults(mock, chip_version, is_rgb_bayer);
}

mt9v034_hal_t mock_mt9v034_get_hal(mock_mt9v034_t *mock)
{
    mt9v034_hal_t hal = {
        .i2c_write = mock_i2c_write,
        .i2c_write_read = mock_i2c_write_read,
        .set_reset_bar = mock_set_reset_bar,
        .set_standby = mock_set_standby,
        .set_oe = mock_set_oe,
        .set_exposure_pin = mock_set_exposure_pin,
        .delay_us = mock_delay_us,
        .user_ctx = mock
    };
    return hal;
}
