#pragma once
#include "Arduino.h"

// The body of a download, arriving in board::state().chunks.
class WiFiClient {
 public:
  size_t available() {
    arrive();
    return ready_;
  }
  size_t readBytes(uint8_t* buffer, size_t count) {
    count = min(count, ready_);
    board::state().image.copy(reinterpret_cast<char*>(buffer), count, read_);
    read_ += count;
    ready_ -= count;
    return count;
  }
  void open() { last_ = millis(); }

 private:
  void arrive() {
    auto& chunks = board::state().chunks;
    while (!chunks.empty() && millis() - last_ >= chunks.front().afterMs) {
      last_ += chunks.front().afterMs;
      ready_ += chunks.front().size;
      chunks.erase(chunks.begin());
    }
  }
  size_t read_ = 0, ready_ = 0;
  uint32_t last_ = 0;
};
