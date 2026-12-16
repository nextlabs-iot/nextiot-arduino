#pragma once

// NextIoT for Arduino: every NextIoT module in one library, behind one object.
//
//   NextIoT iot("https://iot.example.org/api/v1", "pump-001", "DEVICE_SECRET");
//
//   void setup() {
//     iot.setWifi("my-wifi", "my-password");
//     iot.bindOutput("led", LED_BUILTIN);       // a dashboard switch drives it
//     iot.begin();
//   }
//
//   void loop() {
//     iot.loop();
//     iot.send("temperature", 23.5);            // HTTPS unless useMqtt()
//   }
//
// NextIoT is NextIoTCore with NextIoT Control and CA changes built in, and
// MQTT, updates and the setup made when a sketch first asks for them, so a
// sketch links only what it uses. The same modules come as separate
// libraries too (NextIoT Core, Control, MQTT, OTA, Setup, Radio): a sketch
// written against them, such as
//
//   #include <NextIoTCore.h>
//   NextIoTCore iot(...);
//   NextIoTControl control(iot);
//
// builds with this library as well. Install either this library or the
// separate ones, not both.
//
// The library is the same for every NextIoT: the server, the device's
// credentials and (optionally) the CA come from the sketch, or from what the
// device remembers. Everything it is given is kept in flash that updates
// never overwrite, so one firmware can serve many devices. It needs no
// library from anyone else: only the ESP32 / ESP8266 core.

#include "NextIoTCore.h"
#include "NextIoTControl.h"
#include "NextIoTMqtt.h"
#include "NextIoTOta.h"
#include "NextIoTSetup.h"


class NextIoT : public NextIoTCore {
 public:
  // Any value given as "" is taken from what this device remembers.
  NextIoT(const char* serverUrl, const char* deviceId, const char* deviceSecret);
  ~NextIoT() override;

  // NextIoTCore::begin(), and on ESP32 confirms the running image when
  // updates are off (see NextIoT.cpp).
  bool begin();

  // ---- MQTT ------------------------------------------------------------------
  // Send data and receive commands over MQTT instead of HTTPS. `caPem` is the
  // broker's CA for port 8883 (Devices > a device > Download CA certificate);
  // port 1883 is plain MQTT for a local network.
  void useMqtt(const char* host, uint16_t port = 8883, const char* caPem = nullptr,
               const char* topicPrefix = "nextiot/devices");
  // MQTT is strict by default. Opt in to HTTP(S) telemetry AND command fallback.
  void setHttpFallback(bool enabled);
  bool usingMqtt() const { return mqtt_ != nullptr; }
  bool mqttConnected() { return mqtt_ && mqtt_->connected(); }
  int mqttState() { return mqtt_ ? mqtt_->state() : NextIoTMqttClient::Disconnected; }
  const String& mqttError() const;

  // ---- Updates ---------------------------------------------------------------
  // `firmwareVersion` is this build's version (raise it for every release);
  // `projectKey` is the firmware project, optional when the device's profile
  // sets it. Call before begin().
  void enableOta(const char* firmwareVersion, const char* projectKey = "");
  // Pin NextIoT's signing key from the start (it also checks CA changes).
  void setOtaKey(const char* keyId, const char* publicKeyBase64);
  bool checkForUpdate();
  NextIoTOtaClient* ota() { return ota_ ? ota_->client() : nullptr; }

  // ---- Commands --------------------------------------------------------------
  // A dashboard switch on `key` drives `pin`: commands "set_<key>" and
  // "<key>" turn it on/off ("toggle" too), and the new state is reported back
  // as `key`. `restoreOnBoot` sets the last state again after a restart.
  void bindOutput(const char* key, uint8_t pin, bool activeLow = false, bool restoreOnBoot = false) {
    control_.bindOutput(key, pin, activeLow, restoreOnBoot);
  }
  // Anything else: run `handler` for commands named `name`. The
  // description is shown in the console's Commands tab.
  void onCommand(const char* name, NextIoTCommandHandler handler, const char* description = nullptr) {
    control_.onCommand(name, handler, description);
  }
  // "report_state" (a dashboard's refresh) reports the bound outputs; add
  // your own readings here.
  void onReportState(NextIoTStateReporter reporter) { control_.onReportState(reporter); }
  // How often to ask for commands over HTTPS (default 5 s; 0 = never). Not
  // used with MQTT, which delivers them at once.
  void setCommandPollInterval(uint32_t seconds) { control_.setCommandPollInterval(seconds); }
  // Let the "restart" command restart the device (off by default).
  void allowRemoteRestart(bool allow = true) { control_.allowRemoteRestart(allow); }
  void allowRemoteWifi(bool allow = true) { control_.allowRemoteWifi(allow); }

  // ---- Settings from the console ---------------------------------------------
  // The "set_config" command stores {key: value} on the device. Read them
  // here (they survive restarts and updates) and hear about changes.
  String config(const char* key, const char* fallback = "") const { return control_.config(key, fallback); }
  void onConfig(NextIoTConfigHandler handler) { control_.onConfig(handler); }

  // ---- Setting a device up without changing the code -------------------------
  // Type "nextiot help" in the Serial Monitor to set Wi-Fi, server, device and
  // CA on the device itself.
  void enableSerialSetup(Stream& stream = Serial);
  // When the device is not set up, or cannot reach Wi-Fi for a minute, it
  // opens a Wi-Fi network named `apName`: join it from a phone and fill in
  // the form.
  void enableSetupPortal(const char* apName = "NextIoT-Setup", const char* apPassword = "");
  bool setupPortalOpen() const { return setup_ && setup_->portalOpen(); }

  // ---- The modules behind the calls above --------------------------------------
  NextIoTControl& control() { return control_; }
  NextIoTMqtt* mqtt() { return mqtt_; }
  NextIoTOta* updates() { return ota_; }

 private:
  NextIoTSetup& setupModule();

  NextIoTControl control_;
  NextIoTCaChanges ca_;
  // Made on first use and held as modules, so a sketch that never asks for
  // MQTT, updates or the setup links none of their code.
  std::unique_ptr<NextIoTModule> mqttHolder_, otaHolder_, setupHolder_;
  NextIoTMqtt* mqtt_ = nullptr;
  NextIoTOta* ota_ = nullptr;
  NextIoTSetup* setup_ = nullptr;
  bool httpFallback_ = false;
  String otaKeyId_, otaPublicKey_;
};
