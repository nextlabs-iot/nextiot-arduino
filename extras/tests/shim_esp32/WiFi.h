#pragma once
#include "Arduino.h"
#define WIFI_STA 1
#define WIFI_AP_STA 3
// The radio. Every call is written down: a device online some other way must
// make none that starts or configures it.
struct WiFiClass {
  int status() { return board::state().wifiStatus; }
  int RSSI() { return called("RSSI"), -60; }
  void mode(int) { called("mode"); }
  void setAutoReconnect(bool) { called("setAutoReconnect"); }
  void disconnect(bool = false, bool = false) { called("disconnect"); }
  void begin(const char* ssid, const char*) { called(std::string("begin ") + ssid); }

 private:
  static void called(const std::string& what) { board::state().wifiCalls.push_back(what); }
};
inline WiFiClass WiFi;
