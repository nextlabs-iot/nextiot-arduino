// NextIoT: update over the air.
//
// Each release: raise the version below, build (Sketch > Export Compiled
// Binary) and upload the .bin in NextIoT > Firmware > your project > New
// version, then roll it out. The device checks at the project's interval (or
// at once with "Check for update now" in the console), installs the update,
// restarts and confirms it. On ESP32 a build that cannot reach the server
// within five minutes goes back to the previous one by itself.
//
// Updates are signed: the device trusts the signing key it sees on its first
// update and refuses anything not signed with it afterwards, CA or not.
// Wi-Fi, the device's secret and everything it remembers survive updates.

#include <NextIoT.h>

// Lets the console read the version from the .bin when you upload it.
NEXTIOT_FIRMWARE_VERSION("1.0.0");

NextIoT iot("https://iot.example.org/api/v1", "your-device-id", "your-device-secret");

unsigned long lastSent = 0;


void setup() {
  Serial.begin(115200);
  iot.setWifi("your-wifi", "your-wifi-password");
  // Pin the public signing key from Firmware / the personalized library
  // example. Required without a verified HTTPS CA; never paste a private key.
  // iot.setOtaKey("your-key-id", "base64-public-key");
  // Alternatively setCACert(serverCa) verifies HTTPS before first key pinning.
  // The project key from NextIoT > Firmware > your project. Leave it out
  // ("") when the device's profile names the project.
  iot.enableOta(nextiotFirmwareVersion(), "your-project-key");
  iot.setLogToSerial(true);
  if (!iot.begin()) Serial.println(iot.lastError());
  iot.log(String("Started version ") + nextiotFirmwareVersion());
}


void loop() {
  iot.loop();   // checks for updates too

  if (millis() - lastSent >= 30000) {
    lastSent = millis();
    iot.send("uptime_s", millis() / 1000);
  }
}
