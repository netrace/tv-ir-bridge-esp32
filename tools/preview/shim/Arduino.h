// Minimal Arduino shim to build the screen layouts on a PC (previews only).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifndef ARDUINO
#define ARDUINO 100
#endif
#define PROGMEM
typedef bool boolean;
typedef uint8_t byte;
using std::max;
using std::min;
class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper *>(s))
inline float radians(float d) { return d * 3.14159265f / 180.0f; }
inline float degrees(float r) { return r * 180.0f / 3.14159265f; }
#ifndef pgm_read_byte
#define pgm_read_byte(a) (*(const uint8_t *)(a))
#define pgm_read_word(a) (*(const uint16_t *)(a))
#define pgm_read_dword(a) (*(const uint32_t *)(a))
#define pgm_read_pointer(a) (*(void *const *)(a))
#endif

class String : public std::string {
 public:
  String() {}
  String(const char *s) : std::string(s ? s : "") {}
  String(const std::string &s) : std::string(s) {}
  String substring(size_t from, size_t to = npos) const {
    return String(substr(from, to == npos ? npos : to - from));
  }
  unsigned length() const { return (unsigned)size(); }
  bool isEmpty() const { return empty(); }
};

#include "Print.h"
