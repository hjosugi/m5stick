#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct Climate {
  int tenths = 0;
  unsigned humidity = 0;
  bool valid = false;

  // Sensirion SHT4x, high precision mode. Both words have an independent CRC.
  static uint8_t crc(const uint8_t* data) {
    uint8_t v = 0xff;
    for (int i = 0; i < 2; ++i) {
      v ^= data[i];
      for (int bit = 0; bit < 8; ++bit) v = (v << 1) ^ ((v & 0x80) ? 0x31 : 0);
    }
    return v;
  }

  bool sample(const uint8_t* data) {
    valid = crc(data) == data[2] && crc(data + 3) == data[5];
    if (!valid) return false;
    int t = data[0] * 256 + data[1], rh = data[3] * 256 + data[4];
    tenths = (1750 * t + 32767) / 65535 - 450;
    int percent = (125 * rh + 32767) / 65535 - 6;
    humidity = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    return true;
  }
};

struct Forecast : Climate {
  char city[10]{};
  unsigned kind = 0;
  unsigned age = 0;
  uint64_t received = 0;
  static constexpr const char* sky[] = {"Clear", "Cloudy", "Fog", "Rain", "Snow", "Storm"};

  bool update(const char* line, uint64_t now) {
    if (strncmp(line, "WC WX ", 6)) return false;
    Forecast value;
    char extra;
    if (sscanf(line + 6, "%9[A-Za-z] %4d %3u %1u %4u%c", value.city, &value.tenths,
               &value.humidity, &value.kind, &value.age, &extra) != 5 ||
        value.tenths < -900 || value.tenths > 650 || value.humidity > 100 ||
        value.kind >= sizeof sky / sizeof sky[0] || value.age >= 3600) return false;
    char check[48];
    snprintf(check, sizeof check, "WC WX %s %d %u %u %u", value.city, value.tenths,
             value.humidity, value.kind, value.age);
    if (strcmp(line, check)) return false;
    value.valid = true;
    value.received = now;
    *this = value;
    return true;
  }

  uint64_t secondsOld(uint64_t now) const { return age + (now - received) / 1000; }
  bool current(uint64_t now) const { return valid && secondsOld(now) < 3600; }
};

// Approximate angle between screen and horizontal when held still.
inline int tiltDegrees(float x, float y, float z) {
  const float length2 = x*x + y*y + z*z;
  if (!(length2 >= 0.81f && length2 <= 1.21f)) return -1;
  return lroundf(atan2f(sqrtf(x*x + y*y), fabsf(z)) * 57.29578f);
}
