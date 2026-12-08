#pragma once
// Stand-in for the UNO R4 WiFi core, enough for NextIoTPlatform.h: the
// native tests build the board's own SHA-256 (NextIoTSha256.h) with it.
#include <cstdint>

inline uint32_t millis() { return 0; }
inline void NVIC_SystemReset() {}
extern "C" char* sbrk(int increment);

struct NextIoTTestWiFi {
  int begin(const char*) { return 0; }
  int begin(const char*, const char*) { return 0; }
  int disconnect() { return 0; }
};
static NextIoTTestWiFi WiFi;
