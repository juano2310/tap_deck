#include "radio.h"

#include <WiFi.h>
#include <esp_wifi.h>
#include <sdkconfig.h>
#include <stdint.h>

// While it sends, the radio library measures its own output and corrects the transmit power by it.
// On the ESP32-D0WD-V3 that correction only ever went down, about 30 steps a minute: after two
// minutes the router hardly heard the board any more, though the board heard the router as well as
// before. Requests then took seconds or were lost, until a restart. See
// https://github.com/espressif/esp-idf/issues/19621
//
// The library has a flag that leaves the correction out. It sets it itself for a low power limit
// (esp_wifi_set_max_tx_power), and works it out anew whenever Wi-Fi starts, so it is set here again
// and again. The power then stays as it was set at the start, within the same limits.
// The names are not in any header. They are weak: a library without them still builds, as before.
#if defined(CONFIG_IDF_TARGET_ESP32)
extern "C" {
extern uint8_t phy_set_most_tpw_disbg __attribute__((weak));
extern uint8_t chip7_sleep_params[] __attribute__((weak));
}

static void holdPower() {
  if (&phy_set_most_tpw_disbg) phy_set_most_tpw_disbg = 1;
}
int radio::correction() { return chip7_sleep_params ? (int8_t)chip7_sleep_params[184] : 0; }
int radio::calibration() {
  if (!chip7_sleep_params) return -128;
  int most = -128;
  for (int i = 96; i < 120; i++) most = max(most, (int)(int8_t)chip7_sleep_params[i]);
  return most;
}
#else
static void holdPower() {}
int radio::calibration() { return -128; }
int radio::correction() { return 0; }
#endif

void radio::steady(bool shared) {
  if (WiFi.getMode() == WIFI_OFF) return;
  holdPower();
  // Between two beacons of the router, a tenth of a second, Wi-Fi sleeps, and what comes in waits
  // there: that is most of the time a cover takes. It stays awake instead, except while a phone is
  // linked over Bluetooth, which needs those gaps. The device hangs on a plug, not on a battery.
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  wifi_ps_type_t want = shared ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE, now;
  if (esp_wifi_get_ps(&now) == ESP_OK && now != want) esp_wifi_set_ps(want);
}
