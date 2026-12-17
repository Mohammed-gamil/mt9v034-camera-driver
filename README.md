# MT9V034 Portable C99 Camera Driver

Platform-agnostic C99 driver for the **onsemi MT9V034** 1/3-inch Wide-VGA (752 × 480) CMOS global shutter image sensor, grounded in `MT9V034/D Rev. 9` and the local register/bring-up guides.

## Files

- [mt9v034_regs.h](include/mt9v034_regs.h) — Complete register map, bitfields, I²C addresses (`0x48`, `0x4C`, `0x58`, `0x5C`), lock keys, CFA IDs, and timing constants.
- [mt9v034.h](include/mt9v034.h) — Public driver API, HAL callback interface, configuration/status structs, and unit-conversion helpers.
- [mt9v034.c](src/mt9v034.c) — Portable C99 implementation with Read-Modify-Write (RMW) protection, ordered bring-up, dual-context support, and hardware constraint validation.
- [mt9v034_arduino.h](src/mt9v034_arduino.h) / [mt9v034_arduino.cpp](src/mt9v034_arduino.cpp) / [library.properties](library.properties) — Arduino IDE `Wire` (`TwoWire`) & GPIO HAL adapter and library manifest.
- `examples/` — 12 Arduino IDE `.ino` sketches covering every MT9V034 use case.
- [mock_mt9v034_hal.h](tests/mock_mt9v034_hal.h) / [mock_mt9v034_hal.c](tests/mock_mt9v034_hal.c) / [test_mt9v034.c](tests/test_mt9v034.c) — Behavioral sensor mock and unit test suite.
- [MT9V034_Camera_Driver_Guide.pdf](MT9V034_Camera_Driver_Guide.pdf) — 6-page architecture & reference brief.

## Arduino IDE Usage

1. Install this repository into your Arduino `libraries/` folder (or via **Sketch → Include Library → Add .ZIP Library...**).
2. Open any sketch under **File → Examples → MT9V034 Camera Driver**:
   - `01_VGA60_Parallel_BringUp` — 752×480 @ 60 fps Linear Parallel (Profile A), ID/CFA probe, AEC/AGC telemetry
   - `02_Manual_Exposure_Gain_AntiBanding` — Manual exposure (`µs`) & analog gain (`1.0×–4.0×`), 50/60 Hz anti-banding
   - `03_RGB_Bayer_Color_Setup` — RGB Bayer color sensor profile (`R0x0F[1]` Color DPC, linear, RNC off, 1×1 bin)
   - `04_HDR_High_Dynamic_Range` — >100 dB HDR with Auto-Knee and Manual-Knee step voltages
   - `05_Windowing_ROI_Binning_Mirroring` — QVGA/custom ROI, 2×2/4×4 binning, mirroring, row-time floor enforcement
   - `06_Dual_Context_AB_RealTime_Switch` — Real-time Context A / Context B switching
   - `07_LVDS_StandAlone_and_Stereo` — 8-bit/10-bit LVDS serial output & dual-sensor I²C stereo setup (`0x48` + `0x4C`)
   - `08_Snapshot_External_Trigger_Strobe` — External `EXPOSURE` pin trigger + `LED_OUT` strobe
   - `09_Interlaced_Readout` — Even/odd dual-field and single-field interlaced readout
   - `10_BLC_RNC_and_Tiled_Digital_Gain` — Black Level Calibration, Row-Wise Noise Correction, and 5×5 tiled gain
   - `11_LowPower_Standby_and_Monitor_Mode` — Frame-safe `STANDBY` sleep/wake & 5-minute Monitor Mode
   - `12_Diagnostic_Register_Dump_and_8Bit_I2C` — I²C address scan, legacy 8-bit `R0xF0` protocol, and register dump
3. Use a 3.3 V logic-level shifter if connecting to 5 V Arduino boards (e.g., Uno/Mega).

## Building & Running Tests

```sh
gcc -std=c99 -Wall -Wextra -Werror -pedantic -O2 -Iinclude -Itests \
    src/mt9v034.c tests/mock_mt9v034_hal.c tests/test_mt9v034.c -o test_mt9v034
./test_mt9v034
```

Or with GNU Make:

```sh
make test
```

## Quick-Start Integration

1. Implement `i2c_write`, `i2c_write_read`, and `delay_us` (plus optional `set_reset_bar`, `set_standby`, `set_oe`, `set_exposure_pin`) in `mt9v034_hal_t`.
2. Initialize `mt9v034_config_t` via `mt9v034_config_default(&cfg)` (defaults to 7-bit addr `0x48`, `26.66 MHz` SYSCLK, Parallel 10-bit Master Simultaneous 60 fps, LVDS powered down, Table 8 tuning enabled).
3. Call `mt9v034_init(&dev, &hal, &cfg)`.
4. Adjust windowing (`mt9v034_set_window`), read mode (`mt9v034_set_read_mode`), exposure/gain (`mt9v034_set_aec_agc_enable`, `mt9v034_set_manual_exposure`, `mt9v034_set_manual_analog_gain`), HDR (`mt9v034_configure_hdr`), BLC (`mt9v034_configure_blc`), or standby (`mt9v034_enter_standby` / `mt9v034_exit_standby`).

## Notes on Datasheet Rev. 9 Omissions

Per `MT9V034/D Rev. 9`, the exact bit position of the context-switch bit inside `R0x07` and the exact 2-bit encoding of linear vs. companding mode in `R0x1C` are omitted from the published datasheet. The driver preserves all unspecified bits via RMW and exposes `cfg.ctx_switch_mask` (for `mt9v034_select_context`) and `mt9v034_set_adc_res_bits` so board-specific values can be supplied explicitly without writing assumed zeros.
