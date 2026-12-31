#pragma once
#include "Arduino.h"
class Preferences {
 public:
  bool begin(const char*, bool) { return true; }
  void end() {}
  bool isKey(const char* key) { return board::state().nvs.count(key) > 0; }
  String getString(const char* key, const String& fallback) { return isKey(key) ? String(board::state().nvs[key]) : fallback; }
  size_t putString(const char* key, const String& value) {
    board::state().nvs[key] = value;
    return value.length();
  }
  bool remove(const char* key) { return board::state().nvs.erase(key) > 0; }
};
