/**
 * @file 05_Windowing_ROI_Binning_Mirroring.ino
 * @brief Use Case 5: High-FPS ROI windowing (QVGA/CIF/QCIF), 2x2/4x4 binning & mirroring.
 *
 * Enforces MT9V034 constraints:
 *  - Window Width + HBlank >= 704 columns
 *  - HBlank >= 61 (1x), >= 71 (Col Bin 2x), >= 91 (Col Bin 4x)
 *  - Adjusts Histogram Pixel Count (R0xB0) when binning reduces active pixels
 */

#include <Wire.h>
#include <string.h>
#include <mt9v034_arduino.h>

static mt9v034_arduino_ctx_t g_hal_ctx;
static mt9v034_t g_cam;

static void apply_roi_and_bin(uint16_t width, uint16_t height,
                              mt9v034_binning_t bin,
                              bool flip_x, bool flip_y) {
  uint16_t min_hb = (bin == MT9V034_BIN_4X) ? MT9V034_HBLANK_MIN_BIN4
                  : (bin == MT9V034_BIN_2X) ? MT9V034_HBLANK_MIN_BIN2
                                            : MT9V034_HBLANK_MIN_NORM;
  uint16_t floor_hb = (width < MT9V034_ROW_TIME_MIN_CLK)
                        ? (uint16_t)(MT9V034_ROW_TIME_MIN_CLK - width)
                        : 0U;
  uint16_t hblank = (floor_hb > min_hb) ? floor_hb : min_hb;

  /* Clear binning first if changing HBlank downward, then set window & binning */
  mt9v034_read_mode_t rm_none;
  memset(&rm_none, 0, sizeof(rm_none));
  mt9v034_set_read_mode(&g_cam, MT9V034_CTX_A, &rm_none);

  mt9v034_window_t win;
  win.col_start = (uint16_t)(4U + ((MT9V034_ACTIVE_WIDTH_MAX - width) / 2U));
  win.row_start = (uint16_t)(4U + ((MT9V034_ACTIVE_HEIGHT_MAX - height) / 2U));
  win.width = width;
  win.height = height;
  win.hblank = hblank;
  win.vblank = MT9V034_VBLANK_MIN_ROWS;
  mt9v034_arduino_print_status(Serial, "set_window", mt9v034_set_window(&g_cam, MT9V034_CTX_A, &win));

  mt9v034_read_mode_t rm;
  memset(&rm, 0, sizeof(rm));
  rm.col_flip = flip_x;
  rm.row_flip = flip_y;
  rm.col_bin = bin;
  rm.row_bin = bin;
  mt9v034_arduino_print_status(Serial, "set_read_mode", mt9v034_set_read_mode(&g_cam, MT9V034_CTX_A, &rm));

  mt9v034_timing_info_t t;
  if (mt9v034_compute_timing(&g_cam, &win, NULL, &t) == MT9V034_OK) {
    uint8_t div = (bin == MT9V034_BIN_4X) ? 4U : (bin == MT9V034_BIN_2X) ? 2U : 1U;
    uint32_t eff_fps_x100 = t.fps_x100 * div; /* Row binning increases frame rate */
    Serial.print(F("ROI ")); Serial.print(width); Serial.print('x'); Serial.print(height);
    Serial.print(F(" Bin=")); Serial.print(div); Serial.print(F("x -> ~"));
    Serial.print(eff_fps_x100 / 100); Serial.println(F(" fps"));
  }
}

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
}

void loop() {
  apply_roi_and_bin(320U, 240U, MT9V034_BIN_1X, false, false); /* QVGA */
  delay(3000);
  apply_roi_and_bin(752U, 480U, MT9V034_BIN_2X, true, false);  /* 2x2 Bin + Col Flip */
  delay(3000);
  apply_roi_and_bin(752U, 480U, MT9V034_BIN_4X, false, true);  /* 4x4 Bin + Row Flip */
  delay(3000);
}
