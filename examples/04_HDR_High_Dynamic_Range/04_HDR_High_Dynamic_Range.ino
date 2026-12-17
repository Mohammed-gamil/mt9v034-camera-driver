/**
 * @file 04_HDR_High_Dynamic_Range.ino
 * @brief Use Case 4: >100 dB High Dynamic Range (HDR) + 12->10-bit companding (Profile C).
 *
 * Demonstrates:
 *  - Auto-knee HDR mode (R0x0A[8] = 1, default t2 = t_INT/16, t3 = t_INT/64)
 *  - Manual-knee HDR mode (R0x0A[8] = 0, explicit SW1/SW2 coarse & fine splits)
 *  - Writing V1..V4 HDR gate step voltages (R0x31..0x34)
 */

#include <Wire.h>
#include <string.h>
#include <mt9v034_arduino.h>

static mt9v034_arduino_ctx_t g_hal_ctx;
static mt9v034_t g_cam;
static bool g_auto_knee = true;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}
  Wire.begin();

  mt9v034_hal_t hal = mt9v034_arduino_hal_init(&g_hal_ctx, &Wire, 4, -1, 6, -1);
  mt9v034_config_t cfg;
  mt9v034_config_default(&cfg);

  if (mt9v034_init(&g_cam, &hal, &cfg) != MT9V034_OK) {
    while (1) { delay(1000); }
  }

  /* Optional: write board-verified 2-bit R0x1C companding code via RMW: */
  /* mt9v034_set_adc_res_bits(&g_cam, MT9V034_CTX_A, 2U); */
}

void loop() {
  mt9v034_hdr_cfg_t hdr;
  memset(&hdr, 0, sizeof(hdr));
  hdr.enable = true;
  hdr.auto_knee = g_auto_knee;
  hdr.v_step[0] = 28U; /* V1 */
  hdr.v_step[1] = 22U; /* V2 */
  hdr.v_step[2] = 16U; /* V3 */
  hdr.v_step[3] = 10U; /* V4 (antiblooming) */

  if (g_auto_knee) {
    hdr.t2_exponent = 4U; /* 1/16 of t_INT */
    hdr.t3_exponent = 6U; /* 1/64 of t_INT */
    Serial.println(F("Applying HDR Auto-Knee (t2=1/16, t3=1/64)"));
  } else {
    hdr.coarse_sw1 = 300U;
    hdr.fine_sw1   = 0U;
    hdr.coarse_sw2 = 360U;
    hdr.fine_sw2   = 0U;
    Serial.println(F("Applying HDR Manual-Knee (SW1=300, SW2=360)"));
  }

  mt9v034_arduino_print_status(Serial, "HDR", mt9v034_configure_hdr(&g_cam, MT9V034_CTX_A, &hdr));
  g_auto_knee = !g_auto_knee;
  delay(4000);
}
