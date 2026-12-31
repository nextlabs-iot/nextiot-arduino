#pragma once
#include "Arduino.h"
struct UpdateClass {
  bool begin(size_t size) {
    board::state().updateSize = size;
    return true;
  }
  size_t write(uint8_t* data, size_t count) {
    board::state().flashed.append(reinterpret_cast<char*>(data), count);
    return count;
  }
  bool end(bool) {
    board::pass(board::state().verifyMs);
    board::state().installed = true;
    return true;
  }
  void abort() { board::state().aborted = true; }
};
inline UpdateClass Update;
