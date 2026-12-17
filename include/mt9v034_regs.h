/**
 * @file mt9v034_regs.h
 * @brief Register map, bitfields, and bus constants for the onsemi MT9V034
 *        1/3-inch Wide-VGA CMOS global shutter image sensor.
 *
 * Verified against onsemi MT9V034/D Rev. 9 (July 2026) and the accompanying
 * MT9V034 Register Map & Driver Register Write guides.
 *
 * Note on unspecified bits: Several MT9V034 registers contain reserved or
 * datasheet-omitted bitfields. Always use read-modify-write (RMW) when updating
 * individual bitfields so reserved bits are preserved.
 */

#ifndef MT9V034_REGS_H
#define MT9V034_REGS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Two-Wire Serial (I2C-Compatible) Slave Addresses {S_CTRL_ADR1, S_CTRL_ADR0}
 * ============================================================================ */

#define MT9V034_I2C_ADDR7_00        0x48U /* 8-bit W: 0x90, R: 0x91 */
#define MT9V034_I2C_ADDR7_01        0x4CU /* 8-bit W: 0x98, R: 0x99 */
#define MT9V034_I2C_ADDR7_10        0x58U /* 8-bit W: 0xB0, R: 0xB1 */
#define MT9V034_I2C_ADDR7_11        0x5CU /* 8-bit W: 0xB8, R: 0xB9 */

#define MT9V034_I2C_ADDR8_W(addr7)  ((uint8_t)(((uint8_t)(addr7)) << 1U))
#define MT9V034_I2C_ADDR8_R(addr7)  ((uint8_t)((((uint8_t)(addr7)) << 1U) | 0x01U))

/* ============================================================================
 * Clock, Array, and Timing Hardware Limits
 * ============================================================================ */

#define MT9V034_SYSCLK_MIN_HZ       13000000UL
#define MT9V034_SYSCLK_TYP_HZ       26660000UL
#define MT9V034_SYSCLK_MAX_HZ       27000000UL

#define MT9V034_ACTIVE_WIDTH_MAX    752U
#define MT9V034_ACTIVE_HEIGHT_MAX   480U
#define MT9V034_COL_START_MIN       4U
#define MT9V034_ROW_START_MIN       4U

#define MT9V034_ROW_TIME_MIN_CLK    704U
#define MT9V034_HBLANK_MIN_NORM     61U
#define MT9V034_HBLANK_MIN_BIN2     71U
#define MT9V034_HBLANK_MIN_BIN4     91U
#define MT9V034_VBLANK_MIN_ROWS     4U
#define MT9V034_VBLANK_SLAVE_REC    4U
#define MT9V034_FINE_SHUTTER_MAX    1774U

#define MT9V034_DEFAULT_WIDTH       752U
#define MT9V034_DEFAULT_HEIGHT      480U
#define MT9V034_DEFAULT_HBLANK      94U
#define MT9V034_DEFAULT_VBLANK      45U

/* Mandatory reset / wake cycle minimums */
#define MT9V034_RESET_PULSE_MIN_NS  750U
#define MT9V034_POST_RESET_SYSCLKS  20U /* >= 10 for I2C, >= 20 before active */
#define MT9V034_POST_WAKE_SYSCLKS   10U

/* ============================================================================
 * Global, Control, Identification & Lock Registers
 * ============================================================================ */

#define MT9V034_REG_CHIP_VERSION    0x00U /* RO: Silicon version identifier */
#define MT9V034_REG_CHIP_CONTROL    0x07U /* RW (RMW): DPC, scan mode, ctx sw */
#define MT9V034_REG_SOFT_RESET      0x0CU /* RW (self-clr): [0] logic, [1] AEC/AGC */
#define MT9V034_REG_LED_OUT_CTRL    0x1BU /* RW (RMW): [0] disable, [1] invert */
#define MT9V034_REG_ADC_VREF        0x2CU /* RW (RMW): [2:0] VREF (def 0x0004) */
#define MT9V034_REG_CFA_ID          0x6BU /* RO: CFA type identification */
#define MT9V034_REG_ROW_NOISE_CONST 0x71U /* RW: [9:0] positive offset */
#define MT9V034_REG_PIXCLK_LV_CTRL  0x72U /* RW (RMW): [4] inv PIXCLK, [3:2] LV */
#define MT9V034_REG_FIELD_BLANKING  0xBFU /* RW: [7:0] interlaced field blank */
#define MT9V034_REG_MONITOR_FRAMES  0xC0U /* RW: frames per wake cycle */
#define MT9V034_REG_MONITOR_ENABLE  0xD9U /* RW (RMW): [0] monitor mode enable */
#define MT9V034_REG_BYTEWISE_ADDR   0xF0U /* RW: LSB for 8-bit I2C transactions */
#define MT9V034_REG_REG_LOCK        0xFEU /* RW: register lock key */

/* Lock keys for MT9V034_REG_REG_LOCK (0xFE) */
#define MT9V034_LOCK_UNLOCK_ALL     0xBEEFU /* Power-up default: all unlocked */
#define MT9V034_LOCK_READ_MODE      0xDEAFU /* Lock 0x0D and 0x0E only */
#define MT9V034_LOCK_ALL            0xDEADU /* Lock all registers except 0xFE */

/* CFA Identification values in MT9V034_REG_CFA_ID (0x6B) */
#define MT9V034_CFA_MASK_HI         0x0E00U /* Bits [11:9] */
#define MT9V034_CFA_SHIFT_HI        9U
#define MT9V034_CFA_MASK_LO         0x01FFU /* Bits [8:0] */
#define MT9V034_CFA_HI_RGB          6U
#define MT9V034_CFA_HI_MONO         0U
#define MT9V034_CFA_LO_EXPECTED     4U

/* Chip Control (0x07) documented bitfields */
#define MT9V034_CHIP_CTRL_DPC_EN    (1U << 9) /* [9] Defective pixel correction */
#define MT9V034_CHIP_CTRL_SCAN_MASK 0x0007U   /* [2:0] Scan mode */
#define MT9V034_SCAN_PROGRESSIVE    0U
#define MT9V034_SCAN_INTERLACED     1U
#define MT9V034_SCAN_SINGLE_FIELD   2U

/* Soft Reset (0x0C) bitfields */
#define MT9V034_SOFT_RESET_LOGIC    (1U << 0)
#define MT9V034_SOFT_RESET_AEC_AGC  (1U << 1)

/* LED_OUT Control (0x1B) bitfields */
#define MT9V034_LED_OUT_DISABLE     (1U << 0) /* 0=HIGH during exposure */
#define MT9V034_LED_OUT_INVERT      (1U << 1) /* 1=invert polarity */

/* ADC Voltage Reference (0x2C) bitfields */
#define MT9V034_ADC_VREF_MASK       0x0007U /* [2:0] */
#define MT9V034_ADC_VREF_1V0        0U
#define MT9V034_ADC_VREF_1V1        1U
#define MT9V034_ADC_VREF_1V2        2U
#define MT9V034_ADC_VREF_1V3        3U
#define MT9V034_ADC_VREF_1V4        4U /* Default: 1 mV / LSB */
#define MT9V034_ADC_VREF_1V5        5U
#define MT9V034_ADC_VREF_1V6        6U
#define MT9V034_ADC_VREF_2V1        7U

/* PIXCLK / LINE_VALID Control (0x72) bitfields */
#define MT9V034_PIXCLK_INVERT       (1U << 4)
#define MT9V034_LV_FMT_MASK         0x000CU /* [3:2] */
#define MT9V034_LV_FMT_SHIFT        2U

/* ============================================================================
 * Context A & Context B Registers
 * ============================================================================ */

#define MT9V034_REG_COL_START_A     0x01U
#define MT9V034_REG_ROW_START_A     0x02U
#define MT9V034_REG_WIN_HEIGHT_A    0x03U
#define MT9V034_REG_WIN_WIDTH_A     0x04U
#define MT9V034_REG_HBLANK_A        0x05U
#define MT9V034_REG_VBLANK_A        0x06U
#define MT9V034_REG_SW1_COARSE_A    0x08U
#define MT9V034_REG_SW2_COARSE_A    0x09U
#define MT9V034_REG_SW_CTRL_A       0x0AU
#define MT9V034_REG_SW_TOTAL_A      0x0BU
#define MT9V034_REG_READ_MODE_A     0x0DU
#define MT9V034_REG_SW1_FINE_A      0xD3U
#define MT9V034_REG_SW2_FINE_A      0xD4U
#define MT9V034_REG_SW_TOTAL_FINE_A 0xD5U
#define MT9V034_REG_V1_CTRL_A       0x31U
#define MT9V034_REG_V2_CTRL_A       0x32U
#define MT9V034_REG_V3_CTRL_A       0x33U
#define MT9V034_REG_V4_CTRL_A       0x34U
#define MT9V034_REG_ANALOG_GAIN_A   0x35U

#define MT9V034_REG_COL_START_B     0xC9U
#define MT9V034_REG_ROW_START_B     0xCAU
#define MT9V034_REG_WIN_HEIGHT_B    0xCBU
#define MT9V034_REG_WIN_WIDTH_B     0xCCU
#define MT9V034_REG_HBLANK_B        0xCDU
#define MT9V034_REG_VBLANK_B        0xCEU
#define MT9V034_REG_SW1_COARSE_B    0xCFU
#define MT9V034_REG_SW2_COARSE_B    0xD0U
#define MT9V034_REG_SW_CTRL_B       0xD1U
#define MT9V034_REG_SW_TOTAL_B      0xD2U
#define MT9V034_REG_READ_MODE_B     0x0EU
#define MT9V034_REG_SW1_FINE_B      0xD6U
#define MT9V034_REG_SW2_FINE_B      0xD7U
#define MT9V034_REG_SW_TOTAL_FINE_B 0xD8U
#define MT9V034_REG_V1_CTRL_B       0x39U
#define MT9V034_REG_V2_CTRL_B       0x3AU
#define MT9V034_REG_V3_CTRL_B       0x3BU
#define MT9V034_REG_V4_CTRL_B       0x3CU
#define MT9V034_REG_ANALOG_GAIN_B   0x36U

/* Shared dual-context bitfield registers */
#define MT9V034_REG_HDR_COLOR_CTRL  0x0FU /* [0] HDR_A, [1] Color, [8] HDR_B */
#define MT9V034_REG_ADC_RES_CTRL    0x1CU /* A:[1:0], B:[9:8] */
#define MT9V034_REG_RNC_CTRL_1      0x70U /* A:[1:0], B:[9:8] */
#define MT9V034_REG_TILED_DGAIN_BASE 0x80U /* 0x80..0x98: A:[3:0], B:[11:8] */
#define MT9V034_TILED_DGAIN_COUNT   25U
#define MT9V034_REG_AEC_AGC_ENABLE  0xAFU /* A:[1:0], B:[9:8] */

/* Coarse Shutter Width Control (0x0A / 0xD1) bitfields */
#define MT9V034_SW_CTRL_AUTO_KNEE   (1U << 8)
#define MT9V034_SW_CTRL_T3_EXP_MASK 0x00F0U /* [7:4] */
#define MT9V034_SW_CTRL_T3_EXP_SHIFT 4U
#define MT9V034_SW_CTRL_T2_EXP_MASK 0x000FU /* [3:0] */
#define MT9V034_SW_CTRL_T2_EXP_SHIFT 0U

/* Read Mode (0x0D / 0x0E) bitfields */
#define MT9V034_READ_MODE_DARK_COLS (1U << 7) /* Context A only */
#define MT9V034_READ_MODE_DARK_ROWS (1U << 6) /* Context A only */
#define MT9V034_READ_MODE_COL_FLIP  (1U << 5)
#define MT9V034_READ_MODE_ROW_FLIP  (1U << 4)
#define MT9V034_READ_MODE_CBIN_MASK 0x000CU /* [3:2] */
#define MT9V034_READ_MODE_CBIN_SHIFT 2U
#define MT9V034_READ_MODE_RBIN_MASK 0x0003U /* [1:0] */
#define MT9V034_READ_MODE_RBIN_SHIFT 0U
#define MT9V034_READ_MODE_CTX_A_MASK 0x00FFU
#define MT9V034_READ_MODE_CTX_B_MASK 0x003FU

/* HDR / Color Control (0x0F) bitfields */
#define MT9V034_HDR_ENABLE_A        (1U << 0)
#define MT9V034_COLOR_MODE_EN       (1U << 1)
#define MT9V034_HDR_ENABLE_B        (1U << 8)

/* Analog Gain (0x35 / 0x36) limits */
#define MT9V034_ANALOG_GAIN_MASK    0x007FU /* [6:0] */
#define MT9V034_ANALOG_GAIN_MIN     16U     /* 1.0x (0x0010) */
#define MT9V034_ANALOG_GAIN_MAX     64U     /* 4.0x (0x0040) */

/* V1-V4 HDR Step Voltage mask */
#define MT9V034_HDR_VSTEP_MASK      0x003FU /* [5:0] */

/* AEC/AGC Enable (0xAF) bitfields */
#define MT9V034_AEC_ENABLE_A        (1U << 0)
#define MT9V034_AGC_ENABLE_A        (1U << 1)
#define MT9V034_AEC_ENABLE_B        (1U << 8)
#define MT9V034_AGC_ENABLE_B        (1U << 9)

/* ============================================================================
 * Table 8 Recommended Reserved Tuning Registers
 * ============================================================================ */

#define MT9V034_REG_RESERVED_13     0x13U
#define MT9V034_REG_RESERVED_20     0x20U
#define MT9V034_REG_RESERVED_24     0x24U
#define MT9V034_REG_RESERVED_2B     0x2BU
#define MT9V034_REG_RESERVED_2F     0x2FU

#define MT9V034_REC_VAL_13          0x2D2EU /* Column FPN tuning */
#define MT9V034_REC_VAL_20_HDR      0x03C7U /* HDR / low-fps improvement */
#define MT9V034_REC_VAL_20_SHORT    0x01C7U /* If coarse==0 && fine<456 */
#define MT9V034_REC_VAL_24          0x001BU /* Dark offset fix for R0x20[9]=1 */
#define MT9V034_REC_VAL_2B          0x0003U /* Column FPN tuning */
#define MT9V034_REC_VAL_2F          0x0003U /* Near-saturation FPN tuning */

/* ============================================================================
 * Black Level Calibration (BLC), Tile Coordinates, AEC/AGC & LVDS Registers
 * ============================================================================ */

#define MT9V034_REG_BLC_FRAME_DARK_AVG 0x42U /* RO */
#define MT9V034_REG_BLC_DARK_THRESH    0x46U /* RW: Low / High thresholds */
#define MT9V034_REG_BLC_CTRL           0x47U /* RW (RMW): [7:5] LPF, [0] manual */
#define MT9V034_REG_BLC_CALIB_VAL      0x48U /* RW/RO: 8-bit signed * 0.25 mV */
#define MT9V034_REG_BLC_STEP_SIZE      0x4CU /* RW: def 2 LSB */

#define MT9V034_BLC_CTRL_MANUAL        (1U << 0)
#define MT9V034_BLC_CTRL_LPF_MASK      0x00E0U /* [7:5] */
#define MT9V034_BLC_CTRL_LPF_SHIFT     5U

#define MT9V034_REG_TILE_X_BASE        0x99U /* 0x99..0x9E: X0/5..X5/5 */
#define MT9V034_REG_TILE_Y_BASE        0x9FU /* 0x9F..0xA4: Y0/5..Y5/5 */
#define MT9V034_TILE_COORD_COUNT       6U

#define MT9V034_REG_AEC_DESIRED_BIN    0xA5U /* RW */
#define MT9V034_REG_AEC_EXP_SKIP       0xA6U /* RW */
#define MT9V034_REG_AEC_EXP_LPF        0xA8U /* RW */
#define MT9V034_REG_AGC_GAIN_SKIP      0xA9U /* RW */
#define MT9V034_REG_AGC_MAX_GAIN       0xABU /* RW: Max gain (16..63) & LPF */
#define MT9V034_REG_AEC_MIN_EXP        0xACU /* RW */
#define MT9V034_REG_AEC_MAX_EXP        0xADU /* RW (text p.18 cites 0xAD) */
#define MT9V034_REG_AEC_MAX_EXP_FIG28  0xBDU /* RW (Fig. 28 labels 0xBD) */
#define MT9V034_REG_HIST_PX_COUNT      0xB0U /* RW */

#define MT9V034_REG_LVDS_PWR_DOWN      0xB1U /* RW (RMW): [1]=1 power down */
#define MT9V034_REG_LVDS_CLK_PWDN      0xB2U /* RW (RMW): [4]=1 clk power down */
#define MT9V034_REG_LVDS_DATA_PWDN     0xB3U /* RW (RMW): [4] data power down */
#define MT9V034_REG_LVDS_10BIT_CTRL    0xB6U /* RW (RMW): [0]=0 (8b), 1 (10b) */

#define MT9V034_LVDS_PWR_DOWN_BIT      (1U << 1)
#define MT9V034_LVDS_CLK_PWDN_BIT      (1U << 4)
#define MT9V034_LVDS_DATA_PWDN_BIT     (1U << 4)
#define MT9V034_LVDS_USE_10BIT_BIT     (1U << 0)

#define MT9V034_REG_CUR_AGC_GAIN       0xBAU /* RO: 16..63 (divide by 16) */
#define MT9V034_REG_CUR_AEC_EXP        0xBBU /* RO: 1..2047 rows */
#define MT9V034_REG_CUR_BIN            0xBCU /* RO: measured luminance bin */

#ifdef __cplusplus
}
#endif

#endif /* MT9V034_REGS_H */
