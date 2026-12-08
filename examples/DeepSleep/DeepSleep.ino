// NextIoT on a battery: wake, measure, send, sleep.
//
// sleep() sends what is queued and the logs, checks for an update when the
// project's interval is due (counted across sleeps), then deep-sleeps. The
// device starts again from setup() when it wakes, so everything happens in
// setup(). ESP8266: connect GPIO16 (D0) to RST, or it never wakes.
//
// Commands sent while it sleeps wait on the server for their time to live
// (60 s by default, up to 3600 s when sending) and are fetched on the next
// wake. So: sleep for less than the time to live of the commands you send,
// or send them with a longer one.

#include <NextIoT.h>

NEXTIOT_FIRMWARE_VERSION("1.0.0");

NextIoT iot("https://iot.example.org/api/v1", "your-device-id", "your-device-secret");

const uint32_t SLEEP_SECONDS = 10 * 60;


void setup() {
  Serial.begin(115200);
  iot.setWifi("your-wifi", "your-wifi-password");
  iot.setTimezone("UTC+4");
  iot.enableOta(nextiotFirmwareVersion(), "your-project-key");
  iot.bindOutput("valve", 5, false, true);   // a command waiting for it still lands
  if (!iot.begin()) Serial.println(iot.lastError());

  // Up to 10 s for Wi-Fi and the clock, then a moment for waiting commands.
  const unsigned long started = millis();
  while ((!iot.wifiConnected() || !iot.timeIsSet()) && millis() - started < 10000) {
    iot.loop();
    delay(50);
  }
  const unsigned long awake = millis();
  while (millis() - awake < 1500) {
    iot.loop();
    delay(20);
  }

  iot.add("battery_v", analogRead(A0) * 3.3 * 2 / 4095.0);   // through a 1:2 divider
  iot.add("rssi", WiFi.RSSI());
  if (!iot.sleep(SLEEP_SECONDS)) Serial.println(iot.lastError());
}


void loop() {
  // A failed send must not discard RAM readings or stop reconnecting.
  iot.loop();
  static uint32_t retriedAt = 0;
  if (millis() - retriedAt >= 5000) {
    retriedAt = millis();
    if (!iot.sleep(SLEEP_SECONDS)) Serial.println(iot.lastError());
  }
  delay(20);
}
