/**
 * @file 11_LowPower_Standby_and_Monitor_Mode.ino
 * @brief Use Case 11: Frame-safe STANDBY sleep/wake & 5-minute Monitor Mode.
 *
 * Demonstrates:
 *  - mt9v034_enter_standby(): temporarily ensures LVDS power bit satisfies
 *    datasheet p. 27, asserts STANDBY=HIGH, waits 1 full frame with SYSCLK on
 *  - mt9v034_exit_standby(): lowers STANDBY, waits >= 10 SYSCLKs, restores LVDS
 *  - Monitor Mode (R0xD9[0]=1, R0xC0=10 frames) for autonomous periodic AEC settle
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

  mt9v034_hal_t hal = mt9v034_arduino_hal_init(
      &g_hal_ctx, &Wire, PIN_RESET_BAR, PIN_STANDBY, PIN_OE, -1);

  mt9v034_config_t cfg;
  mt9v034_config_default(&cfg);

  if (mt9v034_init(&g_cam, &hal, &cfg) != MT9V034_OK) {
    while (1) { delay(1000); }
  }

  /* Optional: enable autonomous 5-minute Monitor Mode (captures 10 frames/wake) */
  /* mt9v034_configure_monitor_mode(&g_cam, true, 10U); */
}

void loop() {
  Serial.println(F("Active capture window (2 s)..."));
  delay(2000);

  Serial.println(F("Entering low-power STANDBY..."));
  mt9v034_arduino_print_status(Serial, "enter_standby", mt9v034_enter_standby(&g_cam));

  /* While in standby, driver blocks I2C cleanly with MT9V034_ERR_STANDBY */
  uint16_t ver = 0U;
  mt9v034_arduino_print_status(Serial, "i2c_while_standby", mt9v034_get_chip_version(&g_cam, &ver));

  delay(3000);

  Serial.println(F("Waking from STANDBY..."));
  mt9v034_arduino_print_status(Serial, "exit_standby", mt9v034_exit_standby(&g_cam));
  mt9v034_arduino_print_status(Serial, "i2c_after_wake", mt9v034_get_chip_version(&g_cam, &ver));
}
