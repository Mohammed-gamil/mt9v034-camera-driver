/**
 * @file 07_LVDS_StandAlone_and_Stereo.ino
 * @brief Use Case 7: LVDS Serial Output (Stand-Alone 8-bit/10-bit & Dual Stereo I2C).
 *
 * Demonstrates Guide Profile F:
 *  - Powers up LVDS driver & shift clock (R0xB1[1]=0, R0xB2[4]=0)
 *  - Tri-states parallel video pins via OE=LOW to save power/EMI
 *  - Toggles between 8-bit w/ embedded LV/FV (R0xB6[0]=0) and 10-bit raw (R0xB6[0]=1)
 *  - Optionally probes a second stereo slave sensor at 0x4C (ADR1=0, ADR0=1)
 *
 * Note: LVDS receiver firmware must handle embedded sync reserved words 0..3
 * (raw pixel values 0..3 map to 4) and 1023,0,1023 -> 1023,4,1023.
 */

#include <Wire.h>
#include <string.h>
#include <mt9v034_arduino.h>

static mt9v034_arduino_ctx_t g_master_ctx;
static mt9v034_arduino_ctx_t g_slave_ctx;
static mt9v034_t g_master;
static mt9v034_t g_slave;
static bool g_has_slave = false;
static bool g_10bit_mode = false;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}
  Wire.begin();
  Wire.setClock(400000UL);

  mt9v034_hal_t hal_m = mt9v034_arduino_hal_init(&g_master_ctx, &Wire, 4, -1, 6, -1);
  mt9v034_config_t cfg_m;
  mt9v034_config_default(&cfg_m);
  cfg_m.i2c_addr_7bit = MT9V034_I2C_ADDR7_00; /* 0x48 */
  cfg_m.parallel_mode = false;                /* Keep LVDS enabled */

  if (mt9v034_init(&g_master, &hal_m, &cfg_m) != MT9V034_OK) {
    Serial.println(F("Master sensor init failed."));
    while (1) { delay(1000); }
  }
  if (hal_m.set_oe != NULL) {
    hal_m.set_oe(hal_m.user_ctx, false); /* Tri-state parallel bus in LVDS mode */
  }

  /* Optional stereo slave sensor on same I2C bus at 0x4C (shared RESET_BAR) */
  mt9v034_hal_t hal_s = mt9v034_arduino_hal_init(&g_slave_ctx, &Wire, -1, -1, -1, -1);
  mt9v034_config_t cfg_s = cfg_m;
  cfg_s.i2c_addr_7bit = MT9V034_I2C_ADDR7_01; /* 0x4C */
  cfg_s.perform_hw_reset = false;
  if (mt9v034_init(&g_slave, &hal_s, &cfg_s) == MT9V034_OK) {
    g_has_slave = true;
    Serial.println(F("Stereo slave sensor detected at 0x4C."));
  }
}

void loop() {
  mt9v034_lvds_cfg_t lvds;
  memset(&lvds, 0, sizeof(lvds));
  lvds.enable = true;
  lvds.clock_enable = true;
  lvds.data_power_down = false;
  lvds.width = g_10bit_mode ? MT9V034_LVDS_10BIT_RAW : MT9V034_LVDS_8BIT_SYNC;

  mt9v034_arduino_print_status(Serial, "LVDS Master", mt9v034_configure_lvds(&g_master, &lvds));
  if (g_has_slave) {
    /* Slave sensor streams into master SER_DATAIN_*; match width */
    mt9v034_arduino_print_status(Serial, "LVDS Slave", mt9v034_configure_lvds(&g_slave, &lvds));
  }

  Serial.println(g_10bit_mode ? F("LVDS mode: 10-bit stand-alone packet")
                              : F("LVDS mode: 8-bit + embedded LV/FV"));
  g_10bit_mode = !g_10bit_mode;
  delay(4000);
}
