/**
 * @file 08_Snapshot_External_Trigger_Strobe.ino
 * @brief Use Case 8: Snapshot external EXPOSURE trigger + LED_OUT flash strobe.
 *
 * Per Datasheet Figures 16-17:
 *  - Pre-program fixed integration time in R0x0B / R0xD5 (AEC OFF)
 *  - Enable LED_OUT strobe (R0x1B) to signal active integration window
 *  - Assert EXPOSURE pin HIGH (rising edge starts global shutter integration)
 *
 * Note: Putting the sensor into Snapshot mode itself depends on your sensor
 * configuration bit in R0x07; consult your module docs for snapshot mode select
 * while using R0x1B + EXPOSURE pin timing demonstrated here.
 */

#include <Wire.h>
#include <mt9v034_arduino.h>

static const int8_t PIN_RESET_BAR = 4;
static const int8_t PIN_OE        = 6;
static const int8_t PIN_EXPOSURE  = 7;

static mt9v034_arduino_ctx_t g_hal_ctx;
static mt9v034_t g_cam;
static uint32_t g_frame_counter = 0UL;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}
  Wire.begin();

  mt9v034_hal_t hal = mt9v034_arduino_hal_init(
      &g_hal_ctx, &Wire, PIN_RESET_BAR, -1, PIN_OE, PIN_EXPOSURE);

  mt9v034_config_t cfg;
  mt9v034_config_default(&cfg);
  cfg.enable_aec = false;
  cfg.enable_agc = false;

  if (mt9v034_init(&g_cam, &hal, &cfg) != MT9V034_OK) {
    while (1) { delay(1000); }
  }

  /* 4.0 ms fixed global-shutter integration, 1.25x gain, LED_OUT active HIGH */
  mt9v034_set_manual_exposure_us(&g_cam, MT9V034_CTX_A, 4000U, NULL);
  mt9v034_set_manual_analog_gain_x1000(&g_cam, MT9V034_CTX_A, 1250U, NULL);
  mt9v034_set_led_out_ctrl(&g_cam, true, false);
}

void loop() {
  /* Rising edge on EXPOSURE initiates integration + LED_OUT pulse */
  digitalWrite((uint8_t)PIN_EXPOSURE, HIGH);
  delayMicroseconds(50);
  digitalWrite((uint8_t)PIN_EXPOSURE, LOW);

  g_frame_counter++;
  Serial.print(F("Triggered snapshot #"));
  Serial.println(g_frame_counter);

  delay(500); /* 2 Hz triggered capture rate */
}
