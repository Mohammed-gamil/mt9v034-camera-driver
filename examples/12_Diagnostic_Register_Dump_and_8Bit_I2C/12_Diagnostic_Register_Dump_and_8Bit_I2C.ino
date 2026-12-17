/**
 * @file 12_Diagnostic_Register_Dump_and_8Bit_I2C.ino
 * @brief Use Case 12: Bus scanner (0x48/0x4C/0x58/0x5C), legacy 8-bit 0xF0 I2C mode,
 *        register dump, and R0xFE lock verification.
 */

#include <Wire.h>
#include <mt9v034_arduino.h>

static mt9v034_arduino_ctx_t g_hal_ctx;
static mt9v034_t g_cam;

static const uint8_t kAddrs[4] = {
  MT9V034_I2C_ADDR7_00,
  MT9V034_I2C_ADDR7_01,
  MT9V034_I2C_ADDR7_10,
  MT9V034_I2C_ADDR7_11
};

static uint8_t scan_mt9v034_addr() {
  for (uint8_t i = 0U; i < 4U; i++) {
    Wire.beginTransmission(kAddrs[i]);
    if (Wire.endTransmission() == 0) {
      return kAddrs[i];
    }
  }
  return MT9V034_I2C_ADDR7_00;
}

static void dump_reg(const char *name, uint8_t reg) {
  uint16_t val = 0U;
  mt9v034_status_t st = mt9v034_read_reg(&g_cam, reg, &val);
  Serial.print(name);
  Serial.print(F(" (0x"));
  if (reg < 0x10U) { Serial.print('0'); }
  Serial.print(reg, HEX);
  Serial.print(F(") = "));
  if (st == MT9V034_OK) {
    Serial.print(F("0x"));
    Serial.println(val, HEX);
  } else {
    Serial.println(mt9v034_status_str(st));
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial) {}
  Wire.begin();

  uint8_t found_addr = scan_mt9v034_addr();
  Serial.print(F("Using MT9V034 7-bit I2C addr: 0x"));
  Serial.println(found_addr, HEX);

  mt9v034_hal_t hal = mt9v034_arduino_hal_init(&g_hal_ctx, &Wire, 4, -1, 6, -1);
  mt9v034_config_t cfg;
  mt9v034_config_default(&cfg);
  cfg.i2c_addr_7bit = found_addr;
  cfg.use_bytewise_i2c = true; /* Exercise 8-bit R0xF0 bytewise framing */

  mt9v034_status_t st = mt9v034_init(&g_cam, &hal, &cfg);
  mt9v034_arduino_print_status(Serial, "init (8-bit 0xF0)", st);
  if (st != MT9V034_OK) {
    while (1) { delay(1000); }
  }

  dump_reg("CHIP_VERSION", MT9V034_REG_CHIP_VERSION);
  dump_reg("CHIP_CONTROL", MT9V034_REG_CHIP_CONTROL);
  dump_reg("COL_START_A ", MT9V034_REG_COL_START_A);
  dump_reg("ROW_START_A ", MT9V034_REG_ROW_START_A);
  dump_reg("WIN_HEIGHT_A", MT9V034_REG_WIN_HEIGHT_A);
  dump_reg("WIN_WIDTH_A ", MT9V034_REG_WIN_WIDTH_A);
  dump_reg("HBLANK_A    ", MT9V034_REG_HBLANK_A);
  dump_reg("VBLANK_A    ", MT9V034_REG_VBLANK_A);
  dump_reg("READ_MODE_A ", MT9V034_REG_READ_MODE_A);
  dump_reg("HDR_COLOR   ", MT9V034_REG_HDR_COLOR_CTRL);
  dump_reg("ADC_VREF    ", MT9V034_REG_ADC_VREF);
  dump_reg("CFA_ID      ", MT9V034_REG_CFA_ID);
  dump_reg("AEC_AGC_EN  ", MT9V034_REG_AEC_AGC_ENABLE);
  dump_reg("LVDS_PWDN   ", MT9V034_REG_LVDS_PWR_DOWN);
  dump_reg("REG_LOCK    ", MT9V034_REG_REG_LOCK);
}

void loop() {
  delay(5000);
}
