/**
 * @file 03_RGB_Bayer_Color_Setup.ino
 * @brief Use Case 3: Color (RGB Bayer) sensor configuration (Guide Profile B).
 *
 * Per MT9V034/D Rev. 9 Section "COLOR (RGB BAYER) DEVICE LIMITATIONS":
 *  - Sets R0x0F[1] = 1 for valid Defective Pixel Correction (DPC)
 *  - Uses linear mode (R0x0F[0] = 0) for color fidelity
 *  - Disables RNC (R0x70[1:0] = 0) — RNC degrades color sensors
 *  - Keeps 1x1 binning (R0x0D[3:0] = 0) — binning mixes Bayer channels
 */

#include <Wire.h>
#include <string.h>
#include <mt9v034_arduino.h>

static mt9v034_arduino_ctx_t g_hal_ctx;
static mt9v034_t g_cam;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}
  Wire.begin();

  mt9v034_hal_t hal = mt9v034_arduino_hal_init(&g_hal_ctx, &Wire, 4, -1, 6, -1);
  mt9v034_config_t cfg;
  mt9v034_config_default(&cfg);

  if (mt9v034_init(&g_cam, &hal, &cfg) != MT9V034_OK) {
    Serial.println(F("Sensor probe failed."));
    while (1) { delay(1000); }
  }

  if (g_cam.cfa_type != MT9V034_CFA_RGB_BAYER) {
    Serial.println(F("Warning: R0x6B reports Monochrome silicon; applying Profile B anyway."));
  }

  mt9v034_arduino_print_status(Serial, "ColorBit", mt9v034_set_color_mode(&g_cam, true));
  mt9v034_arduino_print_status(Serial, "Linear", mt9v034_set_hdr_enable(&g_cam, MT9V034_CTX_A, false));
  mt9v034_arduino_print_status(Serial, "RNC Off", mt9v034_set_rnc_enable(&g_cam, MT9V034_CTX_A, false));

  mt9v034_read_mode_t rm;
  memset(&rm, 0, sizeof(rm));
  rm.col_bin = MT9V034_BIN_1X;
  rm.row_bin = MT9V034_BIN_1X;
  mt9v034_arduino_print_status(Serial, "NoBinning", mt9v034_set_read_mode(&g_cam, MT9V034_CTX_A, &rm));
  mt9v034_arduino_print_status(Serial, "DPC On", mt9v034_set_dpc_enable(&g_cam, true));
  Serial.println(F("RGB Bayer linear profile ready."));
}

void loop() {
  delay(2000);
}
