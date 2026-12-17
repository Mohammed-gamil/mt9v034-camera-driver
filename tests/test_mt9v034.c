/**
 * @file test_mt9v034.c
 * @brief Comprehensive unit tests for the portable C99 MT9V034 camera driver.
 */

#include <stdio.h>
#include <stdlib.h>

#include "mock_mt9v034_hal.h"
#include "mt9v034.h"

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define ASSERT_TRUE(cond)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "  FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                         \
        }                                                                     \
    } while (0)

#define ASSERT_EQ(actual, expected)                                           \
    do {                                                                      \
        long long a_ = (long long)(actual);                                   \
        long long e_ = (long long)(expected);                                 \
        if (a_ != e_) {                                                       \
            fprintf(stderr,                                                   \
                    "  FAIL [%s:%d]: %s == %lld (expected %lld)\n",           \
                    __FILE__, __LINE__, #actual, a_, e_);                     \
            return 1;                                                         \
        }                                                                     \
    } while (0)

#define RUN_TEST(fn)                                                          \
    do {                                                                      \
        g_tests_run++;                                                        \
        printf("Running %-42s ... ", #fn);                                    \
        if (fn() == 0) {                                                      \
            printf("PASS\n");                                                 \
        } else {                                                              \
            printf("FAIL\n");                                                 \
            g_tests_failed++;                                                 \
        }                                                                     \
    } while (0)

static void setup_default_dev(mock_mt9v034_t *mock, mt9v034_t *dev,
                              bool is_rgb, bool bytewise)
{
    mock_mt9v034_init(mock, MT9V034_I2C_ADDR7_00, 0x1324U, is_rgb);
    mt9v034_hal_t hal = mock_mt9v034_get_hal(mock);
    mt9v034_config_t cfg;
    mt9v034_config_default(&cfg);
    cfg.use_bytewise_i2c = bytewise;
    (void)mt9v034_init(dev, &hal, &cfg);
}

static int test_init_probe_mono_and_rgb(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    mt9v034_hal_t hal = mock_mt9v034_get_hal(&mock);
    mt9v034_config_t cfg;
    mt9v034_config_default(&cfg);

    /* Monochrome probe */
    mock_mt9v034_init(&mock, MT9V034_I2C_ADDR7_00, 0x1324U, false);
    ASSERT_EQ(mt9v034_init(&dev, &hal, &cfg), MT9V034_OK);
    ASSERT_EQ(dev.chip_version, 0x1324U);
    ASSERT_EQ(dev.cfa_type, MT9V034_CFA_MONOCHROME);
    ASSERT_EQ(mock.reset_pulses, 1U);
    ASSERT_TRUE(mock.oe_high);
    ASSERT_EQ(mock.regs[MT9V034_REG_RESERVED_20], 0x03C7U);
    ASSERT_EQ(mock.regs[MT9V034_REG_RESERVED_13], 0x2D2EU);
    ASSERT_EQ(mock.regs[MT9V034_REG_RESERVED_24], 0x001BU);
    ASSERT_EQ(mock.regs[MT9V034_REG_RESERVED_2B], 0x0003U);
    ASSERT_EQ(mock.regs[MT9V034_REG_RESERVED_2F], 0x0003U);
    ASSERT_EQ((mock.regs[MT9V034_REG_HDR_COLOR_CTRL] & MT9V034_COLOR_MODE_EN), 0U);
    ASSERT_EQ((mock.regs[MT9V034_REG_LVDS_PWR_DOWN] & MT9V034_LVDS_PWR_DOWN_BIT),
              MT9V034_LVDS_PWR_DOWN_BIT);

    /* RGB Bayer probe enables R0x0F[1] Color bit for valid DPC */
    mock_mt9v034_init(&mock, MT9V034_I2C_ADDR7_01, 0x1324U, true);
    cfg.i2c_addr_7bit = MT9V034_I2C_ADDR7_01;
    ASSERT_EQ(mt9v034_init(&dev, &hal, &cfg), MT9V034_OK);
    ASSERT_EQ(dev.cfa_type, MT9V034_CFA_RGB_BAYER);
    ASSERT_EQ((mock.regs[MT9V034_REG_HDR_COLOR_CTRL] & MT9V034_COLOR_MODE_EN),
              MT9V034_COLOR_MODE_EN);
    return 0;
}

static int test_bytewise_0xf0_i2c_protocol(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    setup_default_dev(&mock, &dev, false, true);

    ASSERT_TRUE(dev.initialized);
    ASSERT_EQ(mt9v034_write_reg(&dev, MT9V034_REG_WIN_WIDTH_A, 0x0280U),
              MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_WIN_WIDTH_A], 0x0280U);

    uint16_t readback = 0U;
    ASSERT_EQ(mt9v034_read_reg(&dev, MT9V034_REG_WIN_WIDTH_A, &readback),
              MT9V034_OK);
    ASSERT_EQ(readback, 0x0280U);
    return 0;
}

static int test_rmw_preserves_unspecified_bits(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    setup_default_dev(&mock, &dev, false, false);

    /* R0x2C had 0xA504 at power-on; changing VREF must preserve 0xA500. */
    ASSERT_EQ(mt9v034_set_adc_vref(&dev, MT9V034_VREF_1_6V), MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_ADC_VREF], 0xA506U);

    /* R0x0D had 0xFF00; updating Read Mode A must preserve 0xFF00. */
    mt9v034_read_mode_t rm = {
        .show_dark_cols = false,
        .show_dark_rows = false,
        .col_flip = true,
        .row_flip = true,
        .col_bin = MT9V034_BIN_1X,
        .row_bin = MT9V034_BIN_1X
    };
    ASSERT_EQ(mt9v034_set_read_mode(&dev, MT9V034_CTX_A, &rm), MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_READ_MODE_A], 0xFF30U);

    /* R0x07 had 0x0388 ([9]=1, [8:3]=0x11, [2:0]=0); disabling DPC preserves [8:3]. */
    ASSERT_EQ(mt9v034_set_dpc_enable(&dev, false), MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_CHIP_CONTROL], 0x0188U);

    /* R0x72 had 0x5500; inverting PIXCLK & setting XOR preserves other bits. */
    ASSERT_EQ(mt9v034_set_pixclk_lv_ctrl(&dev, true, MT9V034_LV_XOR), MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_PIXCLK_LV_CTRL], 0x5518U);
    return 0;
}

static int test_trap1_row_time_floor_and_hblank(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    setup_default_dev(&mock, &dev, false, false);

    /* Width 640 + HBlank 61 = 701 < 704 -> must fail. */
    mt9v034_window_t bad_win = {
        .col_start = 4U, .row_start = 4U,
        .width = 640U, .height = 480U,
        .hblank = 61U, .vblank = 45U
    };
    ASSERT_EQ(mt9v034_set_window(&dev, MT9V034_CTX_A, &bad_win),
              MT9V034_ERR_ROW_TIME_TOO_SHORT);

    /* Width 640 + HBlank 64 = 704 -> valid. */
    bad_win.hblank = 64U;
    ASSERT_EQ(mt9v034_set_window(&dev, MT9V034_CTX_A, &bad_win), MT9V034_OK);

    /* Enabling Col Bin 4 requires HBlank >= 91 -> rejected with HBlank=64. */
    mt9v034_read_mode_t bin4 = { .col_bin = MT9V034_BIN_4X };
    ASSERT_EQ(mt9v034_set_read_mode(&dev, MT9V034_CTX_A, &bin4),
              MT9V034_ERR_ROW_TIME_TOO_SHORT);

    bad_win.hblank = 91U;
    ASSERT_EQ(mt9v034_set_window(&dev, MT9V034_CTX_A, &bad_win), MT9V034_OK);
    ASSERT_EQ(mt9v034_set_read_mode(&dev, MT9V034_CTX_A, &bin4), MT9V034_OK);
    return 0;
}

static int test_trap2_rnc_requires_dark_cols(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    setup_default_dev(&mock, &dev, false, false);

    /* R0x0D[7] == 0 initially -> enabling RNC must fail. */
    ASSERT_EQ(mt9v034_set_rnc_enable(&dev, MT9V034_CTX_A, true),
              MT9V034_ERR_RNC_REQUIRES_DARK_COLS);

    /* Enable Show Dark Columns on Context A, then enable RNC. */
    mt9v034_read_mode_t rm = { .show_dark_cols = true };
    ASSERT_EQ(mt9v034_set_read_mode(&dev, MT9V034_CTX_A, &rm), MT9V034_OK);
    ASSERT_EQ(mt9v034_set_rnc_enable(&dev, MT9V034_CTX_A, true), MT9V034_OK);

    /* Trying to clear Show Dark Columns while RNC is active must fail. */
    rm.show_dark_cols = false;
    ASSERT_EQ(mt9v034_set_read_mode(&dev, MT9V034_CTX_A, &rm),
              MT9V034_ERR_RNC_REQUIRES_DARK_COLS);
    return 0;
}

static int test_trap3_interlaced_binning_conflict(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    setup_default_dev(&mock, &dev, false, false);

    /* Enable interlaced scan, then try to enable 2x row binning. */
    ASSERT_EQ(mt9v034_set_scan_mode(&dev, MT9V034_SCAN_MODE_INTERLACED),
              MT9V034_OK);
    mt9v034_read_mode_t rm = { .row_bin = MT9V034_BIN_2X };
    ASSERT_EQ(mt9v034_set_read_mode(&dev, MT9V034_CTX_A, &rm),
              MT9V034_ERR_INTERLACED_BINNING_CONFLICT);

    /* Back to progressive, enable binning, then try interlaced -> conflict. */
    ASSERT_EQ(mt9v034_set_scan_mode(&dev, MT9V034_SCAN_MODE_PROGRESSIVE),
              MT9V034_OK);
    ASSERT_EQ(mt9v034_set_read_mode(&dev, MT9V034_CTX_A, &rm), MT9V034_OK);
    ASSERT_EQ(mt9v034_set_scan_mode(&dev, MT9V034_SCAN_MODE_INTERLACED),
              MT9V034_ERR_INTERLACED_BINNING_CONFLICT);
    return 0;
}

static int test_trap4_register_lock_protection(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    setup_default_dev(&mock, &dev, false, false);

    /* Lock Read Mode only (0xDEAF) */
    ASSERT_EQ(mt9v034_set_register_lock(&dev, MT9V034_LOCK_READ_ONLY),
              MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_REG_LOCK], 0xDEAFU);

    mt9v034_read_mode_t rm = { .col_flip = true };
    ASSERT_EQ(mt9v034_set_read_mode(&dev, MT9V034_CTX_A, &rm),
              MT9V034_ERR_LOCKED);
    /* Other registers still writable. */
    ASSERT_EQ(mt9v034_set_adc_vref(&dev, MT9V034_VREF_1_5V), MT9V034_OK);

    /* Lock ALL (0xDEAD) */
    ASSERT_EQ(mt9v034_set_register_lock(&dev, MT9V034_LOCK_FULL), MT9V034_OK);
    ASSERT_EQ(mt9v034_set_adc_vref(&dev, MT9V034_VREF_1_4V),
              MT9V034_ERR_LOCKED);

    /* Unlock (0xBEEF) restores writes */
    ASSERT_EQ(mt9v034_set_register_lock(&dev, MT9V034_LOCK_NONE), MT9V034_OK);
    ASSERT_EQ(mt9v034_set_read_mode(&dev, MT9V034_CTX_A, &rm), MT9V034_OK);
    return 0;
}

static int test_trap5_manual_exp_gain_vs_aec_agc(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    setup_default_dev(&mock, &dev, false, false);

    /* AEC & AGC are ON by default -> manual writes must return error. */
    mt9v034_exposure_t exp = { .coarse_rows = 100U, .fine_clocks = 0U };
    ASSERT_EQ(mt9v034_set_manual_exposure(&dev, MT9V034_CTX_A, &exp),
              MT9V034_ERR_AEC_ACTIVE);
    ASSERT_EQ(mt9v034_set_manual_analog_gain(&dev, MT9V034_CTX_A, 0x0020U),
              MT9V034_ERR_AGC_ACTIVE);

    /* Disable AEC & AGC, then test manual exposure & Table 8 R0x20 short fix */
    ASSERT_EQ(mt9v034_set_aec_agc_enable(&dev, MT9V034_CTX_A, false, false),
              MT9V034_OK);
    ASSERT_EQ(mt9v034_set_manual_exposure(&dev, MT9V034_CTX_A, &exp),
              MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_RESERVED_20], 0x03C7U);

    mt9v034_exposure_t short_exp = { .coarse_rows = 0U, .fine_clocks = 200U };
    ASSERT_EQ(mt9v034_set_manual_exposure(&dev, MT9V034_CTX_A, &short_exp),
              MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_RESERVED_20], 0x01C7U);

    uint16_t applied_reg = 0U;
    ASSERT_EQ(mt9v034_set_manual_analog_gain_x1000(&dev, MT9V034_CTX_A, 2500U,
                                                   &applied_reg),
              MT9V034_OK);
    ASSERT_EQ(applied_reg, 0x0028U);
    ASSERT_EQ(mock.regs[MT9V034_REG_ANALOG_GAIN_A], 0x0028U);
    return 0;
}

static int test_timing_and_gain_conversions(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    setup_default_dev(&mock, &dev, false, false);

    /* Default 752x480, HBlank=94, VBlank=45 @ 26.66 MHz -> 444,154 clk, ~60 fps */
    mt9v034_window_t win;
    mt9v034_timing_info_t info;
    ASSERT_EQ(mt9v034_get_window(&dev, MT9V034_CTX_A, &win), MT9V034_OK);
    ASSERT_EQ(mt9v034_compute_timing(&dev, &win, NULL, &info), MT9V034_OK);
    ASSERT_EQ(info.row_time_clks, 846U);
    ASSERT_EQ(info.frame_time_clks, 444154U);
    ASSERT_TRUE(!info.long_integration_ext);
    ASSERT_TRUE(info.fps_x100 >= 6000U && info.fps_x100 <= 6005U);

    /* Long integration mode: coarse=600 > 480 + 45 - 2 */
    mt9v034_exposure_t long_exp = { .coarse_rows = 600U, .fine_clocks = 100U };
    ASSERT_EQ(mt9v034_compute_timing(&dev, &win, &long_exp, &info), MT9V034_OK);
    ASSERT_TRUE(info.long_integration_ext);
    ASSERT_EQ(info.frame_time_clks, (602U * 846U) + 100U + 4U);

    /* Analog gain table verification */
    ASSERT_EQ(mt9v034_gain_x1000_to_reg(1000U), 0x0010U);
    ASSERT_EQ(mt9v034_gain_x1000_to_reg(1250U), 0x0014U);
    ASSERT_EQ(mt9v034_gain_x1000_to_reg(1500U), 0x0018U);
    ASSERT_EQ(mt9v034_gain_x1000_to_reg(1938U), 0x001FU);
    ASSERT_EQ(mt9v034_gain_x1000_to_reg(2000U), 0x0020U);
    ASSERT_EQ(mt9v034_gain_x1000_to_reg(4000U), 0x0040U);
    /* Odd value above 32 holds previous even gain */
    ASSERT_EQ(mt9v034_reg_to_gain_x1000(33U), 2000U);

    /* Digital tile gain nibble verification */
    ASSERT_EQ(mt9v034_tile_gain_x100_to_nibble(100U), 0x04U);
    ASSERT_EQ(mt9v034_tile_gain_x100_to_nibble(375U), 0x0FU);
    ASSERT_EQ(mt9v034_nibble_to_tile_gain_x100(0x04U), 100U);
    return 0;
}

static int test_hdr_blc_tiles_lvds_standby_context(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    mock_mt9v034_init(&mock, MT9V034_I2C_ADDR7_00, 0x1324U, false);
    mt9v034_hal_t hal = mock_mt9v034_get_hal(&mock);
    mt9v034_config_t cfg;
    mt9v034_config_default(&cfg);
    cfg.ctx_switch_mask = (1U << 15);
    ASSERT_EQ(mt9v034_init(&dev, &hal, &cfg), MT9V034_OK);

    /* HDR Context B */
    mt9v034_hdr_cfg_t hdr = {
        .enable = true,
        .auto_knee = true,
        .t2_exponent = 4U,
        .t3_exponent = 6U,
        .v_step = { 28U, 24U, 20U, 16U }
    };
    ASSERT_EQ(mt9v034_configure_hdr(&dev, MT9V034_CTX_B, &hdr), MT9V034_OK);
    ASSERT_EQ((mock.regs[MT9V034_REG_HDR_COLOR_CTRL] & MT9V034_HDR_ENABLE_B),
              MT9V034_HDR_ENABLE_B);
    ASSERT_EQ((mock.regs[MT9V034_REG_SW_CTRL_B] & 0x01FFU), 0x0164U);

    /* BLC manual override */
    mt9v034_blc_cfg_t blc = {
        .manual_override = true,
        .temporal_lpf = 3U,
        .manual_calib = -10,
        .dark_thresh = 0x0402U,
        .step_size = 2U
    };
    ASSERT_EQ(mt9v034_configure_blc(&dev, &blc), MT9V034_OK);
    mt9v034_blc_status_t blc_st;
    ASSERT_EQ(mt9v034_read_blc_status(&dev, &blc_st), MT9V034_OK);
    ASSERT_EQ(blc_st.calib_val, -10);
    ASSERT_EQ(blc_st.offset_uv, -2500);

    /* Tiled digital gain on both Context A and Context B in shared reg 0x80 */
    ASSERT_EQ(mt9v034_set_tile_gain(&dev, MT9V034_CTX_A, 0U, 0x08U), MT9V034_OK);
    ASSERT_EQ(mt9v034_set_tile_gain(&dev, MT9V034_CTX_B, 0U, 0x0CU), MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_TILED_DGAIN_BASE], 0x0C08U);

    /* Context switching */
    ASSERT_EQ(mt9v034_select_context(&dev, MT9V034_CTX_B), MT9V034_OK);
    ASSERT_EQ((mock.regs[MT9V034_REG_CHIP_CONTROL] & (1U << 15)), (1U << 15));

    /* Standby entry must temporarily power LVDS, wait >= 1 frame, then restore */
    ASSERT_EQ(mt9v034_enter_standby(&dev), MT9V034_OK);
    ASSERT_TRUE(mock.standby_high);
    ASSERT_EQ((mock.regs[MT9V034_REG_LVDS_PWR_DOWN] & MT9V034_LVDS_PWR_DOWN_BIT),
              0U);
    /* I2C blocked while in standby */
    uint16_t dummy = 0U;
    ASSERT_EQ(mt9v034_read_reg(&dev, MT9V034_REG_CHIP_VERSION, &dummy),
              MT9V034_ERR_STANDBY);

    ASSERT_EQ(mt9v034_exit_standby(&dev), MT9V034_OK);
    ASSERT_TRUE(!mock.standby_high);
    ASSERT_EQ((mock.regs[MT9V034_REG_LVDS_PWR_DOWN] & MT9V034_LVDS_PWR_DOWN_BIT),
              MT9V034_LVDS_PWR_DOWN_BIT);

    /* Monitor mode */
    ASSERT_EQ(mt9v034_configure_monitor_mode(&dev, true, 12U), MT9V034_OK);
    ASSERT_EQ(mock.regs[MT9V034_REG_MONITOR_FRAMES], 12U);
    ASSERT_EQ((mock.regs[MT9V034_REG_MONITOR_ENABLE] & 0x0001U), 1U);
    return 0;
}

static int test_interlaced_vblank_aec_cfg_exposure_us_and_lvds(void)
{
    mock_mt9v034_t mock;
    mt9v034_t dev;
    setup_default_dev(&mock, &dev, false, false);

    /* Interlaced mode requires VBlank - FieldBlank >= 4 (default VBlank=45). */
    ASSERT_EQ(mt9v034_set_scan_mode(&dev, MT9V034_SCAN_MODE_INTERLACED),
              MT9V034_OK);
    ASSERT_EQ(mt9v034_set_field_blanking(&dev, 42U), MT9V034_ERR_VBLANK_TOO_SMALL);
    ASSERT_EQ(mt9v034_set_field_blanking(&dev, 41U), MT9V034_OK);
    ASSERT_EQ(mt9v034_set_scan_mode(&dev, MT9V034_SCAN_MODE_PROGRESSIVE),
              MT9V034_OK);

    /* Configure AEC/AGC limits & read back status registers. */
    mt9v034_aec_agc_cfg_t aec_cfg = {
        .aec_enable = true,
        .agc_enable = true,
        .desired_bin = 48U,
        .exp_skip = 1U,
        .exp_lpf = 2U,
        .gain_skip = 1U,
        .max_gain_reg = 48U,
        .min_exp_rows = 2U,
        .max_exp_rows = 480U,
        .hist_pixel_cnt = 45000U
    };
    ASSERT_EQ(mt9v034_configure_aec_agc(&dev, MT9V034_CTX_A, &aec_cfg),
              MT9V034_OK);
    mt9v034_aec_agc_status_t aec_st;
    ASSERT_EQ(mt9v034_read_aec_agc_status(&dev, &aec_st), MT9V034_OK);
    ASSERT_EQ(aec_st.cur_agc_gain_reg, 0x0018U);
    ASSERT_EQ(aec_st.cur_agc_gain_x1000, 1500U);
    ASSERT_EQ(aec_st.cur_aec_exp_rows, 0x0100U);
    ASSERT_EQ(aec_st.cur_bin, 0x002AU);

    /* Manual exposure in microseconds (~1000 us @ 26.66 MHz, row=846 clk). */
    ASSERT_EQ(mt9v034_set_aec_agc_enable(&dev, MT9V034_CTX_A, false, false),
              MT9V034_OK);
    mt9v034_exposure_t applied;
    ASSERT_EQ(mt9v034_set_manual_exposure_us(&dev, MT9V034_CTX_A, 1000U,
                                             &applied),
              MT9V034_OK);
    /* 1000 us * 26.66 MHz = 26,660 clks = 31 * 846 + 434 */
    ASSERT_EQ(applied.coarse_rows, 31U);
    ASSERT_EQ(applied.fine_clocks, 434U);

    /* LVDS stand-alone 10-bit enable & Profile A restore */
    mt9v034_lvds_cfg_t lvds = {
        .enable = true,
        .clock_enable = true,
        .data_power_down = false,
        .width = MT9V034_LVDS_10BIT_RAW
    };
    ASSERT_EQ(mt9v034_configure_lvds(&dev, &lvds), MT9V034_OK);
    ASSERT_EQ((mock.regs[MT9V034_REG_LVDS_PWR_DOWN] & MT9V034_LVDS_PWR_DOWN_BIT),
              0U);
    ASSERT_EQ((mock.regs[MT9V034_REG_LVDS_10BIT_CTRL] & MT9V034_LVDS_USE_10BIT_BIT),
              MT9V034_LVDS_USE_10BIT_BIT);

    ASSERT_EQ(mt9v034_apply_profile_vga60_parallel(&dev, true), MT9V034_OK);
    ASSERT_EQ((mock.regs[MT9V034_REG_LVDS_PWR_DOWN] & MT9V034_LVDS_PWR_DOWN_BIT),
              MT9V034_LVDS_PWR_DOWN_BIT);
    ASSERT_EQ((mock.regs[MT9V034_REG_AEC_AGC_ENABLE] & 0x0003U), 0x0003U);
    return 0;
}

int main(void)
{
    RUN_TEST(test_init_probe_mono_and_rgb);
    RUN_TEST(test_bytewise_0xf0_i2c_protocol);
    RUN_TEST(test_rmw_preserves_unspecified_bits);
    RUN_TEST(test_trap1_row_time_floor_and_hblank);
    RUN_TEST(test_trap2_rnc_requires_dark_cols);
    RUN_TEST(test_trap3_interlaced_binning_conflict);
    RUN_TEST(test_trap4_register_lock_protection);
    RUN_TEST(test_trap5_manual_exp_gain_vs_aec_agc);
    RUN_TEST(test_timing_and_gain_conversions);
    RUN_TEST(test_hdr_blc_tiles_lvds_standby_context);
    RUN_TEST(test_interlaced_vblank_aec_cfg_exposure_us_and_lvds);

    printf("\nSummary: %d/%d tests passed.\n",
           g_tests_run - g_tests_failed, g_tests_run);
    return (g_tests_failed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
