/**
 * @file mt9v034.c
 * @brief Portable C99 driver implementation for the onsemi MT9V034 image sensor.
 */

#include "mt9v034.h"

#include <string.h>

/* ============================================================================
 * Per-Context Register Lookup Table
 * ============================================================================ */

typedef struct {
    uint8_t col_start;
    uint8_t row_start;
    uint8_t win_height;
    uint8_t win_width;
    uint8_t hblank;
    uint8_t vblank;
    uint8_t sw1_coarse;
    uint8_t sw2_coarse;
    uint8_t sw_ctrl;
    uint8_t sw_total;
    uint8_t sw1_fine;
    uint8_t sw2_fine;
    uint8_t sw_total_fine;
    uint8_t read_mode;
    uint16_t read_mode_mask;
    uint8_t analog_gain;
    uint8_t v_step[4];
    uint16_t hdr_bit;
    uint16_t aec_bit;
    uint16_t agc_bit;
    uint8_t adc_res_shift;
    uint8_t rnc_shift;
    uint8_t tile_dgain_shift;
} mt9v034_ctx_regs_t;

static const mt9v034_ctx_regs_t s_ctx_regs[2] = {
    /* Context A */
    {
        .col_start = MT9V034_REG_COL_START_A,
        .row_start = MT9V034_REG_ROW_START_A,
        .win_height = MT9V034_REG_WIN_HEIGHT_A,
        .win_width = MT9V034_REG_WIN_WIDTH_A,
        .hblank = MT9V034_REG_HBLANK_A,
        .vblank = MT9V034_REG_VBLANK_A,
        .sw1_coarse = MT9V034_REG_SW1_COARSE_A,
        .sw2_coarse = MT9V034_REG_SW2_COARSE_A,
        .sw_ctrl = MT9V034_REG_SW_CTRL_A,
        .sw_total = MT9V034_REG_SW_TOTAL_A,
        .sw1_fine = MT9V034_REG_SW1_FINE_A,
        .sw2_fine = MT9V034_REG_SW2_FINE_A,
        .sw_total_fine = MT9V034_REG_SW_TOTAL_FINE_A,
        .read_mode = MT9V034_REG_READ_MODE_A,
        .read_mode_mask = MT9V034_READ_MODE_CTX_A_MASK,
        .analog_gain = MT9V034_REG_ANALOG_GAIN_A,
        .v_step = {
            MT9V034_REG_V1_CTRL_A, MT9V034_REG_V2_CTRL_A,
            MT9V034_REG_V3_CTRL_A, MT9V034_REG_V4_CTRL_A
        },
        .hdr_bit = MT9V034_HDR_ENABLE_A,
        .aec_bit = MT9V034_AEC_ENABLE_A,
        .agc_bit = MT9V034_AGC_ENABLE_A,
        .adc_res_shift = 0U,
        .rnc_shift = 0U,
        .tile_dgain_shift = 0U
    },
    /* Context B */
    {
        .col_start = MT9V034_REG_COL_START_B,
        .row_start = MT9V034_REG_ROW_START_B,
        .win_height = MT9V034_REG_WIN_HEIGHT_B,
        .win_width = MT9V034_REG_WIN_WIDTH_B,
        .hblank = MT9V034_REG_HBLANK_B,
        .vblank = MT9V034_REG_VBLANK_B,
        .sw1_coarse = MT9V034_REG_SW1_COARSE_B,
        .sw2_coarse = MT9V034_REG_SW2_COARSE_B,
        .sw_ctrl = MT9V034_REG_SW_CTRL_B,
        .sw_total = MT9V034_REG_SW_TOTAL_B,
        .sw1_fine = MT9V034_REG_SW1_FINE_B,
        .sw2_fine = MT9V034_REG_SW2_FINE_B,
        .sw_total_fine = MT9V034_REG_SW_TOTAL_FINE_B,
        .read_mode = MT9V034_REG_READ_MODE_B,
        .read_mode_mask = MT9V034_READ_MODE_CTX_B_MASK,
        .analog_gain = MT9V034_REG_ANALOG_GAIN_B,
        .v_step = {
            MT9V034_REG_V1_CTRL_B, MT9V034_REG_V2_CTRL_B,
            MT9V034_REG_V3_CTRL_B, MT9V034_REG_V4_CTRL_B
        },
        .hdr_bit = MT9V034_HDR_ENABLE_B,
        .aec_bit = MT9V034_AEC_ENABLE_B,
        .agc_bit = MT9V034_AGC_ENABLE_B,
        .adc_res_shift = 8U,
        .rnc_shift = 8U,
        .tile_dgain_shift = 8U
    }
};

/* ============================================================================
 * Internal Validation & Utility Helpers
 * ============================================================================ */

static mt9v034_status_t check_bus(const mt9v034_t *dev)
{
    if (dev == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    if (dev->hal.i2c_write == NULL || dev->hal.i2c_write_read == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    return MT9V034_OK;
}

static mt9v034_status_t check_ready(const mt9v034_t *dev)
{
    mt9v034_status_t st = check_bus(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (!dev->initialized) {
        return MT9V034_ERR_NOT_INITIALIZED;
    }
    return MT9V034_OK;
}

static mt9v034_status_t check_ctx(mt9v034_context_t ctx)
{
    if (ctx != MT9V034_CTX_A && ctx != MT9V034_CTX_B) {
        return MT9V034_ERR_INVALID_ARG;
    }
    return MT9V034_OK;
}

static bool is_valid_i2c_addr(uint8_t addr7)
{
    return (addr7 == MT9V034_I2C_ADDR7_00) ||
           (addr7 == MT9V034_I2C_ADDR7_01) ||
           (addr7 == MT9V034_I2C_ADDR7_10) ||
           (addr7 == MT9V034_I2C_ADDR7_11);
}

static void delay_us_safe(const mt9v034_t *dev, uint32_t us)
{
    if (dev != NULL && dev->hal.delay_us != NULL && us > 0U) {
        dev->hal.delay_us(dev->hal.user_ctx, us);
    }
}

static void delay_sysclks(const mt9v034_t *dev, uint32_t cycles)
{
    uint32_t hz = (dev->cfg.sysclk_hz > 0U) ? dev->cfg.sysclk_hz
                                           : MT9V034_SYSCLK_TYP_HZ;
    uint64_t us = ((uint64_t)cycles * 1000000ULL + (uint64_t)hz - 1ULL) / hz;
    if (us == 0ULL) {
        us = 1ULL;
    }
    delay_us_safe(dev, (uint32_t)us);
}

static uint16_t min_hblank_for_col_bin(mt9v034_binning_t col_bin)
{
    switch (col_bin) {
    case MT9V034_BIN_2X:
        return MT9V034_HBLANK_MIN_BIN2;
    case MT9V034_BIN_4X:
        return MT9V034_HBLANK_MIN_BIN4;
    case MT9V034_BIN_1X:
    default:
        return MT9V034_HBLANK_MIN_NORM;
    }
}

static mt9v034_lock_mode_t lock_key_to_mode(uint16_t key)
{
    if (key == MT9V034_LOCK_ALL) {
        return MT9V034_LOCK_FULL;
    }
    if (key == MT9V034_LOCK_READ_MODE) {
        return MT9V034_LOCK_READ_ONLY;
    }
    return MT9V034_LOCK_NONE;
}

static mt9v034_status_t check_vblank_vs_interlaced(mt9v034_t *dev,
                                                   uint16_t vblank)
{
    uint16_t chip_ctrl = 0U;
    mt9v034_status_t st = mt9v034_read_reg(dev, MT9V034_REG_CHIP_CONTROL,
                                           &chip_ctrl);
    if (st != MT9V034_OK) {
        return st;
    }
    if ((chip_ctrl & MT9V034_CHIP_CTRL_SCAN_MASK) != MT9V034_SCAN_PROGRESSIVE) {
        uint16_t field_blank = 0U;
        st = mt9v034_read_reg(dev, MT9V034_REG_FIELD_BLANKING, &field_blank);
        if (st != MT9V034_OK) {
            return st;
        }
        if ((int32_t)vblank - (int32_t)(field_blank & 0x00FFU) <
            (int32_t)MT9V034_VBLANK_MIN_ROWS) {
            return MT9V034_ERR_VBLANK_TOO_SMALL;
        }
    }
    return MT9V034_OK;
}

static mt9v034_status_t check_binning_allowed(mt9v034_t *dev,
                                              mt9v034_binning_t col_bin,
                                              mt9v034_binning_t row_bin)
{
    if (col_bin == MT9V034_BIN_1X && row_bin == MT9V034_BIN_1X) {
        return MT9V034_OK;
    }
    uint16_t chip_ctrl = 0U;
    mt9v034_status_t st = mt9v034_read_reg(dev, MT9V034_REG_CHIP_CONTROL,
                                           &chip_ctrl);
    if (st != MT9V034_OK) {
        return st;
    }
    if ((chip_ctrl & MT9V034_CHIP_CTRL_SCAN_MASK) != MT9V034_SCAN_PROGRESSIVE) {
        return MT9V034_ERR_INTERLACED_BINNING_CONFLICT;
    }
    return MT9V034_OK;
}

/* ============================================================================
 * Public Utility Functions
 * ============================================================================ */

void mt9v034_config_default(mt9v034_config_t *cfg)
{
    if (cfg == NULL) {
        return;
    }
    memset(cfg, 0, sizeof(*cfg));
    cfg->i2c_addr_7bit = MT9V034_I2C_ADDR7_00;
    cfg->sysclk_hz = MT9V034_SYSCLK_TYP_HZ;
    cfg->use_bytewise_i2c = false;
    cfg->perform_hw_reset = true;
    cfg->perform_soft_reset = false;
    cfg->apply_table8_tuning = true;
    cfg->parallel_mode = true;
    cfg->enable_aec = true;
    cfg->enable_agc = true;
    cfg->lock_read_mode_after_init = false;
    cfg->ctx_switch_mask = 0U;
}

const char *mt9v034_status_str(mt9v034_status_t status)
{
    switch (status) {
    case MT9V034_OK:
        return "OK";
    case MT9V034_ERR_NULL_PTR:
        return "Null pointer argument";
    case MT9V034_ERR_INVALID_ARG:
        return "Invalid argument";
    case MT9V034_ERR_IO:
        return "I2C bus I/O failure";
    case MT9V034_ERR_NOT_INITIALIZED:
        return "Driver not initialized";
    case MT9V034_ERR_LOCKED:
        return "Register write blocked by R0xFE lock";
    case MT9V034_ERR_STANDBY:
        return "Sensor is in STANDBY (I2C ignored)";
    case MT9V034_ERR_ROW_TIME_TOO_SHORT:
        return "Row time (W + HBlank < 704) or HBlank below minimum";
    case MT9V034_ERR_INTERLACED_BINNING_CONFLICT:
        return "Binning cannot be combined with interlaced scan mode";
    case MT9V034_ERR_RNC_REQUIRES_DARK_COLS:
        return "Row-noise correction requires R0x0D[7] (Show Dark Cols) = 1";
    case MT9V034_ERR_AEC_ACTIVE:
        return "Manual exposure blocked while AEC is enabled";
    case MT9V034_ERR_AGC_ACTIVE:
        return "Manual analog gain blocked while AGC is enabled";
    case MT9V034_ERR_VBLANK_TOO_SMALL:
        return "Vertical blanking below minimum (>= 4, or >= FieldBlank + 4)";
    case MT9V034_ERR_UNSUPPORTED:
        return "Unsupported operation or missing HAL/config capability";
    default:
        return "Unknown status";
    }
}

/* ============================================================================
 * Low-Level Register Access
 * ============================================================================ */

mt9v034_status_t mt9v034_read_reg(mt9v034_t *dev, uint8_t reg, uint16_t *val)
{
    mt9v034_status_t st = check_bus(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (val == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    if (dev->in_standby) {
        return MT9V034_ERR_STANDBY;
    }

    if (!dev->cfg.use_bytewise_i2c) {
        uint8_t rx[2] = {0U, 0U};
        if (dev->hal.i2c_write_read(dev->hal.user_ctx, dev->cfg.i2c_addr_7bit,
                                    &reg, 1U, rx, 2U) != 0) {
            return MT9V034_ERR_IO;
        }
        *val = (uint16_t)(((uint16_t)rx[0] << 8U) | (uint16_t)rx[1]);
    } else {
        uint8_t msb = 0U;
        uint8_t lsb = 0U;
        uint8_t bw_reg = MT9V034_REG_BYTEWISE_ADDR;
        if (dev->hal.i2c_write_read(dev->hal.user_ctx, dev->cfg.i2c_addr_7bit,
                                    &reg, 1U, &msb, 1U) != 0) {
            return MT9V034_ERR_IO;
        }
        if (dev->hal.i2c_write_read(dev->hal.user_ctx, dev->cfg.i2c_addr_7bit,
                                    &bw_reg, 1U, &lsb, 1U) != 0) {
            return MT9V034_ERR_IO;
        }
        *val = (uint16_t)(((uint16_t)msb << 8U) | (uint16_t)lsb);
    }

    return MT9V034_OK;
}

mt9v034_status_t mt9v034_write_reg(mt9v034_t *dev, uint8_t reg, uint16_t val)
{
    mt9v034_status_t st = check_bus(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (dev->in_standby) {
        return MT9V034_ERR_STANDBY;
    }

    /* Guard against silent write drops caused by R0xFE register lock. */
    if (reg != MT9V034_REG_REG_LOCK) {
        if (dev->lock_mode == MT9V034_LOCK_FULL) {
            return MT9V034_ERR_LOCKED;
        }
        if (dev->lock_mode == MT9V034_LOCK_READ_ONLY &&
            (reg == MT9V034_REG_READ_MODE_A || reg == MT9V034_REG_READ_MODE_B)) {
            return MT9V034_ERR_LOCKED;
        }
    }

    uint8_t msb = (uint8_t)(val >> 8U);
    uint8_t lsb = (uint8_t)(val & 0x00FFU);

    if (!dev->cfg.use_bytewise_i2c) {
        uint8_t tx[3] = { reg, msb, lsb };
        if (dev->hal.i2c_write(dev->hal.user_ctx, dev->cfg.i2c_addr_7bit,
                               tx, 3U) != 0) {
            return MT9V034_ERR_IO;
        }
    } else {
        uint8_t tx_hi[2] = { reg, msb };
        uint8_t tx_lo[2] = { MT9V034_REG_BYTEWISE_ADDR, lsb };
        if (dev->hal.i2c_write(dev->hal.user_ctx, dev->cfg.i2c_addr_7bit,
                               tx_hi, 2U) != 0) {
            return MT9V034_ERR_IO;
        }
        if (dev->hal.i2c_write(dev->hal.user_ctx, dev->cfg.i2c_addr_7bit,
                               tx_lo, 2U) != 0) {
            return MT9V034_ERR_IO;
        }
    }

    if (reg == MT9V034_REG_REG_LOCK) {
        dev->lock_mode = lock_key_to_mode(val);
    }

    return MT9V034_OK;
}

mt9v034_status_t mt9v034_update_reg(mt9v034_t *dev, uint8_t reg,
                                    uint16_t mask, uint16_t val)
{
    uint16_t cur = 0U;
    mt9v034_status_t st = mt9v034_read_reg(dev, reg, &cur);
    if (st != MT9V034_OK) {
        return st;
    }
    uint16_t next = (uint16_t)((cur & (uint16_t)(~mask)) | (val & mask));
    return mt9v034_write_reg(dev, reg, next);
}

/* ============================================================================
 * Initialization, Reset, Identification & Tuning
 * ============================================================================ */

mt9v034_status_t mt9v034_hardware_reset(mt9v034_t *dev)
{
    mt9v034_status_t st = check_bus(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (dev->hal.set_reset_bar == NULL) {
        return MT9V034_ERR_UNSUPPORTED;
    }

    /* Hold RESET_BAR LOW >= 750 ns (1 us minimum here) with SYSCLK running. */
    dev->hal.set_reset_bar(dev->hal.user_ctx, false);
    delay_us_safe(dev, 2U);
    dev->hal.set_reset_bar(dev->hal.user_ctx, true);

    /* Wait >= 20 SYSCLK cycles (>= 10 required for I2C, >= 20 before active). */
    delay_sysclks(dev, MT9V034_POST_RESET_SYSCLKS);

    dev->in_standby = false;
    dev->lock_mode = MT9V034_LOCK_NONE;
    dev->active_ctx = MT9V034_CTX_A;
    return MT9V034_OK;
}

mt9v034_status_t mt9v034_soft_reset(mt9v034_t *dev)
{
    mt9v034_status_t st = check_bus(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_SOFT_RESET,
                           MT9V034_SOFT_RESET_LOGIC);
    if (st != MT9V034_OK) {
        return st;
    }
    delay_sysclks(dev, MT9V034_POST_WAKE_SYSCLKS);
    return MT9V034_OK;
}

mt9v034_status_t mt9v034_reset_aec_agc(mt9v034_t *dev)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    return mt9v034_write_reg(dev, MT9V034_REG_SOFT_RESET,
                             MT9V034_SOFT_RESET_AEC_AGC);
}

mt9v034_status_t mt9v034_get_chip_version(mt9v034_t *dev, uint16_t *version)
{
    if (version == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    mt9v034_status_t st = mt9v034_read_reg(dev, MT9V034_REG_CHIP_VERSION,
                                           version);
    if (st == MT9V034_OK) {
        dev->chip_version = *version;
    }
    return st;
}

mt9v034_status_t mt9v034_get_cfa_type(mt9v034_t *dev, mt9v034_cfa_type_t *cfa)
{
    if (cfa == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    uint16_t raw = 0U;
    mt9v034_status_t st = mt9v034_read_reg(dev, MT9V034_REG_CFA_ID, &raw);
    if (st != MT9V034_OK) {
        return st;
    }

    uint16_t hi = (uint16_t)((raw & MT9V034_CFA_MASK_HI) >> MT9V034_CFA_SHIFT_HI);
    uint16_t lo = (uint16_t)(raw & MT9V034_CFA_MASK_LO);

    if (lo == MT9V034_CFA_LO_EXPECTED && hi == MT9V034_CFA_HI_RGB) {
        *cfa = MT9V034_CFA_RGB_BAYER;
    } else if (lo == MT9V034_CFA_LO_EXPECTED && hi == MT9V034_CFA_HI_MONO) {
        *cfa = MT9V034_CFA_MONOCHROME;
    } else {
        *cfa = MT9V034_CFA_UNKNOWN;
    }
    dev->cfa_type = *cfa;
    return MT9V034_OK;
}

mt9v034_status_t mt9v034_apply_recommended_tuning(mt9v034_t *dev,
                                                  bool short_exposure_fix)
{
    mt9v034_status_t st = check_bus(dev);
    if (st != MT9V034_OK) {
        return st;
    }

    const uint16_t r20_val = short_exposure_fix ? MT9V034_REC_VAL_20_SHORT
                                                : MT9V034_REC_VAL_20_HDR;

    st = mt9v034_write_reg(dev, MT9V034_REG_RESERVED_20, r20_val);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_RESERVED_13, MT9V034_REC_VAL_13);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_RESERVED_24, MT9V034_REC_VAL_24);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_RESERVED_2B, MT9V034_REC_VAL_2B);
    if (st != MT9V034_OK) {
        return st;
    }
    return mt9v034_write_reg(dev, MT9V034_REG_RESERVED_2F, MT9V034_REC_VAL_2F);
}

mt9v034_status_t mt9v034_init(mt9v034_t *dev,
                              const mt9v034_hal_t *hal,
                              const mt9v034_config_t *cfg)
{
    if (dev == NULL || hal == NULL || cfg == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    if (hal->i2c_write == NULL || hal->i2c_write_read == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    if (!is_valid_i2c_addr(cfg->i2c_addr_7bit)) {
        return MT9V034_ERR_INVALID_ARG;
    }
    if (cfg->sysclk_hz < MT9V034_SYSCLK_MIN_HZ ||
        cfg->sysclk_hz > MT9V034_SYSCLK_MAX_HZ) {
        return MT9V034_ERR_INVALID_ARG;
    }

    memset(dev, 0, sizeof(*dev));
    dev->hal = *hal;
    dev->cfg = *cfg;
    dev->active_ctx = MT9V034_CTX_A;
    dev->lock_mode = MT9V034_LOCK_NONE;

    /* Ensure STANDBY is LOW before probing if GPIO is provided. */
    if (dev->hal.set_standby != NULL) {
        dev->hal.set_standby(dev->hal.user_ctx, false);
        delay_sysclks(dev, MT9V034_POST_WAKE_SYSCLKS);
    }

    mt9v034_status_t st;
    if (cfg->perform_hw_reset && dev->hal.set_reset_bar != NULL) {
        st = mt9v034_hardware_reset(dev);
        if (st != MT9V034_OK) {
            return st;
        }
    }

    /* Step 2-3: Probe chip version & CFA type. */
    st = mt9v034_get_chip_version(dev, &dev->chip_version);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_get_cfa_type(dev, &dev->cfa_type);
    if (st != MT9V034_OK) {
        return st;
    }

    /* Step 4: Unlock registers if previously locked. */
    uint16_t lock_val = 0U;
    st = mt9v034_read_reg(dev, MT9V034_REG_REG_LOCK, &lock_val);
    if (st != MT9V034_OK) {
        return st;
    }
    if (lock_val != MT9V034_LOCK_UNLOCK_ALL) {
        st = mt9v034_write_reg(dev, MT9V034_REG_REG_LOCK,
                               MT9V034_LOCK_UNLOCK_ALL);
        if (st != MT9V034_OK) {
            return st;
        }
    }

    /* Step 5: Optional logic soft reset. */
    if (cfg->perform_soft_reset) {
        st = mt9v034_soft_reset(dev);
        if (st != MT9V034_OK) {
            return st;
        }
    }

    /* Step 6-10: Table 8 recommended reserved tuning registers. */
    if (cfg->apply_table8_tuning) {
        st = mt9v034_apply_recommended_tuning(dev, false);
        if (st != MT9V034_OK) {
            return st;
        }
    }

    dev->initialized = true;

    /* Step 11: Default Context A 752x480 @ 60 fps window. */
    const mt9v034_window_t default_win = {
        .col_start = MT9V034_COL_START_MIN,
        .row_start = MT9V034_ROW_START_MIN,
        .width = MT9V034_DEFAULT_WIDTH,
        .height = MT9V034_DEFAULT_HEIGHT,
        .hblank = MT9V034_DEFAULT_HBLANK,
        .vblank = MT9V034_DEFAULT_VBLANK
    };
    st = mt9v034_set_window(dev, MT9V034_CTX_A, &default_win);
    if (st != MT9V034_OK) {
        dev->initialized = false;
        return st;
    }

    /* Step 12: Set ADC VREF = 1.4 V (preserving upper bits via RMW). */
    st = mt9v034_set_adc_vref(dev, MT9V034_VREF_1_4V);
    if (st != MT9V034_OK) {
        dev->initialized = false;
        return st;
    }

    /* Step 13: Match R0x0F[1] Color bit to detected CFA for valid DPC. */
    st = mt9v034_set_color_mode(dev, dev->cfa_type == MT9V034_CFA_RGB_BAYER);
    if (st != MT9V034_OK) {
        dev->initialized = false;
        return st;
    }

    /* Step 17: Configure AEC/AGC for Context A. */
    st = mt9v034_set_aec_agc_enable(dev, MT9V034_CTX_A,
                                    cfg->enable_aec, cfg->enable_agc);
    if (st != MT9V034_OK) {
        dev->initialized = false;
        return st;
    }

    /* Step 18: Configure Parallel output interface if selected. */
    if (cfg->parallel_mode) {
        st = mt9v034_configure_parallel_mode(dev, true);
        if (st != MT9V034_OK) {
            dev->initialized = false;
            return st;
        }
    }

    /* Step 19-20: Optional Read Mode lock. */
    if (cfg->lock_read_mode_after_init) {
        st = mt9v034_set_register_lock(dev, MT9V034_LOCK_READ_ONLY);
        if (st != MT9V034_OK) {
            dev->initialized = false;
            return st;
        }
    }

    return MT9V034_OK;
}

/* ============================================================================
 * Windowing, Blanking, Scan Mode & Timing
 * ============================================================================ */

mt9v034_status_t mt9v034_set_window(mt9v034_t *dev,
                                    mt9v034_context_t ctx,
                                    const mt9v034_window_t *win)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (win == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }

    if (win->col_start < MT9V034_COL_START_MIN ||
        win->row_start < MT9V034_ROW_START_MIN ||
        win->width == 0U || win->width > MT9V034_ACTIVE_WIDTH_MAX ||
        win->height == 0U || win->height > MT9V034_ACTIVE_HEIGHT_MAX) {
        return MT9V034_ERR_INVALID_ARG;
    }

    const mt9v034_ctx_regs_t *r = &s_ctx_regs[ctx];
    uint16_t read_mode_reg = 0U;
    st = mt9v034_read_reg(dev, r->read_mode, &read_mode_reg);
    if (st != MT9V034_OK) {
        return st;
    }
    mt9v034_binning_t col_bin = (mt9v034_binning_t)(
        (read_mode_reg & MT9V034_READ_MODE_CBIN_MASK) >>
        MT9V034_READ_MODE_CBIN_SHIFT);

    uint16_t min_hb = min_hblank_for_col_bin(col_bin);
    if (win->hblank < min_hb ||
        ((uint32_t)win->width + (uint32_t)win->hblank) <
            MT9V034_ROW_TIME_MIN_CLK) {
        return MT9V034_ERR_ROW_TIME_TOO_SHORT;
    }

    if (win->vblank < MT9V034_VBLANK_MIN_ROWS) {
        return MT9V034_ERR_VBLANK_TOO_SMALL;
    }
    st = check_vblank_vs_interlaced(dev, win->vblank);
    if (st != MT9V034_OK) {
        return st;
    }

    st = mt9v034_write_reg(dev, r->col_start, win->col_start);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, r->row_start, win->row_start);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, r->win_height, win->height);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, r->win_width, win->width);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, r->hblank, win->hblank);
    if (st != MT9V034_OK) {
        return st;
    }
    return mt9v034_write_reg(dev, r->vblank, win->vblank);
}

mt9v034_status_t mt9v034_get_window(mt9v034_t *dev,
                                    mt9v034_context_t ctx,
                                    mt9v034_window_t *win)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (win == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }

    const mt9v034_ctx_regs_t *r = &s_ctx_regs[ctx];
    st = mt9v034_read_reg(dev, r->col_start, &win->col_start);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_read_reg(dev, r->row_start, &win->row_start);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_read_reg(dev, r->win_height, &win->height);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_read_reg(dev, r->win_width, &win->width);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_read_reg(dev, r->hblank, &win->hblank);
    if (st != MT9V034_OK) {
        return st;
    }
    return mt9v034_read_reg(dev, r->vblank, &win->vblank);
}

mt9v034_status_t mt9v034_compute_timing(const mt9v034_t *dev,
                                        const mt9v034_window_t *win,
                                        const mt9v034_exposure_t *exp,
                                        mt9v034_timing_info_t *info)
{
    if (dev == NULL || win == NULL || info == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    uint32_t sysclk = (dev->cfg.sysclk_hz > 0U) ? dev->cfg.sysclk_hz
                                                : MT9V034_SYSCLK_TYP_HZ;

    uint32_t row_clks = (uint32_t)win->width + (uint32_t)win->hblank;
    if (row_clks < MT9V034_ROW_TIME_MIN_CLK) {
        return MT9V034_ERR_ROW_TIME_TOO_SHORT;
    }

    uint32_t normal_vblank_clks = (uint32_t)win->vblank * row_clks + 4U;
    uint32_t frame_clks = normal_vblank_clks + (uint32_t)win->height * row_clks;
    bool long_ext = false;

    if (exp != NULL) {
        uint32_t int_clks = (uint32_t)exp->coarse_rows * row_clks +
                            (uint32_t)exp->fine_clocks;
        uint32_t limit_rows = ((uint32_t)win->height + (uint32_t)win->vblank > 2U)
                                  ? ((uint32_t)win->height + (uint32_t)win->vblank - 2U)
                                  : 0U;
        if (int_clks > limit_rows * row_clks) {
            /* Table 5: F' = (R0x0B + 2) * (A + Q) + R0xD5 + 4 */
            frame_clks = ((uint32_t)exp->coarse_rows + 2U) * row_clks +
                         (uint32_t)exp->fine_clocks + 4U;
            long_ext = true;
        }
    }

    info->row_time_clks = row_clks;
    info->row_time_ns = (uint32_t)(((uint64_t)row_clks * 1000000000ULL) / sysclk);
    info->frame_time_clks = frame_clks;
    info->frame_time_us = (uint32_t)(((uint64_t)frame_clks * 1000000ULL) / sysclk);
    info->fps_x100 = (frame_clks > 0U)
                         ? (uint32_t)(((uint64_t)sysclk * 100ULL) / frame_clks)
                         : 0U;
    info->long_integration_ext = long_ext;
    return MT9V034_OK;
}

mt9v034_status_t mt9v034_set_scan_mode(mt9v034_t *dev, mt9v034_scan_mode_t mode)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (mode != MT9V034_SCAN_MODE_PROGRESSIVE &&
        mode != MT9V034_SCAN_MODE_INTERLACED &&
        mode != MT9V034_SCAN_MODE_SINGLE_FIELD_MODE) {
        return MT9V034_ERR_INVALID_ARG;
    }

    if (mode != MT9V034_SCAN_MODE_PROGRESSIVE) {
        for (uint8_t c = 0U; c < 2U; c++) {
            uint16_t rm = 0U;
            st = mt9v034_read_reg(dev, s_ctx_regs[c].read_mode, &rm);
            if (st != MT9V034_OK) {
                return st;
            }
            if ((rm & (MT9V034_READ_MODE_CBIN_MASK |
                       MT9V034_READ_MODE_RBIN_MASK)) != 0U) {
                return MT9V034_ERR_INTERLACED_BINNING_CONFLICT;
            }
        }
        uint16_t vb = 0U;
        uint16_t fb = 0U;
        st = mt9v034_read_reg(dev, s_ctx_regs[dev->active_ctx].vblank, &vb);
        if (st != MT9V034_OK) {
            return st;
        }
        st = mt9v034_read_reg(dev, MT9V034_REG_FIELD_BLANKING, &fb);
        if (st != MT9V034_OK) {
            return st;
        }
        if ((int32_t)vb - (int32_t)(fb & 0x00FFU) <
            (int32_t)MT9V034_VBLANK_MIN_ROWS) {
            return MT9V034_ERR_VBLANK_TOO_SMALL;
        }
    }

    return mt9v034_update_reg(dev, MT9V034_REG_CHIP_CONTROL,
                              MT9V034_CHIP_CTRL_SCAN_MASK, (uint16_t)mode);
}

mt9v034_status_t mt9v034_set_field_blanking(mt9v034_t *dev,
                                            uint8_t field_blank_rows)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }

    uint16_t vb = 0U;
    st = mt9v034_read_reg(dev, s_ctx_regs[dev->active_ctx].vblank, &vb);
    if (st != MT9V034_OK) {
        return st;
    }
    if ((int32_t)vb - (int32_t)field_blank_rows <
        (int32_t)MT9V034_VBLANK_MIN_ROWS) {
        return MT9V034_ERR_VBLANK_TOO_SMALL;
    }

    return mt9v034_update_reg(dev, MT9V034_REG_FIELD_BLANKING, 0x00FFU,
                              (uint16_t)field_blank_rows);
}

mt9v034_status_t mt9v034_set_dpc_enable(mt9v034_t *dev, bool enable)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    return mt9v034_update_reg(dev, MT9V034_REG_CHIP_CONTROL,
                              MT9V034_CHIP_CTRL_DPC_EN,
                              enable ? MT9V034_CHIP_CTRL_DPC_EN : 0U);
}

/* ============================================================================
 * Read Mode (Binning, Flip, Dark Pixels)
 * ============================================================================ */

mt9v034_status_t mt9v034_set_read_mode(mt9v034_t *dev,
                                       mt9v034_context_t ctx,
                                       const mt9v034_read_mode_t *mode)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (mode == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    if ((uint8_t)mode->col_bin > MT9V034_BIN_4X ||
        (uint8_t)mode->row_bin > MT9V034_BIN_4X) {
        return MT9V034_ERR_INVALID_ARG;
    }
    if (ctx == MT9V034_CTX_B && (mode->show_dark_cols || mode->show_dark_rows)) {
        return MT9V034_ERR_UNSUPPORTED;
    }

    st = check_binning_allowed(dev, mode->col_bin, mode->row_bin);
    if (st != MT9V034_OK) {
        return st;
    }

    /* RNC requires R0x0D[7] (Show Dark Columns) = 1. */
    if (ctx == MT9V034_CTX_A && !mode->show_dark_cols) {
        uint16_t rnc = 0U;
        st = mt9v034_read_reg(dev, MT9V034_REG_RNC_CTRL_1, &rnc);
        if (st != MT9V034_OK) {
            return st;
        }
        if ((rnc & 0x0303U) != 0U) {
            return MT9V034_ERR_RNC_REQUIRES_DARK_COLS;
        }
    }

    /* Ensure current HBlank satisfies the selected column binning minimum. */
    const mt9v034_ctx_regs_t *r = &s_ctx_regs[ctx];
    uint16_t hblank = 0U;
    st = mt9v034_read_reg(dev, r->hblank, &hblank);
    if (st != MT9V034_OK) {
        return st;
    }
    if (hblank < min_hblank_for_col_bin(mode->col_bin)) {
        return MT9V034_ERR_ROW_TIME_TOO_SHORT;
    }

    uint16_t bits = 0U;
    if (ctx == MT9V034_CTX_A) {
        if (mode->show_dark_cols) {
            bits |= MT9V034_READ_MODE_DARK_COLS;
        }
        if (mode->show_dark_rows) {
            bits |= MT9V034_READ_MODE_DARK_ROWS;
        }
    }
    if (mode->col_flip) {
        bits |= MT9V034_READ_MODE_COL_FLIP;
    }
    if (mode->row_flip) {
        bits |= MT9V034_READ_MODE_ROW_FLIP;
    }
    bits |= (uint16_t)(((uint16_t)mode->col_bin << MT9V034_READ_MODE_CBIN_SHIFT) &
                       MT9V034_READ_MODE_CBIN_MASK);
    bits |= (uint16_t)(((uint16_t)mode->row_bin << MT9V034_READ_MODE_RBIN_SHIFT) &
                       MT9V034_READ_MODE_RBIN_MASK);

    return mt9v034_update_reg(dev, r->read_mode, r->read_mode_mask, bits);
}

mt9v034_status_t mt9v034_get_read_mode(mt9v034_t *dev,
                                       mt9v034_context_t ctx,
                                       mt9v034_read_mode_t *mode)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (mode == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }

    uint16_t val = 0U;
    st = mt9v034_read_reg(dev, s_ctx_regs[ctx].read_mode, &val);
    if (st != MT9V034_OK) {
        return st;
    }

    mode->show_dark_cols = (ctx == MT9V034_CTX_A) &&
                           ((val & MT9V034_READ_MODE_DARK_COLS) != 0U);
    mode->show_dark_rows = (ctx == MT9V034_CTX_A) &&
                           ((val & MT9V034_READ_MODE_DARK_ROWS) != 0U);
    mode->col_flip = (val & MT9V034_READ_MODE_COL_FLIP) != 0U;
    mode->row_flip = (val & MT9V034_READ_MODE_ROW_FLIP) != 0U;
    mode->col_bin = (mt9v034_binning_t)(
        (val & MT9V034_READ_MODE_CBIN_MASK) >> MT9V034_READ_MODE_CBIN_SHIFT);
    mode->row_bin = (mt9v034_binning_t)(
        (val & MT9V034_READ_MODE_RBIN_MASK) >> MT9V034_READ_MODE_RBIN_SHIFT);
    return MT9V034_OK;
}

/* ============================================================================
 * Exposure & Analog Gain
 * ============================================================================ */

mt9v034_status_t mt9v034_set_aec_agc_enable(mt9v034_t *dev,
                                            mt9v034_context_t ctx,
                                            bool aec_enable,
                                            bool agc_enable)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }

    const mt9v034_ctx_regs_t *r = &s_ctx_regs[ctx];
    uint16_t mask = (uint16_t)(r->aec_bit | r->agc_bit);
    uint16_t val = 0U;
    if (aec_enable) {
        val |= r->aec_bit;
    }
    if (agc_enable) {
        val |= r->agc_bit;
    }
    return mt9v034_update_reg(dev, MT9V034_REG_AEC_AGC_ENABLE, mask, val);
}

mt9v034_status_t mt9v034_set_manual_exposure(mt9v034_t *dev,
                                             mt9v034_context_t ctx,
                                             const mt9v034_exposure_t *exp)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (exp == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }

    const mt9v034_ctx_regs_t *r = &s_ctx_regs[ctx];
    uint16_t aec_agc = 0U;
    st = mt9v034_read_reg(dev, MT9V034_REG_AEC_AGC_ENABLE, &aec_agc);
    if (st != MT9V034_OK) {
        return st;
    }
    if ((aec_agc & r->aec_bit) != 0U) {
        return MT9V034_ERR_AEC_ACTIVE;
    }

    uint16_t width = 0U;
    uint16_t hblank = 0U;
    st = mt9v034_read_reg(dev, r->win_width, &width);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_read_reg(dev, r->hblank, &hblank);
    if (st != MT9V034_OK) {
        return st;
    }
    uint32_t row_time = (uint32_t)width + (uint32_t)hblank;
    if ((uint32_t)exp->fine_clocks > row_time ||
        exp->fine_clocks > MT9V034_FINE_SHUTTER_MAX) {
        return MT9V034_ERR_INVALID_ARG;
    }

    /* Table 8 note: R0x20 must be 0x01C7 if coarse==0 && fine<456. */
    if (dev->cfg.apply_table8_tuning) {
        uint16_t r20 = (exp->coarse_rows == 0U && exp->fine_clocks < 456U)
                           ? MT9V034_REC_VAL_20_SHORT
                           : MT9V034_REC_VAL_20_HDR;
        st = mt9v034_write_reg(dev, MT9V034_REG_RESERVED_20, r20);
        if (st != MT9V034_OK) {
            return st;
        }
    }

    st = mt9v034_write_reg(dev, r->sw_total, exp->coarse_rows);
    if (st != MT9V034_OK) {
        return st;
    }
    return mt9v034_write_reg(dev, r->sw_total_fine, exp->fine_clocks);
}

mt9v034_status_t mt9v034_set_manual_exposure_us(mt9v034_t *dev,
                                                mt9v034_context_t ctx,
                                                uint32_t exposure_us,
                                                mt9v034_exposure_t *applied)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }

    const mt9v034_ctx_regs_t *r = &s_ctx_regs[ctx];
    uint16_t width = 0U;
    uint16_t hblank = 0U;
    st = mt9v034_read_reg(dev, r->win_width, &width);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_read_reg(dev, r->hblank, &hblank);
    if (st != MT9V034_OK) {
        return st;
    }

    uint32_t row_time = (uint32_t)width + (uint32_t)hblank;
    if (row_time == 0U) {
        return MT9V034_ERR_ROW_TIME_TOO_SHORT;
    }

    uint64_t total_clks = ((uint64_t)exposure_us * dev->cfg.sysclk_hz + 500000ULL) /
                          1000000ULL;
    uint64_t coarse = total_clks / row_time;
    uint64_t fine = total_clks % row_time;

    if (fine > MT9V034_FINE_SHUTTER_MAX) {
        fine = MT9V034_FINE_SHUTTER_MAX;
    }
    if (coarse > 0xFFFFULL) {
        coarse = 0xFFFFULL;
    }

    mt9v034_exposure_t exp = {
        .coarse_rows = (uint16_t)coarse,
        .fine_clocks = (uint16_t)fine
    };
    st = mt9v034_set_manual_exposure(dev, ctx, &exp);
    if (st == MT9V034_OK && applied != NULL) {
        *applied = exp;
    }
    return st;
}

mt9v034_status_t mt9v034_set_manual_analog_gain(mt9v034_t *dev,
                                                mt9v034_context_t ctx,
                                                uint16_t gain_reg_val)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (gain_reg_val < MT9V034_ANALOG_GAIN_MIN ||
        gain_reg_val > MT9V034_ANALOG_GAIN_MAX) {
        return MT9V034_ERR_INVALID_ARG;
    }

    const mt9v034_ctx_regs_t *r = &s_ctx_regs[ctx];
    uint16_t aec_agc = 0U;
    st = mt9v034_read_reg(dev, MT9V034_REG_AEC_AGC_ENABLE, &aec_agc);
    if (st != MT9V034_OK) {
        return st;
    }
    if ((aec_agc & r->agc_bit) != 0U) {
        return MT9V034_ERR_AGC_ACTIVE;
    }

    return mt9v034_update_reg(dev, r->analog_gain, MT9V034_ANALOG_GAIN_MASK,
                              gain_reg_val);
}

mt9v034_status_t mt9v034_set_manual_analog_gain_x1000(mt9v034_t *dev,
                                                      mt9v034_context_t ctx,
                                                      uint16_t gain_x1000,
                                                      uint16_t *applied_reg)
{
    if (gain_x1000 < 1000U || gain_x1000 > 4000U) {
        return MT9V034_ERR_INVALID_ARG;
    }
    uint16_t reg = mt9v034_gain_x1000_to_reg(gain_x1000);
    mt9v034_status_t st = mt9v034_set_manual_analog_gain(dev, ctx, reg);
    if (st == MT9V034_OK && applied_reg != NULL) {
        *applied_reg = reg;
    }
    return st;
}

mt9v034_status_t mt9v034_configure_aec_agc(mt9v034_t *dev,
                                           mt9v034_context_t ctx,
                                           const mt9v034_aec_agc_cfg_t *cfg)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (cfg == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    if (cfg->min_exp_rows > cfg->max_exp_rows) {
        return MT9V034_ERR_INVALID_ARG;
    }
    if ((cfg->max_gain_reg & 0x003FU) < MT9V034_ANALOG_GAIN_MIN) {
        return MT9V034_ERR_INVALID_ARG;
    }

    st = mt9v034_write_reg(dev, MT9V034_REG_AEC_DESIRED_BIN, cfg->desired_bin);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_AEC_EXP_SKIP, cfg->exp_skip);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_AEC_EXP_LPF, cfg->exp_lpf);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_AGC_GAIN_SKIP, cfg->gain_skip);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_AGC_MAX_GAIN, cfg->max_gain_reg);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_AEC_MIN_EXP, cfg->min_exp_rows);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_AEC_MAX_EXP, cfg->max_exp_rows);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_HIST_PX_COUNT, cfg->hist_pixel_cnt);
    if (st != MT9V034_OK) {
        return st;
    }
    return mt9v034_set_aec_agc_enable(dev, ctx, cfg->aec_enable, cfg->agc_enable);
}

mt9v034_status_t mt9v034_read_aec_agc_status(mt9v034_t *dev,
                                             mt9v034_aec_agc_status_t *status)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (status == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }

    st = mt9v034_read_reg(dev, MT9V034_REG_CUR_AGC_GAIN,
                          &status->cur_agc_gain_reg);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_read_reg(dev, MT9V034_REG_CUR_AEC_EXP,
                          &status->cur_aec_exp_rows);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_read_reg(dev, MT9V034_REG_CUR_BIN, &status->cur_bin);
    if (st != MT9V034_OK) {
        return st;
    }

    uint16_t raw_gain = (uint16_t)(status->cur_agc_gain_reg & 0x003FU);
    status->cur_agc_gain_x1000 = (uint16_t)(((uint32_t)raw_gain * 1000U) / 16U);
    return MT9V034_OK;
}

/* ============================================================================
 * HDR, Color Bit & ADC Controls
 * ============================================================================ */

mt9v034_status_t mt9v034_set_hdr_enable(mt9v034_t *dev,
                                        mt9v034_context_t ctx,
                                        bool enable)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }

    const uint16_t bit = s_ctx_regs[ctx].hdr_bit;
    return mt9v034_update_reg(dev, MT9V034_REG_HDR_COLOR_CTRL, bit,
                              enable ? bit : 0U);
}

mt9v034_status_t mt9v034_configure_hdr(mt9v034_t *dev,
                                       mt9v034_context_t ctx,
                                       const mt9v034_hdr_cfg_t *hdr)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (hdr == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    if (hdr->fine_sw1 > MT9V034_FINE_SHUTTER_MAX ||
        hdr->fine_sw2 > MT9V034_FINE_SHUTTER_MAX) {
        return MT9V034_ERR_INVALID_ARG;
    }

    const mt9v034_ctx_regs_t *r = &s_ctx_regs[ctx];

    /* Apply V1-V4 HDR gate step voltages (bits [5:0] via RMW). */
    for (uint8_t i = 0U; i < 4U; i++) {
        st = mt9v034_update_reg(dev, r->v_step[i], MT9V034_HDR_VSTEP_MASK,
                                (uint16_t)(hdr->v_step[i] & MT9V034_HDR_VSTEP_MASK));
        if (st != MT9V034_OK) {
            return st;
        }
    }

    uint16_t sw_ctrl = (uint16_t)(
        ((uint16_t)(hdr->t3_exponent & 0x0FU) << MT9V034_SW_CTRL_T3_EXP_SHIFT) |
        ((uint16_t)(hdr->t2_exponent & 0x0FU) << MT9V034_SW_CTRL_T2_EXP_SHIFT));
    if (hdr->auto_knee) {
        sw_ctrl |= MT9V034_SW_CTRL_AUTO_KNEE;
    }
    st = mt9v034_update_reg(dev, r->sw_ctrl,
                            (uint16_t)(MT9V034_SW_CTRL_AUTO_KNEE |
                                       MT9V034_SW_CTRL_T3_EXP_MASK |
                                       MT9V034_SW_CTRL_T2_EXP_MASK),
                            sw_ctrl);
    if (st != MT9V034_OK) {
        return st;
    }

    if (!hdr->auto_knee) {
        uint16_t width = 0U;
        uint16_t hblank = 0U;
        st = mt9v034_read_reg(dev, r->win_width, &width);
        if (st != MT9V034_OK) {
            return st;
        }
        st = mt9v034_read_reg(dev, r->hblank, &hblank);
        if (st != MT9V034_OK) {
            return st;
        }
        uint32_t row_time = (uint32_t)width + (uint32_t)hblank;
        if ((uint32_t)hdr->fine_sw1 > row_time ||
            (uint32_t)hdr->fine_sw2 > row_time) {
            return MT9V034_ERR_INVALID_ARG;
        }

        st = mt9v034_write_reg(dev, r->sw1_coarse, hdr->coarse_sw1);
        if (st != MT9V034_OK) {
            return st;
        }
        st = mt9v034_write_reg(dev, r->sw2_coarse, hdr->coarse_sw2);
        if (st != MT9V034_OK) {
            return st;
        }
        st = mt9v034_write_reg(dev, r->sw1_fine, hdr->fine_sw1);
        if (st != MT9V034_OK) {
            return st;
        }
        st = mt9v034_write_reg(dev, r->sw2_fine, hdr->fine_sw2);
        if (st != MT9V034_OK) {
            return st;
        }
    }

    return mt9v034_set_hdr_enable(dev, ctx, hdr->enable);
}

mt9v034_status_t mt9v034_set_color_mode(mt9v034_t *dev, bool is_rgb_bayer)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    return mt9v034_update_reg(dev, MT9V034_REG_HDR_COLOR_CTRL,
                              MT9V034_COLOR_MODE_EN,
                              is_rgb_bayer ? MT9V034_COLOR_MODE_EN : 0U);
}

mt9v034_status_t mt9v034_set_adc_vref(mt9v034_t *dev, mt9v034_adc_vref_t vref)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if ((uint8_t)vref > MT9V034_VREF_2_1V) {
        return MT9V034_ERR_INVALID_ARG;
    }
    /* Upper bits of R0x2C MUST be preserved! */
    return mt9v034_update_reg(dev, MT9V034_REG_ADC_VREF,
                              MT9V034_ADC_VREF_MASK, (uint16_t)vref);
}

mt9v034_status_t mt9v034_set_adc_res_bits(mt9v034_t *dev,
                                          mt9v034_context_t ctx,
                                          uint8_t mode_2bits)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (mode_2bits > 3U) {
        return MT9V034_ERR_INVALID_ARG;
    }
    const uint8_t shift = s_ctx_regs[ctx].adc_res_shift;
    return mt9v034_update_reg(dev, MT9V034_REG_ADC_RES_CTRL,
                              (uint16_t)(0x0003U << shift),
                              (uint16_t)((uint16_t)mode_2bits << shift));
}

/* ============================================================================
 * Black Level Calibration, RNC & Tiled Digital Gain
 * ============================================================================ */

mt9v034_status_t mt9v034_configure_blc(mt9v034_t *dev,
                                       const mt9v034_blc_cfg_t *blc)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (blc == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    if (blc->temporal_lpf > 7U || blc->manual_calib == -128) {
        return MT9V034_ERR_INVALID_ARG;
    }

    st = mt9v034_write_reg(dev, MT9V034_REG_BLC_DARK_THRESH, blc->dark_thresh);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_write_reg(dev, MT9V034_REG_BLC_STEP_SIZE, blc->step_size);
    if (st != MT9V034_OK) {
        return st;
    }
    if (blc->manual_override) {
        uint16_t raw = (uint16_t)((uint8_t)blc->manual_calib);
        st = mt9v034_write_reg(dev, MT9V034_REG_BLC_CALIB_VAL, raw);
        if (st != MT9V034_OK) {
            return st;
        }
    }

    uint16_t ctrl = (uint16_t)(((uint16_t)blc->temporal_lpf <<
                                MT9V034_BLC_CTRL_LPF_SHIFT) &
                               MT9V034_BLC_CTRL_LPF_MASK);
    if (blc->manual_override) {
        ctrl |= MT9V034_BLC_CTRL_MANUAL;
    }
    return mt9v034_update_reg(dev, MT9V034_REG_BLC_CTRL,
                              (uint16_t)(MT9V034_BLC_CTRL_LPF_MASK |
                                         MT9V034_BLC_CTRL_MANUAL),
                              ctrl);
}

mt9v034_status_t mt9v034_read_blc_status(mt9v034_t *dev,
                                         mt9v034_blc_status_t *status)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (status == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }

    uint16_t raw_cal = 0U;
    st = mt9v034_read_reg(dev, MT9V034_REG_BLC_FRAME_DARK_AVG,
                          &status->frame_dark_avg);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_read_reg(dev, MT9V034_REG_BLC_CALIB_VAL, &raw_cal);
    if (st != MT9V034_OK) {
        return st;
    }

    status->calib_val = (int8_t)(raw_cal & 0x00FFU);
    status->offset_uv = (int32_t)status->calib_val * 250;
    return MT9V034_OK;
}

mt9v034_status_t mt9v034_set_rnc_enable(mt9v034_t *dev,
                                        mt9v034_context_t ctx,
                                        bool enable)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }

    if (enable) {
        /* R0x0D[7] (Show Dark Columns) must be 1 whenever RNC=1. */
        uint16_t r0d = 0U;
        st = mt9v034_read_reg(dev, MT9V034_REG_READ_MODE_A, &r0d);
        if (st != MT9V034_OK) {
            return st;
        }
        if ((r0d & MT9V034_READ_MODE_DARK_COLS) == 0U) {
            return MT9V034_ERR_RNC_REQUIRES_DARK_COLS;
        }
    }

    const uint8_t shift = s_ctx_regs[ctx].rnc_shift;
    return mt9v034_update_reg(dev, MT9V034_REG_RNC_CTRL_1,
                              (uint16_t)(0x0003U << shift),
                              enable ? (uint16_t)(0x0001U << shift) : 0U);
}

mt9v034_status_t mt9v034_set_row_noise_constant(mt9v034_t *dev,
                                                uint16_t constant_10b)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (constant_10b > 0x03FFU) {
        return MT9V034_ERR_INVALID_ARG;
    }
    return mt9v034_update_reg(dev, MT9V034_REG_ROW_NOISE_CONST,
                              0x03FFU, constant_10b);
}

mt9v034_status_t mt9v034_set_tile_coords(mt9v034_t *dev,
                                         const uint16_t x_coords[6],
                                         const uint16_t y_coords[6])
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (x_coords == NULL || y_coords == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    for (uint8_t i = 0U; i < MT9V034_TILE_COORD_COUNT; i++) {
        st = mt9v034_write_reg(dev, (uint8_t)(MT9V034_REG_TILE_X_BASE + i),
                               x_coords[i]);
        if (st != MT9V034_OK) {
            return st;
        }
        st = mt9v034_write_reg(dev, (uint8_t)(MT9V034_REG_TILE_Y_BASE + i),
                               y_coords[i]);
        if (st != MT9V034_OK) {
            return st;
        }
    }
    return MT9V034_OK;
}

mt9v034_status_t mt9v034_set_tile_gain(mt9v034_t *dev,
                                       mt9v034_context_t ctx,
                                       uint8_t tile_idx,
                                       uint8_t gain_nibble)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (tile_idx >= MT9V034_TILED_DGAIN_COUNT ||
        gain_nibble < 1U || gain_nibble > 15U) {
        return MT9V034_ERR_INVALID_ARG;
    }

    const uint8_t shift = s_ctx_regs[ctx].tile_dgain_shift;
    return mt9v034_update_reg(dev,
                              (uint8_t)(MT9V034_REG_TILED_DGAIN_BASE + tile_idx),
                              (uint16_t)(0x000FU << shift),
                              (uint16_t)((uint16_t)gain_nibble << shift));
}

mt9v034_status_t mt9v034_set_all_tile_gains(mt9v034_t *dev,
                                            mt9v034_context_t ctx,
                                            const uint8_t gain_nibbles[25])
{
    if (gain_nibbles == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    for (uint8_t i = 0U; i < MT9V034_TILED_DGAIN_COUNT; i++) {
        if (gain_nibbles[i] < 1U || gain_nibbles[i] > 15U) {
            return MT9V034_ERR_INVALID_ARG;
        }
    }
    for (uint8_t i = 0U; i < MT9V034_TILED_DGAIN_COUNT; i++) {
        mt9v034_status_t st = mt9v034_set_tile_gain(dev, ctx, i,
                                                    gain_nibbles[i]);
        if (st != MT9V034_OK) {
            return st;
        }
    }
    return MT9V034_OK;
}

/* ============================================================================
 * Output Interface, Strobe, Context Switch, Power & Register Lock
 * ============================================================================ */

mt9v034_status_t mt9v034_configure_parallel_mode(mt9v034_t *dev,
                                                 bool assert_oe_high)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }

    if (dev->hal.set_oe != NULL) {
        dev->hal.set_oe(dev->hal.user_ctx, assert_oe_high);
    }

    /* Power down LVDS serial block to save ~13 mA in parallel mode. */
    return mt9v034_update_reg(dev, MT9V034_REG_LVDS_PWR_DOWN,
                              MT9V034_LVDS_PWR_DOWN_BIT,
                              MT9V034_LVDS_PWR_DOWN_BIT);
}

mt9v034_status_t mt9v034_configure_lvds(mt9v034_t *dev,
                                        const mt9v034_lvds_cfg_t *lvds)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (lvds == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }
    if (lvds->width != MT9V034_LVDS_8BIT_SYNC &&
        lvds->width != MT9V034_LVDS_10BIT_RAW) {
        return MT9V034_ERR_INVALID_ARG;
    }

    st = mt9v034_update_reg(dev, MT9V034_REG_LVDS_10BIT_CTRL,
                            MT9V034_LVDS_USE_10BIT_BIT,
                            (lvds->width == MT9V034_LVDS_10BIT_RAW)
                                ? MT9V034_LVDS_USE_10BIT_BIT
                                : 0U);
    if (st != MT9V034_OK) {
        return st;
    }

    st = mt9v034_update_reg(dev, MT9V034_REG_LVDS_CLK_PWDN,
                            MT9V034_LVDS_CLK_PWDN_BIT,
                            lvds->clock_enable ? 0U : MT9V034_LVDS_CLK_PWDN_BIT);
    if (st != MT9V034_OK) {
        return st;
    }

    st = mt9v034_update_reg(dev, MT9V034_REG_LVDS_DATA_PWDN,
                            MT9V034_LVDS_DATA_PWDN_BIT,
                            lvds->data_power_down ? MT9V034_LVDS_DATA_PWDN_BIT
                                                  : 0U);
    if (st != MT9V034_OK) {
        return st;
    }

    return mt9v034_update_reg(dev, MT9V034_REG_LVDS_PWR_DOWN,
                              MT9V034_LVDS_PWR_DOWN_BIT,
                              lvds->enable ? 0U : MT9V034_LVDS_PWR_DOWN_BIT);
}

mt9v034_status_t mt9v034_set_pixclk_lv_ctrl(mt9v034_t *dev,
                                            bool invert_pixclk,
                                            mt9v034_lv_format_t lv_fmt)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (lv_fmt != MT9V034_LV_DEFAULT &&
        lv_fmt != MT9V034_LV_CONTINUOUS &&
        lv_fmt != MT9V034_LV_XOR) {
        return MT9V034_ERR_INVALID_ARG;
    }

    uint16_t val = (uint16_t)(((uint16_t)lv_fmt << MT9V034_LV_FMT_SHIFT) &
                              MT9V034_LV_FMT_MASK);
    if (invert_pixclk) {
        val |= MT9V034_PIXCLK_INVERT;
    }
    return mt9v034_update_reg(dev, MT9V034_REG_PIXCLK_LV_CTRL,
                              (uint16_t)(MT9V034_PIXCLK_INVERT |
                                         MT9V034_LV_FMT_MASK),
                              val);
}

mt9v034_status_t mt9v034_set_led_out_ctrl(mt9v034_t *dev,
                                          bool enable,
                                          bool invert_polarity)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    uint16_t val = 0U;
    if (!enable) {
        val |= MT9V034_LED_OUT_DISABLE;
    }
    if (invert_polarity) {
        val |= MT9V034_LED_OUT_INVERT;
    }
    return mt9v034_update_reg(dev, MT9V034_REG_LED_OUT_CTRL,
                              (uint16_t)(MT9V034_LED_OUT_DISABLE |
                                         MT9V034_LED_OUT_INVERT),
                              val);
}

mt9v034_status_t mt9v034_select_context(mt9v034_t *dev, mt9v034_context_t ctx)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    st = check_ctx(ctx);
    if (st != MT9V034_OK) {
        return st;
    }
    if (dev->cfg.ctx_switch_mask == 0U) {
        return MT9V034_ERR_UNSUPPORTED;
    }

    st = mt9v034_update_reg(dev, MT9V034_REG_CHIP_CONTROL,
                            dev->cfg.ctx_switch_mask,
                            (ctx == MT9V034_CTX_B) ? dev->cfg.ctx_switch_mask
                                                   : 0U);
    if (st == MT9V034_OK) {
        dev->active_ctx = ctx;
    }
    return st;
}

mt9v034_status_t mt9v034_enter_standby(mt9v034_t *dev)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (dev->hal.set_standby == NULL) {
        return MT9V034_ERR_UNSUPPORTED;
    }
    if (dev->in_standby) {
        return MT9V034_OK;
    }

    /* Compute current frame period so SYSCLK stays on until readout completes. */
    mt9v034_window_t win;
    mt9v034_timing_info_t timing;
    st = mt9v034_get_window(dev, dev->active_ctx, &win);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_compute_timing(dev, &win, NULL, &timing);
    if (st != MT9V034_OK) {
        return st;
    }

    /* Datasheet p. 27: LVDS must be powered to ensure standby state. */
    uint16_t b1 = 0U;
    st = mt9v034_read_reg(dev, MT9V034_REG_LVDS_PWR_DOWN, &b1);
    if (st != MT9V034_OK) {
        return st;
    }
    dev->lvds_was_powered_down = (b1 & MT9V034_LVDS_PWR_DOWN_BIT) != 0U;
    if (dev->lvds_was_powered_down) {
        st = mt9v034_update_reg(dev, MT9V034_REG_LVDS_PWR_DOWN,
                                MT9V034_LVDS_PWR_DOWN_BIT, 0U);
        if (st != MT9V034_OK) {
            return st;
        }
    }

    dev->hal.set_standby(dev->hal.user_ctx, true);
    delay_us_safe(dev, timing.frame_time_us + 1000U);
    dev->in_standby = true;
    return MT9V034_OK;
}

mt9v034_status_t mt9v034_exit_standby(mt9v034_t *dev)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (dev->hal.set_standby == NULL) {
        return MT9V034_ERR_UNSUPPORTED;
    }
    if (!dev->in_standby) {
        return MT9V034_OK;
    }

    dev->hal.set_standby(dev->hal.user_ctx, false);
    delay_sysclks(dev, MT9V034_POST_WAKE_SYSCLKS);
    dev->in_standby = false;

    if (dev->lvds_was_powered_down) {
        st = mt9v034_update_reg(dev, MT9V034_REG_LVDS_PWR_DOWN,
                                MT9V034_LVDS_PWR_DOWN_BIT,
                                MT9V034_LVDS_PWR_DOWN_BIT);
        if (st != MT9V034_OK) {
            return st;
        }
        dev->lvds_was_powered_down = false;
    }
    return MT9V034_OK;
}

mt9v034_status_t mt9v034_configure_monitor_mode(mt9v034_t *dev,
                                                bool enable,
                                                uint16_t frames_per_wake)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (enable && frames_per_wake == 0U) {
        return MT9V034_ERR_INVALID_ARG;
    }
    if (enable) {
        st = mt9v034_write_reg(dev, MT9V034_REG_MONITOR_FRAMES, frames_per_wake);
        if (st != MT9V034_OK) {
            return st;
        }
    }
    return mt9v034_update_reg(dev, MT9V034_REG_MONITOR_ENABLE,
                              0x0001U, enable ? 0x0001U : 0U);
}

mt9v034_status_t mt9v034_set_register_lock(mt9v034_t *dev,
                                           mt9v034_lock_mode_t mode)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    uint16_t key;
    switch (mode) {
    case MT9V034_LOCK_NONE:
        key = MT9V034_LOCK_UNLOCK_ALL;
        break;
    case MT9V034_LOCK_READ_ONLY:
        key = MT9V034_LOCK_READ_MODE;
        break;
    case MT9V034_LOCK_FULL:
        key = MT9V034_LOCK_ALL;
        break;
    default:
        return MT9V034_ERR_INVALID_ARG;
    }
    return mt9v034_write_reg(dev, MT9V034_REG_REG_LOCK, key);
}

mt9v034_status_t mt9v034_get_register_lock(mt9v034_t *dev,
                                           mt9v034_lock_mode_t *mode)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }
    if (mode == NULL) {
        return MT9V034_ERR_NULL_PTR;
    }

    uint16_t raw = 0U;
    st = mt9v034_read_reg(dev, MT9V034_REG_REG_LOCK, &raw);
    if (st != MT9V034_OK) {
        return st;
    }
    *mode = lock_key_to_mode(raw);
    dev->lock_mode = *mode;
    return MT9V034_OK;
}

/* ============================================================================
 * Mode Profiles & Pure Conversion Helpers
 * ============================================================================ */

mt9v034_status_t mt9v034_apply_profile_vga60_parallel(mt9v034_t *dev,
                                                      bool auto_exp_gain)
{
    mt9v034_status_t st = check_ready(dev);
    if (st != MT9V034_OK) {
        return st;
    }

    const mt9v034_window_t vga60 = {
        .col_start = MT9V034_COL_START_MIN,
        .row_start = MT9V034_ROW_START_MIN,
        .width = MT9V034_DEFAULT_WIDTH,
        .height = MT9V034_DEFAULT_HEIGHT,
        .hblank = MT9V034_DEFAULT_HBLANK,
        .vblank = MT9V034_DEFAULT_VBLANK
    };
    st = mt9v034_set_window(dev, MT9V034_CTX_A, &vga60);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_set_hdr_enable(dev, MT9V034_CTX_A, false);
    if (st != MT9V034_OK) {
        return st;
    }
    st = mt9v034_configure_parallel_mode(dev, true);
    if (st != MT9V034_OK) {
        return st;
    }
    return mt9v034_set_aec_agc_enable(dev, MT9V034_CTX_A,
                                      auto_exp_gain, auto_exp_gain);
}

uint16_t mt9v034_gain_x1000_to_reg(uint16_t gain_x1000)
{
    if (gain_x1000 <= 1000U) {
        return MT9V034_ANALOG_GAIN_MIN;
    }
    if (gain_x1000 >= 4000U) {
        return MT9V034_ANALOG_GAIN_MAX;
    }
    if (gain_x1000 < 2000U) {
        /* Fine steps: 0.0625x / LSB (16..31). */
        uint16_t reg = (uint16_t)(((uint32_t)gain_x1000 * 16U + 500U) / 1000U);
        return (reg < MT9V034_ANALOG_GAIN_MIN) ? MT9V034_ANALOG_GAIN_MIN : reg;
    }
    /* Coarse steps: 0.125x / 2 LSB (even values 32..64; odd values hold). */
    uint16_t steps = (uint16_t)(((uint32_t)gain_x1000 * 8U + 500U) / 1000U);
    uint16_t reg = (uint16_t)(steps * 2U);
    if (reg > MT9V034_ANALOG_GAIN_MAX) {
        reg = MT9V034_ANALOG_GAIN_MAX;
    }
    return reg;
}

uint16_t mt9v034_reg_to_gain_x1000(uint16_t reg_val)
{
    uint16_t v = reg_val & MT9V034_ANALOG_GAIN_MASK;
    if (v < MT9V034_ANALOG_GAIN_MIN) {
        v = MT9V034_ANALOG_GAIN_MIN;
    }
    if (v > MT9V034_ANALOG_GAIN_MAX) {
        v = MT9V034_ANALOG_GAIN_MAX;
    }
    if (v >= 32U) {
        v &= (uint16_t)(~1U); /* Odd values hold previous even gain */
    }
    return (uint16_t)(((uint32_t)v * 1000U) / 16U);
}

uint8_t mt9v034_tile_gain_x100_to_nibble(uint16_t gain_x100)
{
    if (gain_x100 <= 25U) {
        return 1U;
    }
    if (gain_x100 >= 375U) {
        return 15U;
    }
    return (uint8_t)((gain_x100 + 12U) / 25U);
}

uint16_t mt9v034_nibble_to_tile_gain_x100(uint8_t nibble)
{
    if (nibble < 1U) {
        nibble = 1U;
    } else if (nibble > 15U) {
        nibble = 15U;
    }
    return (uint16_t)((uint16_t)nibble * 25U);
}
