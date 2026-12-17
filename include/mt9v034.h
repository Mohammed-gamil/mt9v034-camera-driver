/**
 * @file mt9v034.h
 * @brief Portable C99 driver for the onsemi MT9V034 1/3-inch Wide-VGA CMOS
 *        global shutter image sensor.
 *
 * Features:
 *  - Platform-agnostic HAL callbacks (I2C 16-bit & 8-bit bytewise via 0xF0,
 *    optional GPIO control for RESET_BAR/STANDBY/OE/EXPOSURE, and delay_us).
 *  - Strict adherence to MT9V034/D Rev. 9 initialization order, Table 8 tuning,
 *    read-modify-write (RMW) rules, and hardware constraint checks.
 *  - Dual-context (Context A & Context B) configuration for windowing,
 *    binning/mirroring, manual & auto exposure/gain, HDR, companding, BLC,
 *    RNC, tiled digital gain, parallel/LVDS output, standby, monitor mode, and
 *    register lock protection.
 */

#ifndef MT9V034_H
#define MT9V034_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mt9v034_regs.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Status & Enumerations
 * ============================================================================ */

typedef enum {
    MT9V034_OK = 0,
    MT9V034_ERR_NULL_PTR = -1,
    MT9V034_ERR_INVALID_ARG = -2,
    MT9V034_ERR_IO = -3,
    MT9V034_ERR_NOT_INITIALIZED = -4,
    MT9V034_ERR_LOCKED = -5,
    MT9V034_ERR_STANDBY = -6,
    MT9V034_ERR_ROW_TIME_TOO_SHORT = -7,
    MT9V034_ERR_INTERLACED_BINNING_CONFLICT = -8,
    MT9V034_ERR_RNC_REQUIRES_DARK_COLS = -9,
    MT9V034_ERR_AEC_ACTIVE = -10,
    MT9V034_ERR_AGC_ACTIVE = -11,
    MT9V034_ERR_VBLANK_TOO_SMALL = -12,
    MT9V034_ERR_UNSUPPORTED = -13
} mt9v034_status_t;

typedef enum {
    MT9V034_CTX_A = 0,
    MT9V034_CTX_B = 1
} mt9v034_context_t;

typedef enum {
    MT9V034_CFA_UNKNOWN = 0,
    MT9V034_CFA_MONOCHROME = 1,
    MT9V034_CFA_RGB_BAYER = 2
} mt9v034_cfa_type_t;

typedef enum {
    MT9V034_BIN_1X = 0,
    MT9V034_BIN_2X = 1,
    MT9V034_BIN_4X = 2
} mt9v034_binning_t;

typedef enum {
    MT9V034_SCAN_MODE_PROGRESSIVE = MT9V034_SCAN_PROGRESSIVE,
    MT9V034_SCAN_MODE_INTERLACED = MT9V034_SCAN_INTERLACED,
    MT9V034_SCAN_MODE_SINGLE_FIELD_MODE = MT9V034_SCAN_SINGLE_FIELD
} mt9v034_scan_mode_t;

typedef enum {
    MT9V034_LV_DEFAULT = 0,
    MT9V034_LV_CONTINUOUS = 1,
    MT9V034_LV_XOR = 2
} mt9v034_lv_format_t;

typedef enum {
    MT9V034_LOCK_NONE = 0,      /* 0xBEEF */
    MT9V034_LOCK_READ_ONLY = 1, /* 0xDEAF (0x0D & 0x0E locked) */
    MT9V034_LOCK_FULL = 2       /* 0xDEAD (all except 0xFE locked) */
} mt9v034_lock_mode_t;

typedef enum {
    MT9V034_VREF_1_0V = MT9V034_ADC_VREF_1V0,
    MT9V034_VREF_1_1V = MT9V034_ADC_VREF_1V1,
    MT9V034_VREF_1_2V = MT9V034_ADC_VREF_1V2,
    MT9V034_VREF_1_3V = MT9V034_ADC_VREF_1V3,
    MT9V034_VREF_1_4V = MT9V034_ADC_VREF_1V4,
    MT9V034_VREF_1_5V = MT9V034_ADC_VREF_1V5,
    MT9V034_VREF_1_6V = MT9V034_ADC_VREF_1V6,
    MT9V034_VREF_2_1V = MT9V034_ADC_VREF_2V1
} mt9v034_adc_vref_t;

typedef enum {
    MT9V034_LVDS_8BIT_SYNC = 0, /* 12-bit packet: 8-bit pixel + LV + FV */
    MT9V034_LVDS_10BIT_RAW = 1  /* 12-bit packet: full 10-bit pixel */
} mt9v034_lvds_width_t;

/* ============================================================================
 * Platform Hardware Abstraction Layer (HAL)
 * ============================================================================ */

typedef struct {
    /**
     * Write `len` bytes to the 7-bit I2C target `addr7`.
     * Return 0 on ACK/success, non-zero on NACK/bus error.
     */
    int (*i2c_write)(void *user_ctx, uint8_t addr7, const uint8_t *data, size_t len);

    /**
     * Write `tx_len` bytes, issue a repeated START, and read `rx_len` bytes
     * from 7-bit I2C target `addr7`.
     * Return 0 on success, non-zero on NACK/bus error.
     */
    int (*i2c_write_read)(void *user_ctx, uint8_t addr7,
                          const uint8_t *tx, size_t tx_len,
                          uint8_t *rx, size_t rx_len);

    /** Optional GPIO: drive RESET_BAR (`high == false` asserts reset LOW). */
    void (*set_reset_bar)(void *user_ctx, bool high);

    /** Optional GPIO: drive STANDBY (`high == true` enters standby). */
    void (*set_standby)(void *user_ctx, bool high);

    /** Optional GPIO: drive OE (`high == true` enables parallel outputs). */
    void (*set_oe)(void *user_ctx, bool high);

    /** Optional GPIO: drive EXPOSURE trigger pin (snapshot/slave modes). */
    void (*set_exposure_pin)(void *user_ctx, bool high);

    /** Microsecond blocking delay (strongly recommended for reset/standby). */
    void (*delay_us)(void *user_ctx, uint32_t us);

    /** Opaque pointer passed back to all HAL callbacks. */
    void *user_ctx;
} mt9v034_hal_t;

/* ============================================================================
 * Configuration & Status Structures
 * ============================================================================ */

typedef struct {
    uint8_t i2c_addr_7bit;          /* 0x48, 0x4C, 0x58, or 0x5C */
    uint32_t sysclk_hz;             /* 13 MHz .. 27 MHz (typ 26,660,000) */
    bool use_bytewise_i2c;          /* false: 16-bit (pref), true: 8-bit 0xF0 */
    bool perform_hw_reset;          /* Pulse RESET_BAR if HAL callback set */
    bool perform_soft_reset;        /* Pulse R0x0C[0]=1 after probe */
    bool apply_table8_tuning;       /* Write recommended reserved regs */
    bool parallel_mode;             /* true: OE=1 & LVDS off; false: leave LVDS */
    bool enable_aec;                /* Enable Context A AEC during init */
    bool enable_agc;                /* Enable Context A AGC during init */
    bool lock_read_mode_after_init; /* Write R0xFE=0xDEAF after init */
    /**
     * Bitmask in R0x07 for context selection (A vs B), since MT9V034/D Rev. 9
     * omits the exact bit position. Leave 0 if context switching is unused or
     * configure to the board-verified mask (e.g. (1U << 15)) before calling
     * mt9v034_select_context().
     */
    uint16_t ctx_switch_mask;
} mt9v034_config_t;

typedef struct {
    uint16_t col_start; /* >= 4 */
    uint16_t row_start; /* >= 4 (parity picks field in interlaced mode) */
    uint16_t width;     /* 1 .. 752 (default 752) */
    uint16_t height;    /* 1 .. 480 (default 480) */
    uint16_t hblank;    /* min 61 (1x), 71 (col-bin2), 91 (col-bin4); W+Q>=704 */
    uint16_t vblank;    /* >= 4 (default 45 @ 60 fps) */
} mt9v034_window_t;

typedef struct {
    bool show_dark_cols; /* [7] Show 36 dark columns (Context A only) */
    bool show_dark_rows; /* [6] Show dark rows (Context A only) */
    bool col_flip;       /* [5] Mirror columns */
    bool row_flip;       /* [4] Mirror rows */
    mt9v034_binning_t col_bin; /* [3:2] 1x / 2x / 4x (halves/quarters PIXCLK) */
    mt9v034_binning_t row_bin; /* [1:0] 1x / 2x / 4x */
} mt9v034_read_mode_t;

typedef struct {
    uint16_t coarse_rows; /* R0x0B / R0xD2: row-times */
    uint16_t fine_clocks; /* R0xD5 / R0xD8: 0 .. min(row_time, 1774) */
} mt9v034_exposure_t;

typedef struct {
    bool enable;              /* R0x0F[0] (A) or [8] (B) */
    bool auto_knee;           /* R0x0A[8] (A) or R0xD1[8] (B) */
    uint8_t t2_exponent;      /* [3:0]: t2 = t_INT * (1/2)^exp (auto mode) */
    uint8_t t3_exponent;      /* [7:4]: t3 = t_INT * (1/2)^exp (auto mode) */
    uint16_t coarse_sw1;      /* Manual mode: R0x08 / R0xCF */
    uint16_t coarse_sw2;      /* Manual mode: R0x09 / R0xD0 */
    uint16_t fine_sw1;        /* Manual mode: R0xD3 / R0xD6 (<= 1774) */
    uint16_t fine_sw2;        /* Manual mode: R0xD4 / R0xD7 (<= 1774) */
    uint8_t v_step[4];        /* V1..V4 gate levels (bits [5:0], 0..63) */
} mt9v034_hdr_cfg_t;

typedef struct {
    bool aec_enable;          /* R0xAF[0] (A) or [8] (B) */
    bool agc_enable;          /* R0xAF[1] (A) or [9] (B) */
    uint16_t desired_bin;     /* R0xA5: target luminance bin */
    uint16_t exp_skip;        /* R0xA6: frames skipped between AEC updates */
    uint16_t exp_lpf;         /* R0xA8: AEC output LPF */
    uint16_t gain_skip;       /* R0xA9: frames skipped between AGC updates */
    uint16_t max_gain_reg;    /* R0xAB: max auto analog gain (16..63) & LPF */
    uint16_t min_exp_rows;    /* R0xAC: min coarse shutter rows */
    uint16_t max_exp_rows;    /* R0xAD: max coarse shutter rows */
    uint16_t hist_pixel_cnt;  /* R0xB0: adjust when binning reduces pixels */
} mt9v034_aec_agc_cfg_t;

typedef struct {
    uint16_t cur_agc_gain_reg;  /* R0xBA: 16..63 (true gain = reg / 16.0) */
    uint16_t cur_agc_gain_x1000;/* True analog gain in milli-units (1000..3937) */
    uint16_t cur_aec_exp_rows;  /* R0xBB: 1..2047 rows */
    uint16_t cur_bin;           /* R0xBC: measured scene luminance bin */
} mt9v034_aec_agc_status_t;

typedef struct {
    bool manual_override; /* R0x47[0]: false=Auto BLC, true=manual R0x48 */
    uint8_t temporal_lpf; /* R0x47[7:5]: 0..7 */
    int8_t manual_calib;  /* R0x48: signed -127..+127 (* 0.25 mV) */
    uint16_t dark_thresh; /* R0x46: Low/High thresholds (gap >= 2*step_size) */
    uint16_t step_size;   /* R0x4C: offset DAC step size (def 2 LSB) */
} mt9v034_blc_cfg_t;

typedef struct {
    uint16_t frame_dark_avg; /* R0x42 */
    int8_t calib_val;        /* R0x48 (signed) */
    int32_t offset_uv;       /* calib_val * 250 uV (eq. 19) */
} mt9v034_blc_status_t;

typedef struct {
    bool enable;                /* R0xB1[1]=0 enables LVDS, 1 powers down */
    bool clock_enable;          /* R0xB2[4]=0 enables SHFT_CLKOUT_* */
    bool data_power_down;       /* R0xB3[4] */
    mt9v034_lvds_width_t width; /* R0xB6[0]: 8-bit w/ LV,FV or 10-bit raw */
} mt9v034_lvds_cfg_t;

typedef struct {
    uint32_t row_time_clks;     /* A + Q (min 704) */
    uint32_t row_time_ns;       /* row_time_clks / f_SYSCLK */
    uint32_t frame_time_clks;   /* Total frame clocks (incl. long-int ext) */
    uint32_t frame_time_us;     /* Total frame period in microseconds */
    uint32_t fps_x100;          /* Frame rate * 100 (e.g. 5998 = 59.98 fps) */
    bool long_integration_ext;  /* true if integration > H + VBlank - 2 */
} mt9v034_timing_info_t;

/* ============================================================================
 * Device Instance Handle
 * ============================================================================ */

typedef struct {
    mt9v034_hal_t hal;
    mt9v034_config_t cfg;
    bool initialized;
    bool in_standby;
    uint16_t chip_version;
    mt9v034_cfa_type_t cfa_type;
    mt9v034_lock_mode_t lock_mode;
    mt9v034_context_t active_ctx;
    bool lvds_was_powered_down;
} mt9v034_t;

/* ============================================================================
 * Default Configuration & Status Utility
 * ============================================================================ */

/** Populate `cfg` with datasheet defaults (Parallel 10-bit, 26.66 MHz, 0x48). */
void mt9v034_config_default(mt9v034_config_t *cfg);

/** Return a static human-readable description of a status code. */
const char *mt9v034_status_str(mt9v034_status_t status);

/* ============================================================================
 * Low-Level Register Access (16-bit Big-Endian / 8-bit 0xF0 Bytewise + RMW)
 * ============================================================================ */

mt9v034_status_t mt9v034_read_reg(mt9v034_t *dev, uint8_t reg, uint16_t *val);
mt9v034_status_t mt9v034_write_reg(mt9v034_t *dev, uint8_t reg, uint16_t val);
mt9v034_status_t mt9v034_update_reg(mt9v034_t *dev, uint8_t reg,
                                    uint16_t mask, uint16_t val);

/* ============================================================================
 * Initialization, Reset, Identification & Tuning
 * ============================================================================ */

/**
 * Execute the ordered bring-up sequence:
 *  1. Optional hardware reset (RESET_BAR LOW >= 750 ns, wait >= 20 SYSCLKs)
 *  2. Read R0x00 (Chip Version) and R0x6B (CFA type)
 *  3. Unlock registers (R0xFE = 0xBEEF if locked) and optional soft reset
 *  4. Apply Table 8 reserved tuning registers (0x20, 0x13, 0x24, 0x2B, 0x2F)
 *  5. Configure Context A default 752x480 window & ADC VREF = 1.4 V
 *  6. Enable/disable Color DPC bit (R0x0F[1]) from detected CFA
 *  7. Configure AEC/AGC and Parallel/LVDS output mode
 *  8. Optionally lock Read Mode (R0xFE = 0xDEAF)
 */
mt9v034_status_t mt9v034_init(mt9v034_t *dev,
                              const mt9v034_hal_t *hal,
                              const mt9v034_config_t *cfg);

mt9v034_status_t mt9v034_hardware_reset(mt9v034_t *dev);
mt9v034_status_t mt9v034_soft_reset(mt9v034_t *dev);
mt9v034_status_t mt9v034_reset_aec_agc(mt9v034_t *dev);
mt9v034_status_t mt9v034_get_chip_version(mt9v034_t *dev, uint16_t *version);
mt9v034_status_t mt9v034_get_cfa_type(mt9v034_t *dev, mt9v034_cfa_type_t *cfa);
mt9v034_status_t mt9v034_apply_recommended_tuning(mt9v034_t *dev,
                                                  bool short_exposure_fix);

/* ============================================================================
 * Windowing, Blanking, Scan Mode & Timing Calculations
 * ============================================================================ */

mt9v034_status_t mt9v034_set_window(mt9v034_t *dev,
                                    mt9v034_context_t ctx,
                                    const mt9v034_window_t *win);
mt9v034_status_t mt9v034_get_window(mt9v034_t *dev,
                                    mt9v034_context_t ctx,
                                    mt9v034_window_t *win);

mt9v034_status_t mt9v034_compute_timing(const mt9v034_t *dev,
                                        const mt9v034_window_t *win,
                                        const mt9v034_exposure_t *exp,
                                        mt9v034_timing_info_t *info);

mt9v034_status_t mt9v034_set_scan_mode(mt9v034_t *dev,
                                       mt9v034_scan_mode_t mode);
mt9v034_status_t mt9v034_set_field_blanking(mt9v034_t *dev,
                                            uint8_t field_blank_rows);
mt9v034_status_t mt9v034_set_dpc_enable(mt9v034_t *dev, bool enable);

/* ============================================================================
 * Read Mode (Binning, Flip, Dark Pixels)
 * ============================================================================ */

mt9v034_status_t mt9v034_set_read_mode(mt9v034_t *dev,
                                       mt9v034_context_t ctx,
                                       const mt9v034_read_mode_t *mode);
mt9v034_status_t mt9v034_get_read_mode(mt9v034_t *dev,
                                       mt9v034_context_t ctx,
                                       mt9v034_read_mode_t *mode);

/* ============================================================================
 * Exposure & Analog Gain (Manual & Automatic AEC/AGC)
 * ============================================================================ */

mt9v034_status_t mt9v034_set_aec_agc_enable(mt9v034_t *dev,
                                            mt9v034_context_t ctx,
                                            bool aec_enable,
                                            bool agc_enable);

mt9v034_status_t mt9v034_set_manual_exposure(mt9v034_t *dev,
                                             mt9v034_context_t ctx,
                                             const mt9v034_exposure_t *exp);
mt9v034_status_t mt9v034_set_manual_exposure_us(mt9v034_t *dev,
                                                mt9v034_context_t ctx,
                                                uint32_t exposure_us,
                                                mt9v034_exposure_t *applied);

mt9v034_status_t mt9v034_set_manual_analog_gain(mt9v034_t *dev,
                                                mt9v034_context_t ctx,
                                                uint16_t gain_reg_val);
mt9v034_status_t mt9v034_set_manual_analog_gain_x1000(mt9v034_t *dev,
                                                      mt9v034_context_t ctx,
                                                      uint16_t gain_x1000,
                                                      uint16_t *applied_reg);

mt9v034_status_t mt9v034_configure_aec_agc(mt9v034_t *dev,
                                           mt9v034_context_t ctx,
                                           const mt9v034_aec_agc_cfg_t *cfg);
mt9v034_status_t mt9v034_read_aec_agc_status(mt9v034_t *dev,
                                             mt9v034_aec_agc_status_t *status);

/* ============================================================================
 * High Dynamic Range (HDR), Color Bit & ADC Controls
 * ============================================================================ */

mt9v034_status_t mt9v034_set_hdr_enable(mt9v034_t *dev,
                                        mt9v034_context_t ctx,
                                        bool enable);
mt9v034_status_t mt9v034_configure_hdr(mt9v034_t *dev,
                                       mt9v034_context_t ctx,
                                       const mt9v034_hdr_cfg_t *hdr);
mt9v034_status_t mt9v034_set_color_mode(mt9v034_t *dev, bool is_rgb_bayer);
mt9v034_status_t mt9v034_set_adc_vref(mt9v034_t *dev, mt9v034_adc_vref_t vref);

/**
 * Write raw 2-bit ADC resolution/companding code into R0x1C[1:0] (Ctx A) or
 * R0x1C[9:8] (Ctx B) using RMW. Exact 2-bit encoding is omitted in Rev. 9.
 */
mt9v034_status_t mt9v034_set_adc_res_bits(mt9v034_t *dev,
                                          mt9v034_context_t ctx,
                                          uint8_t mode_2bits);

/* ============================================================================
 * Black Level Calibration (BLC), Row-Wise Noise Correction & Tiled Gain
 * ============================================================================ */

mt9v034_status_t mt9v034_configure_blc(mt9v034_t *dev,
                                       const mt9v034_blc_cfg_t *blc);
mt9v034_status_t mt9v034_read_blc_status(mt9v034_t *dev,
                                         mt9v034_blc_status_t *status);
mt9v034_status_t mt9v034_set_rnc_enable(mt9v034_t *dev,
                                        mt9v034_context_t ctx,
                                        bool enable);
mt9v034_status_t mt9v034_set_row_noise_constant(mt9v034_t *dev,
                                                uint16_t constant_10b);

mt9v034_status_t mt9v034_set_tile_coords(mt9v034_t *dev,
                                         const uint16_t x_coords[6],
                                         const uint16_t y_coords[6]);
mt9v034_status_t mt9v034_set_tile_gain(mt9v034_t *dev,
                                       mt9v034_context_t ctx,
                                       uint8_t tile_idx,
                                       uint8_t gain_nibble);
mt9v034_status_t mt9v034_set_all_tile_gains(mt9v034_t *dev,
                                            mt9v034_context_t ctx,
                                            const uint8_t gain_nibbles[25]);

/* ============================================================================
 * Output Interface, Strobe, Context Switch, Power & Register Lock
 * ============================================================================ */

mt9v034_status_t mt9v034_configure_parallel_mode(mt9v034_t *dev,
                                                 bool assert_oe_high);
mt9v034_status_t mt9v034_configure_lvds(mt9v034_t *dev,
                                        const mt9v034_lvds_cfg_t *lvds);
mt9v034_status_t mt9v034_set_pixclk_lv_ctrl(mt9v034_t *dev,
                                            bool invert_pixclk,
                                            mt9v034_lv_format_t lv_fmt);
mt9v034_status_t mt9v034_set_led_out_ctrl(mt9v034_t *dev,
                                          bool enable,
                                          bool invert_polarity);

mt9v034_status_t mt9v034_select_context(mt9v034_t *dev, mt9v034_context_t ctx);

mt9v034_status_t mt9v034_enter_standby(mt9v034_t *dev);
mt9v034_status_t mt9v034_exit_standby(mt9v034_t *dev);

mt9v034_status_t mt9v034_configure_monitor_mode(mt9v034_t *dev,
                                                bool enable,
                                                uint16_t frames_per_wake);

mt9v034_status_t mt9v034_set_register_lock(mt9v034_t *dev,
                                           mt9v034_lock_mode_t mode);
mt9v034_status_t mt9v034_get_register_lock(mt9v034_t *dev,
                                           mt9v034_lock_mode_t *mode);

/* ============================================================================
 * Mode Profiles & Pure Conversion Helpers
 * ============================================================================ */

/** Apply Guide Profile A: 752x480 @ 60 fps Linear Parallel mode on Context A. */
mt9v034_status_t mt9v034_apply_profile_vga60_parallel(mt9v034_t *dev,
                                                      bool auto_exp_gain);

/** Convert desired analog gain in milli-units (1000..4000) to R0x35/36 value. */
uint16_t mt9v034_gain_x1000_to_reg(uint16_t gain_x1000);

/** Convert R0x35/36 register value (16..64) to milli-gain (1000..4000). */
uint16_t mt9v034_reg_to_gain_x1000(uint16_t reg_val);

/** Convert tile digital gain in centi-units (25..375) to nibble (1..15). */
uint8_t mt9v034_tile_gain_x100_to_nibble(uint16_t gain_x100);

/** Convert tile digital gain nibble (1..15) to centi-units (25..375). */
uint16_t mt9v034_nibble_to_tile_gain_x100(uint8_t nibble);

#ifdef __cplusplus
}
#endif

#endif /* MT9V034_H */
