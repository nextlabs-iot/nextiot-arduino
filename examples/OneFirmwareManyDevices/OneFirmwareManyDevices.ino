// NextIoT: one firmware for a whole fleet, set up without changing code.
//
// The same .bin goes to every device, so it carries no device's ID, secret
// or Wi-Fi. Each device gets its own values once, in any of three ways, and
// keeps them in flash that updates never touch:
//
//   Serial Monitor (115200, "Newline"):
//     nextiot wifi "Office Wi-Fi" "password"
//     nextiot server https://iot.example.org/api/v1
//     nextiot device pump-017 THE-DEVICE-SECRET
//     nextiot restart
//   (nextiot help lists everything; nextiot show prints what the device has.)
//
//   A phone: a device that is not set up, or cannot reach its Wi-Fi for a
//   minute, opens the Wi-Fi network "NextIoT-Setup". Join it; the setup page
//   opens by itself (or browse to http://192.168.4.1). Fill it in and save.
//
//   USB: put the values in the constructor for one flash; they are saved.
//   Build what you release with "" again.
//
// Values given in the sketch win over saved ones, which is why they are ""
// here.

#include <NextIoT.h>

NEXTIOT_FIRMWARE_VERSION("1.0.0");

// The server is the same for the fleet, so it can stay in every build.
NextIoT iot("https://iot.example.org/api/v1", "", "");


void setup() {
  Serial.begin(115200);
  iot.setWifi("", "");                     // the saved network
  iot.enableSerialSetup();                 // "nextiot ..." commands
  iot.enableSetupPortal("NextIoT-Setup");  // the phone page
  iot.enableOta(nextiotFirmwareVersion()); // project from the device profile
  iot.setHeartbeatInterval(60);            // nothing to send, but show online
  if (!iot.begin()) Serial.println(iot.lastError());
  Serial.println("Device: " + iot.deviceId() + "  (type: nextiot help)");
}


void loop() {
  iot.loop();
}
