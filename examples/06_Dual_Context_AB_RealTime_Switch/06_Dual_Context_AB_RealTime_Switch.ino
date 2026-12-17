/**
 * @file 06_Dual_Context_AB_RealTime_Switch.ino
 * @brief Use Case 6: Real-time Context A vs. Context B switching.
 *
 * Preloads two independent configurations:
 *   - Context A: 752x480 linear AEC/AGC (general scene)
 *   - Context B: 752x480 HDR or fixed short exposure (bright highlights / ROI)
 *
 * Note: MT9V034/D Rev. 9 notes the context-switch bit resides in R0x07 but
 * omits its exact bit index; set `cfg.ctx_switch_mask` to your board-verified
 * bitmask (e.g. (1U << 15)) before calling mt9v034_select_context().
 */

#include <Wire.h>
#include <string.h>
#include <mt9v034_arduino.h>

static mt9v034_arduino_ctx_t g_hal_ctx;
static mt9v034_t g_cam;
static bool g_use_ctx_b = false;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}
  Wire.begin();

  mt9v034_hal_t hal = mt9v034_arduino_hal_init(&g_hal_ctx, &Wire, 4, -1, 6, -1);
  mt9v034_config_t cfg;
  mt9v034_config_default(&cfg);
  cfg.ctx_switch_mask = (1U << 15); /* Verify against your module register spec */

  if (mt9v034_init(&g_cam, &hal, &cfg) != MT9V034_OK) {
    while (1) { delay(1000); }
  }

  /* Configure Context B with manual short exposure & 1.0x gain */
  mt9v034_window_t win_b = { 4U, 4U, 752U, 480U, 94U, 45U };
  mt9v034_set_window(&g_cam, MT9V034_CTX_B, &win_b);
  mt9v034_set_aec_agc_enable(&g_cam, MT9V034_CTX_B, false, false);

  mt9v034_exposure_t exp_b = { 60U, 0U };
  mt9v034_set_manual_exposure(&g_cam, MT9V034_CTX_B, &exp_b);
  mt9v034_set_manual_analog_gain_x1000(&g_cam, MT9V034_CTX_B, 1000U, NULL);
}

void loop() {
  mt9v034_context_t next = g_use_ctx_b ? MT9V034_CTX_B : MT9V034_CTX_A;
  mt9v034_status_t st = mt9v034_select_context(&g_cam, next);
  Serial.print(F("Active context -> "));
  Serial.print(next == MT9V034_CTX_A ? 'A' : 'B');
  Serial.print(F(" : "));
  Serial.println(mt9v034_status_str(st));

  g_use_ctx_b = !g_use_ctx_b;
  delay(2000);
}
