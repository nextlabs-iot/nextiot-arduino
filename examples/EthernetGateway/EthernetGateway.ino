// NextIoT over Ethernet: an ESP32 on a cable instead of Wi-Fi.
//
// For an ESP32 with a LAN8720 PHY on its own Ethernet (RMII), wired as many
// boards are: PHY address 0, MDC on GPIO 23, MDIO on GPIO 18, the PHY's reset
// (power) on GPIO 5, and the 50 MHz clock made by the ESP32 on GPIO 17. Wired
// differently, change the values in ETH.begin() below.
//
// setNetworkCheck() tells the library when the device is online, so it asks
// Ethernet instead of Wi-Fi, and never starts Wi-Fi itself: no setWifi()
// network, phone setup page or set_wifi. That matters on this wiring: Wi-Fi
// running while the ESP32 makes the RMII clock breaks Ethernet (ESP32 erratum
// CLK-3.22). Data, logs, commands and updates all go over the cable, and the
// first boot of an update is checked the same way: a build that cannot get
// online within five minutes goes back to the one before.
//
// With the radio off the ESP32 has no true random numbers, and TLS needs them:
// bootloader_random_enable() turns on another source. While it is on the ADC
// cannot be read (see the README, "Online without Wi-Fi").

#include <NextIoT.h>

#if defined(CONFIG_ETH_USE_ESP32_EMAC) && CONFIG_ETH_USE_ESP32_EMAC
#include <ETH.h>
#include <bootloader_random.h>

// Lets the console read the version from the .bin when you upload it.
NEXTIOT_FIRMWARE_VERSION("1.0.0");

NextIoT iot("https://iot.example.org/api/v1", "your-device-id", "your-device-secret");

unsigned long lastSent = 0;


// Online: the cable is in and the network gave this device an address.
bool ethernetOnline() {
  return ETH.connected() && ETH.hasIP();
}


void setup() {
  Serial.begin(115200);
  bootloader_random_enable();  // before any TLS connection

  if (!ETH.begin(ETH_PHY_LAN8720, 0, 23, 18, 5, ETH_CLOCK_GPIO17_OUT)) {
    Serial.println("Ethernet did not start: check the PHY and the values in ETH.begin()");
  }

  iot.setNetworkCheck(ethernetOnline);  // before begin()
  // The project key from NextIoT > Firmware > your project ("" when the
  // device's profile names it). Pin the signing key or set a CA as in the
  // OtaUpdate example.
  iot.enableOta(nextiotFirmwareVersion(), "your-project-key");
  iot.setLogToSerial(true);
  if (!iot.begin()) Serial.println(iot.lastError());
  iot.log(String("Started version ") + nextiotFirmwareVersion() + " on Ethernet");
}


void loop() {
  iot.loop();  // sends, checks for updates, keeps the clock

  if (millis() - lastSent >= 30000) {
    lastSent = millis();
    iot.add("uptime_s", millis() / 1000);
    iot.add("link_mbps", ethernetOnline() ? ETH.linkSpeed() : 0);
    // Waits on the device while the cable is out, and goes when it is back.
    if (!iot.send()) Serial.println(iot.lastError());
  }
}

#else

// This board has no Ethernet of its own (RMII): the example needs an ESP32
// such as the ESP32-WROOM / WROVER with a LAN8720.
void setup() {
  Serial.begin(115200);
  Serial.println("EthernetGateway needs an ESP32 with Ethernet (RMII), such as one with a LAN8720");
}

void loop() {}

#endif
