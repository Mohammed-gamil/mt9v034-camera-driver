/**
 * @file 02_Manual_Exposure_Gain_AntiBanding.ino
 * @brief Use Case 2: Machine vision manual exposure & gain with 50/60 Hz anti-banding.
 *
 * Demonstrates:
 *  - Disabling AEC & AGC before manual writes (avoids MT9V034_ERR_AEC/AGC_ACTIVE)
 *  - Setting flicker-free exposure multiples (8.33 ms for 60 Hz, 10.0 ms for 50 Hz)
 *  - Stepping analog gain from 1.0x to 4.0x (1000..4000 mX)
 *  - Automatic R0x20=0x01C7 fix when coarse==0 && fine<456
 */

#include <Wire.h>
#include <string.h>
#include <mt9v034_arduino.h>

static mt9v034_arduino_ctx_t g_hal_ctx;
static mt9v034_t g_cam;

static const uint32_t kPresetsUs[] = { 15U, 8333U, 10000U, 16667U, 20000U };
static const uint16_t kGainsMilli[] = { 1000U, 1500U, 2000U, 3000U, 4000U };
static uint8_t g_step = 0U;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}
  Wire.begin();

  mt9v034_hal_t hal = mt9v034_arduino_hal_init(&g_hal_ctx, &Wire, 4, -1, 6, -1);
  mt9v034_config_t cfg;
  mt9v034_config_default(&cfg);
  cfg.enable_aec = false;
  cfg.enable_agc = false;

  mt9v034_status_t st = mt9v034_init(&g_cam, &hal, &cfg);
  mt9v034_arduino_print_status(Serial, "init", st);
  if (st != MT9V034_OK) {
    while (1) { delay(1000); }
  }
}

void loop() {
  uint32_t exp_us = kPresetsUs[g_step % 5U];
  uint16_t gain_mx = kGainsMilli[g_step % 5U];

  mt9v034_exposure_t applied_exp;
  uint16_t applied_reg = 0U;

  mt9v034_status_t s1 = mt9v034_set_manual_exposure_us(
      &g_cam, MT9V034_CTX_A, exp_us, &applied_exp);
  mt9v034_status_t s2 = mt9v034_set_manual_analog_gain_x1000(
      &g_cam, MT9V034_CTX_A, gain_mx, &applied_reg);

  Serial.print(F("Target exp="));
  Serial.print(exp_us);
  Serial.print(F(" us -> coarse="));
  Serial.print(applied_exp.coarse_rows);
  Serial.print(F(" fine="));
  Serial.print(applied_exp.fine_clocks);
  Serial.print(F(" | gain="));
  Serial.print(mt9v034_reg_to_gain_x1000(applied_reg));
  Serial.print(F(" mX (reg 0x"));
  Serial.print(applied_reg, HEX);
  Serial.println(')');

  if (s1 != MT9V034_OK) { mt9v034_arduino_print_status(Serial, "exp", s1); }
  if (s2 != MT9V034_OK) { mt9v034_arduino_print_status(Serial, "gain", s2); }

  g_step++;
  delay(2000);
}
