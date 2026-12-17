/**
 * @file 10_BLC_RNC_and_Tiled_Digital_Gain.ino
 * @brief Use Case 10: Black Level Calibration (BLC), Row-Wise Noise Correction (RNC),
 *        and 5x5 Tiled Digital Gain weighting.
 *
 * Demonstrates:
 *  - Auto BLC setup & reading dark pixel average + offset voltage (uV)
 *  - Enabling R0x0D[7] (Show Dark Cols) before RNC (monochrome sensors only)
 *  - Configuring 5x5 tile boundaries (R0x99-0xA4) and per-tile gain weights
 *    (0.25x..3.75x via nibbles 1..15)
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
    while (1) { delay(1000); }
  }

  /* 1. Automatic Black Level Calibration */
  mt9v034_blc_cfg_t blc;
  memset(&blc, 0, sizeof(blc));
  blc.manual_override = false;
  blc.temporal_lpf = 4U;
  blc.dark_thresh = 0x1004U; /* High/Low threshold gap >= 2 * step_size */
  blc.step_size = 2U;
  mt9v034_arduino_print_status(Serial, "BLC", mt9v034_configure_blc(&g_cam, &blc));

  /* 2. Row-Wise Noise Correction (Monochrome only; requires Show Dark Cols = 1) */
  if (g_cam.cfa_type == MT9V034_CFA_MONOCHROME) {
    mt9v034_read_mode_t rm;
    memset(&rm, 0, sizeof(rm));
    rm.show_dark_cols = true;
    mt9v034_set_read_mode(&g_cam, MT9V034_CTX_A, &rm);
    mt9v034_set_row_noise_constant(&g_cam, 42U);
    mt9v034_arduino_print_status(Serial, "RNC", mt9v034_set_rnc_enable(&g_cam, MT9V034_CTX_A, true));
  }

  /* 3. 5x5 Tile Coordinates across 752x480 and center-weighted digital gain */
  const uint16_t x_coords[6] = { 4U, 154U, 304U, 454U, 604U, 755U };
  const uint16_t y_coords[6] = { 4U, 100U, 196U, 292U, 388U, 483U };
  mt9v034_set_tile_coords(&g_cam, x_coords, y_coords);

  /* Nibble 4 = 1.00x unity; boost center 3x3 tiles to 1.50x (nibble 6) */
  uint8_t gains[25];
  for (uint8_t row = 0U; row < 5U; row++) {
    for (uint8_t col = 0U; col < 5U; col++) {
      bool is_center = (row >= 1U && row <= 3U) && (col >= 1U && col <= 3U);
      gains[row * 5U + col] = is_center ? mt9v034_tile_gain_x100_to_nibble(150U)
                                        : mt9v034_tile_gain_x100_to_nibble(100U);
    }
  }
  mt9v034_arduino_print_status(Serial, "TileGain",
                               mt9v034_set_all_tile_gains(&g_cam, MT9V034_CTX_A, gains));
}

void loop() {
  mt9v034_blc_status_t st;
  if (mt9v034_read_blc_status(&g_cam, &st) == MT9V034_OK) {
    Serial.print(F("DarkAvg="));
    Serial.print(st.frame_dark_avg);
    Serial.print(F(" | Calib="));
    Serial.print((int)st.calib_val);
    Serial.print(F(" ("));
    Serial.print(st.offset_uv);
    Serial.println(F(" uV)"));
  }
  delay(2000);
}
