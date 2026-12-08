#pragma once

// Just enough of Arduino's String for the library's pure parts (JSON, the
// protocol checks, MQTT packets) to compile and run on a computer.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using std::isfinite;

class String : public std::string {
 public:
  String() = default;
  String(const char* text) : std::string(text ? text : "") {}
  String(const std::string& text) : std::string(text) {}
  String(char c) : std::string(1, c) {}
  explicit String(int value) : std::string(std::to_string(value)) {}
  explicit String(unsigned value) : std::string(std::to_string(value)) {}
  explicit String(long value) : std::string(std::to_string(value)) {}
  explicit String(unsigned long value) : std::string(std::to_string(value)) {}

  unsigned int length() const { return static_cast<unsigned int>(size()); }
  bool concat(const char* text, unsigned int count) { append(text, count); return true; }
  bool reserve(unsigned int count) { std::string::reserve(count); return true; }
  bool startsWith(const char* prefix) const { return rfind(prefix, 0) == 0; }
  long toInt() const { return std::strtol(c_str(), nullptr, 10); }
  String substring(unsigned int from, unsigned int to) const { return String(std::string::substr(from, to - from)); }
  String substring(unsigned int from) const { return String(std::string::substr(from)); }
  String& operator+=(const char* text) { append(text); return *this; }
  String& operator+=(const std::string& text) { append(text); return *this; }
  String& operator+=(char c) { push_back(c); return *this; }
};

inline String operator+(const String& a, const char* b) { String out(a); out += b; return out; }
inline String operator+(const String& a, const String& b) { String out(a); out += b; return out; }
inline bool operator==(const String& a, const char* b) { return std::strcmp(a.c_str(), b) == 0; }
