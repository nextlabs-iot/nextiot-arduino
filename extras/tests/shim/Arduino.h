#pragma once

// Just enough of Arduino's String for the library's pure parts (JSON, the
// protocol checks, MQTT packets) to compile and run on a computer.

#include <cctype>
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
  String(unsigned value, int base) {
    char text[40];
    std::snprintf(text, sizeof(text), base == 16 ? "%x" : "%u", value);
    assign(text);
  }

  unsigned int length() const { return static_cast<unsigned int>(size()); }
  bool concat(const char* text, unsigned int count) { append(text, count); return true; }
  bool reserve(unsigned int count) { std::string::reserve(count); return true; }
  bool startsWith(const char* prefix) const { return rfind(prefix, 0) == 0; }
  bool startsWith(const String& prefix) const { return startsWith(prefix.c_str()); }
  int indexOf(char c, unsigned int from = 0) const { return static_cast<int>(find(c, from)); }
  int indexOf(const char* text, unsigned int from = 0) const { return static_cast<int>(find(text, from)); }
  bool equalsIgnoreCase(const String& other) const {
    if (size() != other.size()) return false;
    for (size_t index = 0; index < size(); ++index) {
      if (std::tolower(static_cast<unsigned char>((*this)[index])) != std::tolower(static_cast<unsigned char>(other[index]))) return false;
    }
    return true;
  }
  void trim() {
    const size_t first = find_first_not_of(" \t\r\n");
    assign(first == npos ? "" : std::string::substr(first, find_last_not_of(" \t\r\n") - first + 1));
  }
  long toInt() const { return std::strtol(c_str(), nullptr, 10); }
  String substring(unsigned int from, unsigned int to) const { return String(std::string::substr(from, to - from)); }
  String substring(unsigned int from) const { return String(std::string::substr(from)); }
  bool endsWith(const char* suffix) const {
    const size_t count = std::strlen(suffix);
    return size() >= count && compare(size() - count, count, suffix) == 0;
  }
  void remove(unsigned int index) { if (index < size()) erase(index); }
  void remove(unsigned int index, unsigned int count) { if (index < size()) erase(index, count); }
  void replace(const char* from, const char* to) {
    const size_t count = std::strlen(from);
    if (!count) return;
    for (size_t at = find(from); at != npos; at = find(from, at + std::strlen(to))) std::string::replace(at, count, to);
  }
  void toUpperCase() { for (char& c : *this) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }
  void toLowerCase() { for (char& c : *this) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
  float toFloat() const { return std::strtof(c_str(), nullptr); }
  String& operator+=(const char* text) { append(text); return *this; }
  String& operator+=(const std::string& text) { append(text); return *this; }
  String& operator+=(char c) { push_back(c); return *this; }
};

inline String operator+(const String& a, const char* b) { String out(a); out += b; return out; }
inline String operator+(const char* a, const String& b) { String out(a); out += b; return out; }
inline String operator+(const String& a, const String& b) { String out(a); out += b; return out; }
inline String operator+(const String& a, int b) { String out(a); out += String(b); return out; }
inline bool operator==(const String& a, const char* b) { return std::strcmp(a.c_str(), b) == 0; }

inline bool isDigit(int c) { return std::isdigit(c) != 0; }
