#pragma once

// A pretend ESP32 for the update client: a clock that only moves when the
// library waits, a server that answers from memory, a flash slot, and a task
// watchdog that bites like the real one (see ota_client_test.cpp).

#include "../shim/Arduino.h"

#include <algorithm>
#include <ctime>
#include <functional>
#include <map>
#include <vector>

using std::max;
using std::min;

#define WL_CONNECTED 3
#define WL_DISCONNECTED 6

struct WatchdogReset {};  // the chip restarted in the middle of something
struct Restarted {};      // ESP.restart()

namespace board {

struct Chunk {
  uint32_t afterMs;  // how long after the previous one it arrives
  size_t size;
};

struct State {
  uint32_t now = 1000;
  // Task watchdog
  bool twdtRunning = true, subscribed = false;
  uint32_t twdtTimeoutMs = 60000, lastFeed = 0;
  std::vector<uint32_t> feeds;
  int statusCalls = 0;
  // Server
  std::string offer;
  std::vector<std::string> requests, events;
  int openConnections = 0, mostConnections = 0;  // now, and at the same time at most
  std::string image;
  std::vector<Chunk> chunks;  // empty when used up: nothing more arrives
  uint32_t requestMs = 0;     // how long each request takes
  // Flash
  std::string flashed;
  size_t updateSize = 0;
  uint32_t verifyMs = 0;
  bool aborted = false, installed = false;
  std::map<std::string, std::string> nvs;
  // Wi-Fi: what the driver says, and every call the library made to it
  int wifiStatus = WL_CONNECTED;
  std::vector<std::string> wifiCalls;
  // The running image: waiting for its first good boot, then kept or undone
  bool pendingVerify = false, markedValid = false, rolledBack = false;
  // A server of the test's own: (url, body, response) -> status. Unset, the
  // update server above answers.
  std::function<int(const std::string&, const std::string&, std::string&)> server;
};

inline State& state() {
  static State value;
  return value;
}

// Time passes; a watched task that did not reset the watchdog is bitten.
inline void pass(uint32_t ms) {
  State& s = state();
  s.now += ms;
  if (s.subscribed && s.now - s.lastFeed > s.twdtTimeoutMs) throw WatchdogReset{};
}

}  // namespace board

inline uint32_t millis() { return board::state().now; }
inline uint32_t micros() { return board::state().now * 1000; }
inline void delay(uint32_t ms) { board::pass(ms); }
inline long random(long limit) { return limit > 0 ? limit / 2 : 0; }
#define HEX 16

struct EspClass {
  uint32_t getFlashChipSize() { return 4194304; }
  uint32_t getFreeHeap() { return 200000; }
  [[noreturn]] void restart() { throw Restarted{}; }
};
inline EspClass ESP;

inline void configTzTime(const char*, const char*) {}

// What the library prints, when a sketch asks it to.
struct SerialClass {
  template <typename T> void print(const T&) {}
  template <typename T> void println(const T&) {}
};
inline SerialClass Serial;
