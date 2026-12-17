/**
 * @file 09_Interlaced_Readout.ino
 * @brief Use Case 9: Interlaced Even/Odd or Single-Field readout (Guide Profile E).
 *
 * Enforces MT9V034 constraints:
 *  - Binning MUST be 1x1 before enabling interlaced scan (R0x07[2:0] != 0)
 *  - VBlank - FieldBlank >= 4 rows
 *  - Row Start parity selects field in single-field mode (even=even, odd=odd)
 */

#include <Wire.h>
#include <string.h>
#include <mt9v034_arduino.h>

static mt9v034_arduino_ctx_t g_hal_ctx;
static mt9v034_t g_cam;
static bool g_single_field = false;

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

  /* Ensure 1x1 binning, VBlank=45, FieldBlank=20 (45 - 20 = 25 >= 4) */
  mt9v034_read_mode_t rm;
  memset(&rm, 0, sizeof(rm));
  mt9v034_set_read_mode(&g_cam, MT9V034_CTX_A, &rm);
  mt9v034_set_field_blanking(&g_cam, 20U);
}

void loop() {
  mt9v034_scan_mode_t mode = g_single_field
                                 ? MT9V034_SCAN_MODE_SINGLE_FIELD_MODE
                                 : MT9V034_SCAN_MODE_INTERLACED;

  mt9v034_status_t st = mt9v034_set_scan_mode(&g_cam, mode);
  mt9v034_arduino_print_status(
      Serial,
      g_single_field ? "Single-Field Interlaced" : "Dual-Field Interlaced",
      st);

  g_single_field = !g_single_field;
  delay(4000);
}
