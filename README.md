# MT9V034 Portable C99 Camera Driver

Platform-agnostic C99 driver for the **onsemi MT9V034** 1/3-inch Wide-VGA (752 × 480) CMOS global shutter image sensor, grounded in `MT9V034/D Rev. 9` and the local register/bring-up guides.

## Files

- [mt9v034_regs.h](include/mt9v034_regs.h) — Complete register map, bitfields, I²C addresses (`0x48`, `0x4C`, `0x58`, `0x5C`), lock keys, CFA IDs, and timing constants.
- [mt9v034.h](include/mt9v034.h) — Public driver API, HAL callback interface, configuration/status structs, and unit-conversion helpers.
- [mt9v034.c](src/mt9v034.c) — Portable C99 implementation with Read-Modify-Write (RMW) protection, ordered bring-up, dual-context support, and hardware constraint validation.
- [mock_mt9v034_hal.h](tests/mock_mt9v034_hal.h) / [mock_mt9v034_hal.c](tests/mock_mt9v034_hal.c) / [test_mt9v034.c](tests/test_mt9v034.c) — Behavioral sensor mock and unit test suite.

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
