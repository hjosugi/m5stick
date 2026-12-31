#pragma once

#include <math.h>
#include <stdint.h>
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
    const char* p = line + 6;
    unsigned length = 0;
    while ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')) {
      if (length >= sizeof value.city - 1) return false;
      value.city[length++] = *p++;
    }
    if (!length || *p++ != ' ') return false;
    const bool negative = *p == '-';
    if (negative) ++p;
    unsigned temperature;
    if (!number(p, negative ? 900 : 650, ' ', temperature) || (negative && !temperature) ||
        !number(p, 100, ' ', value.humidity) ||
        !number(p, sizeof sky / sizeof sky[0] - 1, ' ', value.kind) ||
        !number(p, 3599, '\0', value.age)) return false;
    value.tenths = negative ? -int(temperature) : int(temperature);
    value.valid = true;
    value.received = now;
    *this = value;
    return true;
  }

  uint64_t secondsOld(uint64_t now) const { return age + (now - received) / 1000; }
  bool current(uint64_t now) const { return valid && secondsOld(now) < 3600; }

 private:
  // Only canonical, bounded decimals occur on the wire. Avoid linking scanf.
  static bool number(const char*& p, unsigned limit, char delimiter, unsigned& out) {
    if (*p < '0' || *p > '9' || (*p == '0' && p[1] != delimiter)) return false;
    out = 0;
    do {
      out = out * 10 + (*p++ - '0');
      if (out > limit) return false;
    } while (*p >= '0' && *p <= '9');
    return *p++ == delimiter;
  }
};

// Approximate angle between screen and horizontal when held still.
inline int tiltDegrees(float x, float y, float z) {
  const float length2 = x*x + y*y + z*z;
  if (!(length2 >= 0.81f && length2 <= 1.21f)) return -1;
  return lroundf(atan2f(sqrtf(x*x + y*y), fabsf(z)) * 57.29578f);
}

// BMP280 datasheet section 4.2.3. Registers 0x88..0x9f are little endian,
// while the two 20-bit ADC values starting at 0xf7 are big endian.
inline int pressureHpa(const uint8_t* cal, const uint8_t* raw) {
  auto adc = [](const uint8_t* p) { return (p[0] << 12) | (p[1] << 4) | (p[2] >> 4); };
  const int pressure = adc(raw), temp = adc(raw + 3);
  if (temp == 0x80000 || pressure == 0x80000 || !temp || !pressure) return 0;
  double c[12];
  for (int i = 0; i < 12; ++i) {
    int word = cal[2*i] | (cal[2*i+1] << 8);
    c[i] = (i == 0 || i == 3) ? word : int16_t(word);
  }
  if (!c[3] || !c[0] || c[3] == 65535 || c[0] == 65535) return 0;
  const double dt = temp / 131072.0 - c[0] / 8192.0;
  const double fine = 8 * dt * c[1] + dt * dt * c[2];
  const double t = fine / 2 - 64000;
  const double offset = (t*t*c[8]/32768 + 2*t*c[7])/4 + c[6]*65536;
  const double scale = (1 + (c[5]*t*t/524288 + c[4]*t)/2147483648.0) * c[3];
  if (scale <= 0) return 0;
  const double p = (1048576 - pressure - offset / 4096) * 6250 / scale;
  const double pascals = p + (c[11]*p*p/2147483648.0 + p*c[10]/32768 + c[9])/16;
  return pascals >= 30000 && pascals <= 110000 ? int(pascals / 100 + 0.5) : 0;
}
