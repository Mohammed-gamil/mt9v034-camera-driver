/**
 * @file 01_VGA60_Parallel_BringUp.ino
 * @brief Use Case 1: Standard 752x480 @ 60 fps Linear Parallel bring-up (Profile A).
 *
 * Wiring (3.3 V logic; use a 3.3 V level shifter on 5 V AVR boards):
 *   - SDATA / SCLK -> MCU SDA / SCL (1.5 kOhm pull-ups to 3.3 V)
 *   - SYSCLK       -> 26.66 MHz oscillator
 *   - RESET_BAR    -> PIN_RESET_BAR (or -1 if external 10k/0.1uF RC)
 *   - STANDBY      -> PIN_STANDBY   (or -1 if tied to DGND)
 *   - OE           -> PIN_OE        (or -1 if tied to VDD)
 */

#include <Wire.h>
#include <mt9v034_arduino.h>

static const int8_t PIN_RESET_BAR = 4;
static const int8_t PIN_STANDBY   = 5;
static const int8_t PIN_OE        = 6;

static mt9v034_arduino_ctx_t g_hal_ctx;
static mt9v034_t g_cam;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  Wire.begin();
  Wire.setClock(400000UL);

  mt9v034_hal_t hal = mt9v034_arduino_hal_init(
      &g_hal_ctx, &Wire, PIN_RESET_BAR, PIN_STANDBY, PIN_OE, -1);

  mt9v034_config_t cfg;
  mt9v034_config_default(&cfg);
  cfg.i2c_addr_7bit = MT9V034_I2C_ADDR7_00; /* 0x48 (ADR1=0, ADR0=0) */
  cfg.lock_read_mode_after_init = true;     /* Protect R0x0D/0E from noise */

  mt9v034_status_t st = mt9v034_init(&g_cam, &hal, &cfg);
  mt9v034_arduino_print_status(Serial, "mt9v034_init", st);
  if (st != MT9V034_OK) {
    while (1) { delay(1000); }
  }

  Serial.print(F("Chip Version: 0x"));
  Serial.println(g_cam.chip_version, HEX);
  Serial.print(F("CFA Type: "));
  Serial.println(g_cam.cfa_type == MT9V034_CFA_RGB_BAYER ? F("RGB Bayer") : F("Monochrome"));

  mt9v034_window_t win;
  mt9v034_timing_info_t timing;
  if (mt9v034_get_window(&g_cam, MT9V034_CTX_A, &win) == MT9V034_OK &&
      mt9v034_compute_timing(&g_cam, &win, NULL, &timing) == MT9V034_OK) {
    Serial.print(F("Output: "));
    Serial.print(win.width);
    Serial.print('x');
    Serial.print(win.height);
    Serial.print(F(" @ "));
    Serial.print(timing.fps_x100 / 100);
    Serial.print('.');
    Serial.print(timing.fps_x100 % 100);
    Serial.println(F(" fps"));
  }
}

void loop() {
  mt9v034_aec_agc_status_t aec;
  if (mt9v034_read_aec_agc_status(&g_cam, &aec) == MT9V034_OK) {
    Serial.print(F("AEC Exp Rows="));
    Serial.print(aec.cur_aec_exp_rows);
    Serial.print(F(" | AGC Gain="));
    Serial.print(aec.cur_agc_gain_x1000);
    Serial.print(F(" mX | Bin="));
    Serial.println(aec.cur_bin);
  }
  delay(1000);
}
