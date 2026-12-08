#pragma once

// NextIoT Setup: set a device up without changing its code, over the Serial
// Monitor or from a phone that joins the device's own Wi-Fi network. Needs
// NextIoT Core.
//
//   #include <NextIoTCore.h>
//   #include <NextIoTSetup.h>
//
//   NextIoTCore iot("", "", "");      // everything comes from the setup
//   NextIoTSetup setup(iot);
//
//   void setup() {
//     Serial.begin(115200);
//     setup.serial();                  // "nextiot help" in the Serial Monitor
//     setup.portal("NextIoT-Setup");   // a phone, when the device is not set up
//     iot.begin();
//   }
//
// Both only save values on the device and restart it; begin() then reads
// them. A value the sketch gives itself wins over a saved one, so a sketch
// meant for this passes "" for what is set up here. The phone setup's web
// and DNS servers are linked only when portal() is called.

#include "NextIoTCore.h"

struct NextIoTPortal;


class NextIoTSetup : public NextIoTModule {
 public:
  explicit NextIoTSetup(NextIoTCore& iot);

  // Type "nextiot help" in the Serial Monitor to set Wi-Fi, server, device
  // and CA on the device itself.
  void serial(Stream& stream = Serial);
  // When the device is not set up, or cannot reach Wi-Fi for a minute, it
  // opens a Wi-Fi network named `apName`: join it from a phone and fill in
  // the form. A password shorter than 8 characters leaves the network open.
  void portal(const char* apName = "NextIoT-Setup", const char* apPassword = "");
  bool portalOpen() const { return portalOpen_; }

  bool begin() override;
  void always() override;

 private:
  void handleSerial();
  void runSerialCommand(const String& line);
  void openPortal();
  void handlePortal();

  NextIoTCore& iot_;
  Stream* serial_ = nullptr;
  String serialLine_;
  String serialCa_;
  bool serialCaOpen_ = false;
  String portalName_, portalPassword_;
  bool portalEnabled_ = false;
  bool portalOpen_ = false;
  uint32_t portalTriedAt_ = 0;  // millis() of the last attempt to open it (0: never)
  void (NextIoTSetup::*open_)() = nullptr;
  void (NextIoTSetup::*handle_)() = nullptr;
  std::unique_ptr<NextIoTPortal, void (*)(NextIoTPortal*)> server_{nullptr, nullptr};
};
